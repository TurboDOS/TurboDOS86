#!/usr/bin/env python3
"""batch_worker.py - PC SMP test: one AP as a batch worker (DO BATCH).

Boots the PXE system with serial consoles in QEMU (4 CPUs, no KVM needed)
against its own tdfsd, with an empty hd1k slice as K:, and checks that
  - AP 3 starts "DO K:BATCH" (or "DO A:BATCH") by itself once A:WARMST03.AUT exists,
  - jobs sent by two other APs all run, once and in order,
  - FASM and TLINK86 (.386) can compile and link a program as queued jobs,
  - a job that fails does not stop the queue,
  - PCSRESET of the waiting worker starts it again, and the queue still works,
    also after 15 resets, and no job is lost.

usage: batch_worker.py CMDDIR TDFSD [K|A]
  CMDDIR  directory with AUTOLOAD, DO, FIFO, RENAME, SEND .CMD and FASM.386,
          TLINK86.386
  TDFSD   the tdfsd program
  K|A     drive of the queue: K: (default) or tdfsd's A:, which needs a
          tdfsd with FIFO files and also tests BATCH.CMD (from CMDDIR)
Run pcsmp/build.sh first. Uses TCP 7510, UDP 7511/7621 and telnet 7551-7554.
"""
import os, re, shutil, signal, socket, struct, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
BUILD = os.path.join(REPO, "work", "pcsmpbuild")
FILES = ("AUTOLOAD.CMD DO.CMD FIFO.CMD RENAME.CMD SEND.CMD FASM.386 TLINK86.386").split()
PROMPT = r"0A\} ?$"
SOURCE = """format ELF
section '.text' executable
public _start
_start: mov esi,msg
.next:  lodsb
        or al,al
        jz .done
        movzx edx,al
        mov eax,2
        int 0x30
        jmp .next
.done:  xor eax,eax
        xor edx,edx
        int 0x30
section '.data' writeable
msg db 'LINKED-BY-WORKER',13,10,0
"""


class Console:
    def __init__(self, port):
        for _ in range(100):
            try:
                self.sock = socket.create_connection(("127.0.0.1", port))
                break
            except OSError:
                time.sleep(0.1)
        else:
            sys.exit(f"no console on port {port}")
        self.sock.setblocking(False)
        self.log = ""

    def pump(self):
        try:
            while data := self.sock.recv(65536):
                self.log += re.sub(rb"\xff[\xfb-\xfe].", b"", data).decode("latin1")
        except BlockingIOError:
            pass

    def wait(self, pattern, start, timeout=30):
        end = time.time() + timeout
        while time.time() < end:
            self.pump()
            if re.search(pattern, self.log[start:]):
                return self.log[start:]
            time.sleep(0.05)
        raise TimeoutError(f"no {pattern!r} in {self.log[start:][-600:]!r}")

    def cmd(self, line, pattern=PROMPT, timeout=30):
        self.pump()
        start = len(self.log)
        for ch in line:
            self.sock.send(ch.encode())
            time.sleep(0.01)
        self.sock.send(b"\r")
        time.sleep(0.3)
        return self.wait(pattern, start, timeout)


def send(con, queue, job):
    out = con.cmd(f"SEND {queue}.DO {job}")
    assert "Message sent" in out, out


def check(what, ok, detail=""):
    print(("ok    " if ok else "FAIL  ") + what)
    if not ok:
        raise AssertionError(detail)


def run(tmp, cmddir, tdfsd, drive):
    queue = drive + ":BATCH"
    a = os.path.join(tmp, "A")
    for d in (a, os.path.join(tmp, "spool")):
        os.mkdir(d)
    for f in FILES + (["BATCH.CMD"] if drive == "A" else []):
        shutil.copy(os.path.join(cmddir, f), a)
    shutil.copy(os.path.join(BUILD, "OSSLAVEC.SYS"), a)
    shutil.copy(os.path.join(BUILD, "OSSLAVES.SYS"), a)
    shutil.copy(os.path.join(BUILD, "PCSRESET.CMD"), a)
    with open(os.path.join(a, "LNKTEST.ASM"), "w", newline="\r\n") as f:
        f.write(SOURCE)
    conf = os.path.join(tmp, "tdfsd.conf")
    with open(conf, "w") as f:
        f.write(f"node = 0x0101\nlisten = 127.0.0.1:7510\nether = udp:127.0.0.1:7511\n"
                f"sysdir = {a}\nsysdrive = A\ndrive A = {a}\nspooldir = {tmp}/spool\n")
    # one 8 MB hd1k slice (partition type 2E), directory empty (E5)
    disk = bytearray(2048 * 512) + b"\xe5" * (16384 * 512)
    disk[446:462] = struct.pack("<BBBBBBBBII", 0, 0xFE, 0xFF, 0xFF, 0x2E, 0xFE, 0xFF, 0xFF, 2048, 16384)
    disk[510:512] = b"\x55\xaa"
    hd = os.path.join(tmp, "hd.img")
    with open(hd, "wb") as f:
        f.write(disk)

    procs = []
    try:
        with open(os.path.join(tmp, "tdfsd.log"), "w") as log:
            procs.append(subprocess.Popen([tdfsd, "-c", conf], stdout=log, stderr=log))
        env = dict(os.environ, CPUS="4", BASE="7550", TDFSD_ETHER="7511", NET_PORT="7621")
        with open(os.path.join(tmp, "qemu.log"), "w") as log:
            procs.append(subprocess.Popen([os.path.join(HERE, "..", "run-serial.sh"), "pxe", hd],
                                          env=env, stdout=log, stderr=log))
        master, ap1, ap2, worker = (Console(7551 + i) for i in range(4))
        for con in (master, ap1, ap2, worker):
            con.wait(PROMPT, 0, 90)
        check("no autoload file: AP 3 is at its prompt", f"DO {queue}" not in worker.log)

        ap1.cmd(f"FIFO {queue}.DO", r"\): $")
        ap1.cmd("D", r"\): $")
        ap1.cmd("Y", r"\): $")
        ap1.cmd("100")
        ap1.cmd(f"AUTOLOAD DO {queue}")
        ap1.cmd("RENAME AUTOLOAD.AUT WARMST03.AUT")
        master.cmd("PCSRESET 3")
        waiting = rf"DO {queue}\s+0A\}} ?$"
        worker.wait(waiting, 0)
        ap2.pump()
        check(f"AP 3 runs DO {queue} at startup, AP 1 and 2 do not",
              f"\nDO {drive}" not in ap2.log and f"0A}}DO {queue}" not in ap1.log + ap2.log)

        start = len(worker.log)
        for n in range(6):
            send((ap1, ap2)[n % 2], queue, f"NOJOB{n}" if n == 3 else f"DO NOFILE{n}")
        out = worker.wait(r"NOFILE5[\s\S]*0A\} ?$", start)
        order = [int(x) for x in re.findall(r"(?:DO NOFILE|NOJOB)(\d)\r", out)]
        check("6 jobs from two APs ran once, in order, past failing ones", order == list(range(6)), out)

        start = len(worker.log)
        send(ap1, queue, "FASM LNKTEST.ASM LNKTEST.O")
        send(ap1, queue, "TLINK86 -o LNKTEST.386 LNKTEST.O")
        send(ap1, queue, "LNKTEST")
        out = worker.wait(r"0A\}LNKTEST\s+LINKED-BY-WORKER", start)
        check("FASM and TLINK86 jobs built a .386 program that runs", True)

        worker.wait(PROMPT, start)
        start = len(worker.log)
        master.cmd("PCSRESET 3")
        worker.wait(waiting, start)
        for _ in range(3):
            send(ap2, queue, "LNKTEST")
        worker.wait(r"(LINKED-BY-WORKER[\s\S]*){3}0A\} ?$", start)
        time.sleep(2)
        worker.pump()
        check("after PCSRESET the worker is back and 3 jobs ran once each",
              worker.log[start:].count("LINKED-BY-WORKER") == 3, worker.log[start:])

        # A waiting request of the old session must end at each reset: it would
        # take the next job, and keep one of the few server processes until then.
        for _ in range(15):
            start = len(worker.log)
            master.cmd("PCSRESET 3", r"AP restarted\.\s+0A\} ?$")
            worker.wait(waiting, start)
        for con in (ap1, ap2, master):
            con.cmd("RENAME NOFILE.X NOFILE.Y", timeout=10)
        check("after 15 resets of the waiting worker the others still work", True)
        start = len(worker.log)
        for n in range(6):
            send((ap1, ap2)[n % 2], queue, f"DO NOFILE{n}")
        worker.wait(r"NOFILE5[\s\S]*0A\} ?$", start)
        time.sleep(2)
        worker.pump()
        order = [int(x) for x in re.findall(r"DO NOFILE(\d)\r", worker.log[start:])]
        check("and 6 new jobs ran once, in order", order == list(range(6)), worker.log[start:])

        if drive == "A":
            start = len(worker.log)
            ap2.cmd("BATCH LNKTEST|LNKTEST")
            worker.wait(r"(LINKED-BY-WORKER[\s\S]*){2}0A\} ?$", start)
            check("BATCH queued two commands in one line", True)
    finally:
        for p in reversed(procs):
            p.send_signal(signal.SIGTERM)
            try:
                p.wait(5)
            except subprocess.TimeoutExpired:
                p.kill()


def main():
    if len(sys.argv) not in (3, 4) or sys.argv[3:] not in ([], ["K"], ["A"]):
        sys.exit(__doc__)
    tmp = tempfile.mkdtemp(prefix="batch_worker.")
    try:
        run(tmp, sys.argv[1], os.path.abspath(sys.argv[2]), (sys.argv[3:] or ["K"])[0])
    except (AssertionError, TimeoutError) as e:
        print(e)
        sys.exit(f"batch worker test FAILED, logs in {tmp}")
    shutil.rmtree(tmp)
    print("batch worker test passed")


main()
