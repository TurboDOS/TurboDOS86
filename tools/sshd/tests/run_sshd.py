#!/usr/bin/env python3
"""The SSH server SSHD on TurboDOS-Zig, end to end in QEMU on RV64, RV32 and x86-64,
with the client of OpenSSH.

    TURBODOS_ZIG=/path/to/TurboDOS-Zig TDFSD_BIN=/path/to/tdfsd \\
        python3 tests/run_sshd.py [rv64] [rv32] [x64]

Build SSHD first (../README.md). The network and the tools are those of
tests/run_sockets.py in TurboDOS-Zig: each machine gets a network namespace of its own,
and nothing outside can reach the server. ONLY=word runs the tests with that word in their
name.
"""

import os
import re
import shutil
import signal
import socket
import subprocess
import sys
import threading
import time

HERE_DIR = os.path.dirname(os.path.abspath(__file__))
ZIG_TREE = os.environ.get("TURBODOS_ZIG") or os.path.join(HERE_DIR, "../../../../TurboDOS-Zig")
sys.path.insert(0, os.path.join(ZIG_TREE, "tests"))
import run_sockets  # noqa: E402
import run_telnet  # noqa: E402
import run_tcpip  # noqa: E402
from run_services import ARCHS, expect, wait_state  # noqa: E402
from run_sockets import HERE, THERE  # noqa: E402
from run_tcpip import CONFIG, Machine  # noqa: E402
from run_telnet import listed, wait_listed  # noqa: E402

run_tcpip.PROGRAMS += ["SSHD"]
for arch, (modules, *rest) in ARCHS.items():
    ARCHS[arch] = (modules + "\nRNDMGR", *rest)
OUT = os.environ.get("SSHD_OUT") or os.path.join(HERE_DIR, "../zig-out/bin")
SERVICES = "TCPIP,RESTART READY,TCPIP\nSSHD,RESTART READY AFTER=TCPIP,SSHD\n"
USERS = "BARBARA,SHAZAM,5\nJOE,,0P\nANN,PW,7\nCARL,PW,0P,,VER\nDAN,PW,9,B:\nEVE,PW,0P\n"


class Ssh:
    """`ssh` with a terminal of its own, or without one."""

    def __init__(self, m: Machine, user: str, password: str = "", *options: str, tty: bool = True, port: int = 22,
                 command: str = ""):
        ask = os.path.join(m.tmp, "askpass")
        if not os.path.exists(ask):
            with open(ask, "w") as f:
                f.write('#!/bin/sh\necho "$PASSWORD"\n')
            os.chmod(ask, 0o755)
        self.log = ""
        env = dict(os.environ, PASSWORD=password, SSH_ASKPASS=ask, SSH_ASKPASS_REQUIRE="force", TERM="xterm")
        cmd = ["ssh", "-F", "none", "-p", str(port), "-o", "StrictHostKeyChecking=accept-new", "-o",
               f"UserKnownHostsFile={m.tmp}/known", "-o", "GlobalKnownHostsFile=none", "-o", "IdentityAgent=none", "-e",
               "none", "-tt" if tty else "-T", *options]
        if password:
            cmd += ["-o", "PubkeyAuthentication=no", "-o", "NumberOfPasswordPrompts=3"]
        cmd += [f"{user}@{THERE}"] + ([command] if command else [])
        self.p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env)
        os.set_blocking(self.p.stdout.fileno(), False)
        self.buf = b""

    def __enter__(self) -> "Ssh":
        return self

    def __exit__(self, *_: object) -> None:
        self.p.kill()
        self.p.communicate()

    def send(self, data: bytes) -> None:
        self.p.stdin.write(data)
        self.p.stdin.flush()

    def wait(self, until: bytes, timeout: float = 20) -> bytes:
        deadline = time.monotonic() + timeout
        while until not in self.buf:
            part = self.p.stdout.read()
            if part:
                self.buf += part
                continue
            if part == b"":
                raise AssertionError(f"{until!r} not in {self.buf!r}, ssh: {self.p.stderr.read()!r}")
            assert time.monotonic() < deadline, f"{until!r} not in {self.buf!r}"
            time.sleep(0.01)
        end = self.buf.index(until) + len(until)
        out, self.buf = self.buf[:end], self.buf[end:]
        return out

    def cmd(self, keys: str, until: str, timeout: float = 20) -> str:
        self.send(keys.encode() + b"\r")
        return self.wait(until.encode(), timeout).decode("latin1")

    def rest(self, timeout: float = 20) -> tuple[int, str, str]:
        """Everything until the end: exit status, output and messages of ssh."""
        os.set_blocking(self.p.stdout.fileno(), True)
        out, err = self.p.communicate(timeout=timeout)
        return self.p.returncode, (self.buf + out).decode("latin1"), err.decode("latin1")


def keygen(*args: str) -> str:
    return subprocess.run(["ssh-keygen", *args], check=True, capture_output=True, text=True).stdout


def begin(m: Machine, files: dict[str, str] | None = None, services: str = SERVICES, ready: bool = True):
    known = os.path.join(m.tmp, "known")
    if os.path.exists(known):
        os.remove(known)
    shutil.copy(os.path.join(OUT, f"SSHD.{m.ext}"), m.bin)
    qemu = os.path.join(m.tmp, "qemu")
    if m.qemu != qemu:
        with open(qemu, "w") as f:
            f.write(f'#!/bin/sh\nexport PATH="$PATH:/usr/sbin"\neval "$PREPARE"\nexec {m.qemu} "$@" $RNG $DISK\n')
        os.chmod(qemu, 0o755)
        m.qemu = qemu
    os.environ.setdefault("RNG", "-device " + ("virtio-rng-pci" if m.arch == "x64" else "virtio-rng-device"))
    sess, net = m.start({"SERVICES.SYS": services, "TCPIP.CFG": CONFIG, "USERID.SYS": USERS,
                         "LONG.TXT": "".join(f"LINE {i:05d} OF A LONG FILE\n" for i in range(3000)), **(files or {})})
    sess.wait_for(b"A}")  # a FAT disk has no user in the prompt
    if ready:
        wait_state(sess, "SSHD", "running", 30, prompt=b"A}")
    return sess, net


def end(sess, net) -> None:
    net.running = False
    sess.close()


def drive(m: Machine, name: str) -> str:
    return os.path.join(m.tmp, f"drive{m.runs}", name)


def test_password(m: Machine) -> None:
    """Log on with a password, and what a session can do."""
    sess, net = begin(m, {"SYSLOG.SYS": ""})
    try:
        with Ssh(m, "barbara", "shazam", "-v") as c:
            start = time.monotonic()
            c.wait(b"5A}")
            print(f"{m.arch}: a log-on took {time.monotonic() - start:.1f} s", flush=True)
            assert c.cmd("VER", "5A}").startswith("VER\r\n")
            expect(c.cmd("USER 0", "5A}"), "Privileged users only")
            expect(c.cmd("PTYTST SIZE", "5A}"), "SIZE 80 24\r\n")
            c.send(b"LOGOFF\r")
            status, _, err = c.rest()
            assert status == 0, (status, err)
            expect(err, "kex: algorithm: curve25519-sha256", "cipher: aes128-ctr MAC: hmac-sha2-256")
        expect(sess.run_cmd("SERVICE LOG SSHD"), f"BARBARA  from {HERE}, session 11")
        wait_listed(sess, [])
        with open(drive(m, "SYSLOG.SYS"), "rb") as f:
            log = f.read().decode("latin1")
        assert re.search(r"BARBARA 05 ON SSH ", log), log

        # Wrong ones: a second for each, and the connection ends after three.
        for user, password in (("barbara", "wrong"), ("nobody", "x"), ("joe", "x"), ("x" * 500, "y" * 500)):
            start = time.monotonic()
            with Ssh(m, user, password) as c:
                status, out, err = c.rest()
            took = time.monotonic() - start
            assert status == 255 and out == "" and ("Permission denied" in err or "disconnect" in err.lower()), (status, out, err)
            assert took > 2.9, took
        wait_listed(sess, [])
        expect(sess.run_cmd("SERVICE LOG SSHD"), f"No log-on from {HERE}")

        # The drive and the command of the user.
        with Ssh(m, "dan", "pw") as c:
            c.wait(b"9A}B:\r\nInvalid drive\r\n9A}")  # there is only A here
        with Ssh(m, "carl", "pw") as c:
            c.wait(b"0A}VER\r\n")
            expect(c.wait(b"0A}").decode("latin1"), "TurboDOS")
            c.send(b"TYPE LONG.TXT\r")
            start = time.monotonic()
            out = c.wait(b"0A}", 60)
            print(f"{m.arch}: {len(out) // 1024} KB of text took {time.monotonic() - start:.1f} s", flush=True)
            assert out.count(b"LINE") == 3000, out.count(b"LINE")
            assert re.findall(rb"LINE (\d+)", out) == [b"%05d" % i for i in range(3000)]
            c.send(b"SPIN\r")
            time.sleep(0.5)
            c.send(b"\x13\x03")
            c.wait(b"0A}")
            # All 256 bytes, both ways.
            c.send(b"RAW8TST LOOP\r")
            c.wait(b"RAW8_READY\r\n")
            data = bytes(range(256))
            c.send(data)
            got = c.wait(data)
            assert got == data, got
            c.wait(b"0A}")
    finally:
        end(sess, net)


def test_keys(m: Machine) -> None:
    """Log on with a key, and the host key."""
    for name in ("mine", "other"):
        keygen("-q", "-t", "ed25519", "-N", "", "-C", f"{name} key", "-f", f"{m.tmp}/{name}")
    keygen("-q", "-t", "ecdsa", "-N", "", "-f", f"{m.tmp}/ecdsa")
    public = {n: open(f"{m.tmp}/{n}.pub").read().strip() for n in ("mine", "other", "ecdsa")}
    keys = f"; keys\nbarbara {public['mine']}\nJoe {public['mine']}\nnobody {public['mine']}\nann {public['ecdsa']}\n"
    sess, net = begin(m, {"AUTHKEYS.SYS": keys})
    try:
        key = ("-o", "PreferredAuthentications=publickey", "-o", "IdentitiesOnly=yes", "-i")
        with Ssh(m, "BARBARA", "", *key, f"{m.tmp}/mine") as c:
            c.wait(b"5A}")
            c.send(b"LOGOFF\r")
            assert c.rest()[0] == 0
        with Ssh(m, "joe", "", *key, f"{m.tmp}/mine") as c:  # a user without a password
            c.wait(b"0A}")
        for user, name in (("barbara", "other"), ("nobody", "mine"), ("ann", "mine"), ("ann", "ecdsa"), ("ann", "other")):
            with Ssh(m, user, "", *key, f"{m.tmp}/{name}") as c:
                status, out, err = c.rest()
                assert status == 255 and out == "" and "Permission denied" in err, (user, name, status, out, err)

        # The file of the host key is one that OpenSSH can read.
        path = f"{m.tmp}/hostkey"
        shutil.copy(drive(m, "HOSTKEY.SYS"), path)
        os.chmod(path, 0o600)
        ours = keygen("-y", "-f", path).split()[1]
        known = open(f"{m.tmp}/known").read().split()
        assert known[1:3] == ["ssh-ed25519", ours], (known, ours)
        print_ = keygen("-l", "-f", path).split()[1]
        log = expect(sess.run_cmd("SERVICE LOG SSHD"), "made a new host key HOSTKEY.SYS", f"host key {print_} (ED25519)")
        sess.run_cmd("SERVICE RESTART SSHD")
        wait_state(sess, "SSHD", "running", 20)
        with Ssh(m, "barbara", "", *key, f"{m.tmp}/mine") as c:  # knows this host already
            c.wait(b"5A}")
        assert sess.run_cmd("SERVICE LOG SSHD").count("made a new") <= log.count("made a new")
        os.stat(path)
        assert not os.path.exists(drive(m, "SSHD.$$$"))
    finally:
        end(sess, net)

    # Host keys that ssh-keygen has made: one for us, and others that we leave alone.
    keygen("-q", "-t", "ed25519", "-N", "", "-C", "a comment", "-f", f"{m.tmp}/host")
    keygen("-q", "-t", "ed25519", "-N", "secret", "-f", f"{m.tmp}/locked")
    good = open(f"{m.tmp}/host").read()
    files = {"HOST1.SYS": good, "BAD.SYS": good.replace("b3BlbnNzaC1r", "b3BlbnNzaC1s"), "LOCKED.SYS": open(f"{m.tmp}/locked").read(),
             "ECDSA.SYS": open(f"{m.tmp}/ecdsa").read(), "EMPTY.SYS": ""}
    sess, net = begin(m, files, SERVICES.replace(",SSHD\n", ",SSHD 2222 HOST1.SYS\n"))
    try:
        with Ssh(m, "barbara", "shazam", port=2222) as c:
            c.wait(b"5A}")
        assert open(f"{m.tmp}/known").read().split()[2] == open(f"{m.tmp}/host.pub").read().split()[1]
        for name, why in (("BAD", "damaged"), ("EMPTY", "damaged"), ("LOCKED", "passphrase"), ("ECDSA", "not an Ed25519 key")):
            before = open(drive(m, f"{name}.SYS"), "rb").read()
            expect(sess.run_cmd(f"SSHD 2223 {name}.SYS"), f"cannot use the host key {name}.SYS", why)
            assert open(drive(m, f"{name}.SYS"), "rb").read() == before
        for args in ("0", "22 A:X", "22 X Y", "70000", "a.b.c"):
            expect(sess.run_cmd(f"SSHD {args}"), "Usage")
    finally:
        end(sess, net)


def test_return(m: Machine) -> None:
    """Sessions go on without a connection. Telnet and SSH can take over from each other."""
    sess, net = begin(m, services=SERVICES + "TELNETD,RESTART READY AFTER=TCPIP,TELNETD\n")
    question = "Your session 11 still runs. Go back to it (y/n)? "
    try:
        with Ssh(m, "barbara", "shazam") as c:
            c.wait(b"5A}")
            c.send(b"WAITKEY\r")
            time.sleep(1)
            c.send(b"\x13D")
            status, out, _ = c.rest()
            assert status == 0
            expect(out, "The session goes on. Log on again to come back.")
        wait_listed(sess, [11])
        with Ssh(m, "ann", "pw") as c:
            assert b"still runs" not in c.wait(b"7A}")
            c.send(b"LOGOFF\r")
            c.rest()
        wait_state(sess, "TELNETD", "running", 15)
        with run_telnet.Client() as c:
            c.log_on("barbara", "shazam", question)
            c.send(b"y")
            time.sleep(0.5)
            c.send(b" ")
            c.wait(b"5A}")
        c = Ssh(m, "barbara", "shazam")
        c.wait(question.encode())
        c.send(b"y")
        c.wait(b"5A}")
        c.p.send_signal(signal.SIGKILL)  # the client is gone
        c.rest()
        wait_listed(sess, [11])
        with Ssh(m, "barbara", "shazam") as c:
            c.wait(question.encode())
            c.send(b"n")
            c.wait(b"5A}")
            wait_listed(sess, [11, 12])
            sess.run_cmd("SERVICE STOP SSHD")
            _, out, _ = c.rest()
            expect(out, "The SSH server ends.")
        wait_listed(sess, [11, 12])
    finally:
        end(sess, net)


def test_other_uses(m: Machine) -> None:
    """Without a terminal, and what is refused."""
    sess, net = begin(m)
    try:
        with Ssh(m, "ann", "pw", tty=False) as c:
            c.send(b"VER\rLOGOFF\r")
            c.p.stdin.close()
            c.p.stdin = None
            status, out, err = c.rest()
            assert status == 0, (status, out, err)
            expect(out, "7A}VER", "TurboDOS")
        with Ssh(m, "ann", "pw", tty=False, command="VER") as c:
            status, out, err = c.rest()
            assert status != 0 and out == "" and "request failed" in err, (status, out, err)
        with Ssh(m, "ann", "pw", "-L", f"7777:{THERE}:22", tty=True) as c:
            c.wait(b"7A}")
            with socket.create_connection(("127.0.0.1", 7777), timeout=10) as s:
                assert s.recv(10) == b""
            expect(c.cmd("USER", "7A}"), "Current user: 7")
            c.send(b"LOGOFF\r")
            c.rest()
        with Ssh(m, "eve", "pw", "-o", "Ciphers=aes128-gcm@openssh.com", "-o", "RekeyLimit=16K") as c:
            c.wait(b"0A}")
            c.send(b"TYPE LONG.TXT\r")
            out = c.wait(b"0A}", 60)
            assert out.count(b"LINE") == 3000, (out.count(b"LINE"), out[-300:])
            c.send(b"LOGOFF\r")
            status, out, err = c.rest()
            assert status == 0, (status, out, err)
        for option in ("Ciphers=aes256-cbc", "KexAlgorithms=ecdh-sha2-nistp256", "HostKeyAlgorithms=rsa-sha2-256"):
            with Ssh(m, "ann", "pw", "-o", option) as c:
                expect(c.rest()[2], "no matching")
        wait_state(sess, "SSHD", "running", 1)
    finally:
        end(sess, net)


def test_limits(m: Machine) -> None:
    """Strangers can't take all places, and nonsense hurts nobody."""
    sess, net = begin(m)
    try:
        with Ssh(m, "ann", "pw") as first:
            first.wait(b"7A}")
            strangers = [socket.create_connection((THERE, 22), timeout=10) for _ in range(4)]
            for s in strangers:
                assert s.recv(100).startswith(b"SSH-2.0-")
            with socket.create_connection((THERE, 22), timeout=10) as s:
                assert s.recv(100).startswith(b"All sessions are in use")
            for s in strangers:
                s.close()
            time.sleep(0.5)
            seed = 1
            deadline = time.monotonic() + float(os.environ.get("FUZZ_SECONDS", "10"))
            rounds = 0
            while time.monotonic() < deadline:
                rounds += nonsense(seed)
                seed += 1
                if seed % 20 == 0:
                    expect(first.cmd("USER", "7A}"), "Current user: 7")
            print(f"{m.arch}: {seed - 1} damaged connections, {rounds} answered", flush=True)
            expect(first.cmd("USER", "7A}"), "Current user: 7")
        others = []
        wait_listed(sess, [11])
        for _ in range(7):
            c = Ssh(m, "dan", "pw")
            c.wait(b"Invalid drive\r\n9A}")
            others.append(c)
        with Ssh(m, "carl", "pw") as c:
            expect(c.rest()[2], "")
        for c in others:
            c.__exit__()
        assert "internal error" not in sess.run_cmd("SERVICE LOG SSHD")
        wait_state(sess, "SSHD", "running", 1)
    finally:
        end(sess, net)


def nonsense(seed: int) -> bool:
    """A connection that starts right and then goes wrong. Did the server say anything?"""
    import random
    r = random.Random(seed)
    names = [b"curve25519-sha256", b"ssh-ed25519", b"aes128-ctr", b"aes128-ctr", b"hmac-sha2-256", b"hmac-sha2-256",
             b"none", b"none", b"", b""]
    packet = bytes([20]) + r.randbytes(16) + b"".join(len(n).to_bytes(4, "big") + n for n in names) + bytes(5)
    pad = 8 - (len(packet) + 5) % 8 + 8
    kexinit = (len(packet) + pad + 1).to_bytes(4, "big") + bytes([pad]) + packet + bytes(pad)
    public = bytes([30, 0, 0, 0, 32]) + r.randbytes(32)
    kex = (len(public) + 7).to_bytes(4, "big") + bytes([6]) + public + bytes(6)
    kex += bytes(-len(kex) % 8)
    data = bytearray(b"SSH-2.0-x\r\n" + kexinit + kex + r.randbytes(200))
    for _ in range(r.randrange(4)):
        data[r.randrange(4, len(data))] = r.randrange(256)
    data = data[:r.randrange(1, len(data) + 1)]
    with socket.create_connection((THERE, 22), timeout=10) as s:
        try:
            s.sendall(data)
            s.settimeout(0.05)
            got = 0
            while part := s.recv(4096):
                got += len(part)
        except OSError:
            pass
        return got > 0


def busy(sess, seconds: float = 3) -> float:
    """The part of a CPU that the machine has used."""
    def used() -> int:
        with open(f"/proc/{sess.proc.pid}/stat") as f:
            return sum(int(n) for n in f.read().rsplit(")", 1)[1].split()[11:13])
    before = used()
    time.sleep(seconds)
    return (used() - before) / os.sysconf("SC_CLK_TCK") / seconds


def test_idle(m: Machine) -> None:
    """Connections where nothing happens take no time."""
    sess, net = begin(m)
    try:
        nobody = busy(sess)
        with Ssh(m, "ann", "pw", tty=False) as c, socket.create_connection((THERE, 22)):
            c.wait(b"7A}")
            idle = busy(sess)
            c.p.stdin.close()  # the end of the input, and the session goes on
            time.sleep(0.5)
            ended = busy(sess)
            c.p.stdin = None
        print(f"{m.arch}: CPU {nobody:.0%} without a connection, {idle:.0%} with two, {ended:.0%} after the end of the input", flush=True)
        assert max(idle, ended) < nobody + 0.1
    finally:
        end(sess, net)


def test_places(m: Machine) -> None:
    """The files in the library of user 31, and everything on a FAT disk."""
    keygen("-q", "-t", "ed25519", "-N", "", "-f", f"{m.tmp}/key31")
    key = ("-o", "PreferredAuthentications=publickey", "-i", f"{m.tmp}/key31")
    files = {"AUTHKEYS.SYS": "barbara " + open(f"{m.tmp}/key31.pub").read(), "SYSLOG.SYS": ""}
    lib = drive(m, "31").replace(f"drive{m.runs}", f"drive{m.runs + 1}")
    os.environ["PREPARE"] = f"cd {lib}/..; mkdir 31; mv USERID.SYS AUTHKEYS.SYS SYSLOG.SYS 31"
    try:
        sess, net = begin(m, files)
    finally:
        del os.environ["PREPARE"]
    try:
        with Ssh(m, "barbara", "", *key) as c:
            c.wait(b"5A}")
        keygen("-l", "-f", private(m, f"{lib}/HOSTKEY.SYS"))
        assert not os.path.exists(drive(m, "HOSTKEY.SYS"))
        assert b"BARBARA 05 ON SSH" in open(f"{lib}/SYSLOG.SYS", "rb").read()
    finally:
        end(sess, net)

    # In library 0, while USERID.SYS is in 31, no key counts, and no host key is used.
    lib = lib.replace(f"drive{m.runs}", f"drive{m.runs + 1}")
    os.environ["PREPARE"] = f"cd {lib}/..; mkdir 31; mv USERID.SYS 31"
    try:
        sess, net = begin(m, files)
        os.environ["PREPARE"] = os.environ["PREPARE"].replace(f"drive{m.runs}", f"drive{m.runs + 1}")
        try:
            expect(sess.run_cmd("SERVICE LOG SSHD"), "AUTHKEYS.SYS in library 0 doesn't count")
            with Ssh(m, "barbara", "", *key) as c:
                status, out, err = c.rest()
            assert status == 255 and out == "" and "Permission denied" in err, (status, out, err)
            with Ssh(m, "barbara", "shazam") as c:
                c.wait(b"5A}")
        finally:
            end(sess, net)
        host = open(f"{m.tmp}/key31").read()
        sess, net = begin(m, {"HOSTKEY.SYS": host}, ready=False)
        try:
            expect(sess.run_cmd("SSHD"), "the host key HOSTKEY.SYS is in library 0")
            assert not os.path.exists(drive(m, "31/HOSTKEY.SYS"))
            assert open(drive(m, "HOSTKEY.SYS")).read() == host
        finally:
            end(sess, net)
    finally:
        del os.environ["PREPARE"]

    tmp = os.path.join(m.tmp, "fat")
    os.makedirs(tmp)
    make_par = run_tcpip.make_par
    run_tcpip.make_par = lambda drives, **k: make_par("0x00,(0x0000), 0x80,(0x0101)", **k)
    try:
        fat = Machine(m.arch, tmp, netfrm=run_sockets.NETFRM + "DISK_VIRTIO\nVFS_FAT32\n")
    finally:
        run_tcpip.make_par = make_par
    img = f"{tmp}/disk.img"
    os.environ["PREPARE"] = (f"cd {tmp}/drive1; truncate -s 64M {img}; mkfs.fat -F 16 {img} >&2; mcopy -i {img} * ::; "
                             f"mattrib -i {img} +s ::VER.{m.ext} ::TYPE.{m.ext}")
    os.environ["DISK"] = f"-drive if=none,id=d0,format=raw,file={img} -device virtio-blk-{'pci' if m.arch == 'x64' else 'device'},drive=d0"
    try:
        sess, net = begin(fat, files)
    finally:
        del os.environ["PREPARE"], os.environ["DISK"]
    try:
        with Ssh(fat, "barbara", "", *key) as c:
            c.wait(b"A}")
            for name in ("HOSTKEY.SYS", "USERID.SYS"):  # not for other users
                out = c.cmd(f"TYPE {name}", "A}")
                assert "KEY-----" not in out and "SHAZAM" not in out, out
        time.sleep(1)
    finally:
        end(sess, net)
    subprocess.run(["mcopy", "-n", "-i", img, "::HOSTKEY.SYS", "::SYSLOG.SYS", tmp], check=True)
    keygen("-l", "-f", private(m, f"{tmp}/HOSTKEY.SYS"))
    assert b"BARBARA 05 ON SSH" in open(f"{tmp}/SYSLOG.SYS", "rb").read()
    subprocess.run(["/usr/sbin/fsck.fat", "-n", img], check=True, stdout=subprocess.DEVNULL)


def private(m: Machine, path: str) -> str:
    """A copy that ssh-keygen takes: nobody else may read it."""
    copy = os.path.join(m.tmp, "copy")
    shutil.copy(path, copy)
    os.chmod(copy, 0o600)
    return copy


def test_unread(m: Machine) -> None:
    """A client that asks and never reads the answers doesn't take the memory of the others."""
    try:
        import paramiko
    except ImportError:
        print(f"{m.arch}: test_unread SKIPPED, it needs paramiko", flush=True)
        return
    sess, net = begin(m)
    s = socket.socket()
    s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
    s.settimeout(20)
    s.connect((THERE, 22))
    t = paramiko.Transport(s)
    try:
        t.connect(username="ann", password="pw")
        chan = t.open_session()
        chan.settimeout(20)
        chan.get_pty()
        chan.invoke_shell()
        text = b""
        while b"7A}" not in text:
            text += chan.recv(1000)

        # From now on nothing is read, and each request wants an answer.
        reading = threading.Event()
        read = t.packetizer.read_message

        def held():
            reading.wait()
            return read()

        t.packetizer.read_message = held
        sent = 0

        def ask() -> None:
            nonlocal sent
            for _ in range(60000):
                msg = paramiko.Message()
                msg.add_byte(bytes([80]))
                msg.add_string("keepalive@test")
                msg.add_boolean(True)
                t._send_message(msg)
                sent += 1

        thread = threading.Thread(target=ask, daemon=True)
        thread.start()
        before, still = 0, 0
        deadline = time.monotonic() + 30
        while thread.is_alive() and still < 3:
            assert time.monotonic() < deadline, f"the server still takes requests, {sent} so far"
            time.sleep(1)
            still = still + 1 if sent == before else 0
            before = sent
        print(f"{m.arch}: {sent} requests without reading, then the server took no more", flush=True)
        assert thread.is_alive(), "the server took everything"
        with Ssh(m, "barbara", "shazam") as c:
            c.wait(b"5A}")
            expect(c.cmd("TYPE USERID.SYS", "5A}"), "TYPE")
        # Reading again, everything goes on.
        reading.set()
        thread.join(40)
        assert not thread.is_alive() and sent == 60000, sent
        chan.send(b"USER\r")
        text = b""
        while b"Current user: 7" not in text:
            text += chan.recv(1000)
        wait_state(sess, "SSHD", "running", 1)
    finally:
        t.close()
        end(sess, net)


def test_no_random_numbers(m: Machine) -> None:
    if m.arch != "x64":
        return  # the firmware gives a seed there
    os.environ["RNG"] = ""
    sess, net = begin(m, ready=False)
    try:
        time.sleep(3)
        expect(sess.run_cmd("SSHD"), "SSHD: there are no random numbers")
        assert not os.path.exists(drive(m, "HOSTKEY.SYS"))
    finally:
        del os.environ["RNG"]
        end(sess, net)


run_sockets.TESTS = tuple(t for t in (test_password, test_keys, test_return, test_other_uses, test_limits, test_idle, test_places,
                                      test_unread, test_no_random_numbers)
                          if os.environ.get("ONLY", "") in t.__name__)
run_sockets.NETFRM = "NETFRM\nSOCMGR\nPTYMGR\n"
run_sockets.NAME = "SSH"

if __name__ == "__main__":
    sys.exit(run_sockets.main(os.path.abspath(__file__)))
