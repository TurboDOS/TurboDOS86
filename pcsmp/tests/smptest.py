#!/usr/bin/env python3
"""smptest.py - boot PC SMP with serial consoles in QEMU and test all its CPUs.

    pcsmp/tests/smptest.py [--boot fat|pxe] [--cpus 4] [--tests stress,copy,reset,dirs,special,serialno,print,many,frames,share,ping,telnet,ftp,random,ssh,detach,keys,exec,sftp,ansible,comm,agent]

It starts its own tdfsd and QEMU on 127.0.0.1, drives every console, prints
one PASS or FAIL line per check and a RESULT line, and exits with status 0 only
if every check passed. It stops what it started and deletes its work directory;
after a failure (or with --keep) the directory with all logs stays.

  stress  STRES386 on all APs at once: local FAT disk, then a tdfsd drive
  copy    every AP copies files between the drives; the host compares them
  reset   PCSRESET of an AP that holds files open and locked, that is in the
          middle of file I/O, and that hangs with a full receive ring. Another
          AP then checks that the files and locks are free, and that files the
          restarted AP opens stay open. The other APs copy files meanwhile.
          Drives: a CP/M slice (the master keeps its open files and locks),
          tdfsd (tdfsd keeps them) and FAT, which has neither: there the test
          only checks that the files and the drive stay usable.
  dirs    an AP whose current directories are not the root is started again: it
          must load its system, and begin in the root of the local FAT disk and
          of the tdfsd drive, while another AP stays in its directories
  special $.DIR and $.DSK on the CP/M slice, opened with a request for the S1
          byte (patch 1.43-01, now in FILMGR.A), on the master and on an AP
  serialno  T-function 12 returns 0 for the serial number, and version 1.4
  print   PRINT shows the spool drive and queue A of tdfsd, and what a program
          prints on the master and on an AP becomes a print job of tdfsd
  bootid  tdfsd stands still for 8 seconds: the master must not look restarted
  many    --many resets of random APs that hold files, are in the middle of
          file I/O or hang with a full receive ring, asked for on the master
          and on other APs in turn. After each one the files must be free and
          the AP must still be able to open them.
  watch   the watchdog of CKTSMPM restarts a dead AP (DEADAP, four ways to hang
          one), at most three times in a row, and leaves alone busy ones and
          a machine that was paused
  load    every AP loads OSSLAVES.SYS from A: through the master (CKTSMPM and
          DLCSMP): a new file after PCSRESET, no file, a wrong version, a short
          file, tdfsd stopped or started again in the middle, and a boot
          without the file. The master says why, in few lines, the AP waits,
          and starts when the file is there
  frames  INT 0x30 functions 242-244 (FAT boot only): NETECHO on AP 1 returns
          Ethernet frames to a host in this script (netpeer.py), alone and
          while the other APs run STRES386 and copies over the same card. Then
          the ways in which a program can end: the interface must be free again
  ping    TCPIP.386 on AP 1 (FAT boot only; build it in tools/tcpip386): ARP
          and pings, wrong ones, pings while the other APs run STRES386 and
          copies on a tdfsd drive over the same card, and the full load with
          TCPIP.386 idle
  share   functions 245-247 (FAT boot only): CONTAKE on AP 1 uses the console of
          AP 2 and gives it back in every way
  telnet  the Telnet server of TCPIP.386 on AP 1 (FAT boot only) for AP 2, 3 and,
          with more CPUs, up to 6, through QEMU's user network and from this
          script's own host, with pings all the time. First the login: users
          and passwords, the file of users missing, wrong, changed and away,
          the limits, and whose a detached session is
  ftp     the FTP server of TCPIP.386 on AP 1 (FAT boot only) through QEMU's
          user network, with ftplib, curl and wget and by hand: logins, paths
          and lists, files of many lengths to and from a FAT, a tdfsd and a
          CP/M drive, compared byte for byte, two users with Telnet and ping at
          once, aborted and lost transfers, a full disk, a file that is open
          elsewhere, wrong input. At the end fsck.fat looks at the FAT drive,
          which keeps what was written to it in this test
  random  TCPIPS.386 on AP 1 (FAT boot only, alone; make -C tools/tcpip386 all
          test), which starts the machine about 30 times: CPUs with and
          without what it needs, wolfSSL's own tests, RDRAND that is broken, the
          seed file and the host key at the first start and later, missing,
          damaged, read-only, on a full disk and when the power fails in the
          middle, a disk that forgets, and FTP, which must not give them away.
          ssh-keygen says whether the key is good
  ssh     the SSH server of TCPIPS.386 on AP 1 (FAT boot only; make -C
          tools/tcpip386 all test), with OpenSSH and, if they are installed or
          PLINK and DBCLIENT name them, PuTTY's plink and Dropbear's dbclient,
          with pings all the time: logins, algorithms, what it must refuse,
          sessions that go from SSH to Telnet and back, new keys, clients that
          vanish or stop reading, damaged input, too many connections. The
          memory of the machine must not have the private key after the end
  detach  ^S D in a session of TCPIPS.386 on AP 1 (FAT boot only; make -C
          tools/tcpip386 all test), with Telnet and the clients of the test ssh:
          at the prompt, while a program types, computes or waits after ^S, and
          keys that are no ^S D. The AP must go on, and not wait for a ^Q
  keys    logging on to that SSH server with a key (FAT boot only; make -C
          tools/tcpip386 all test): the file of AUTHKEYS, right and wrong, keys of
          others, keys and passwords mixed, an agent that signs with rubbish, and
          the file changed, too long or gone meanwhile
  exec    single commands over that SSH server (FAT boot only; make -C
          tools/tcpip386 all test): their output and status, wrong ones, too
          many at once, clients that go away, and programs that do not stop
  sftp    the SFTP server of TCPIPS.386 on AP 1 (FAT boot only; make -C
          tools/tcpip386 all test), with OpenSSH's sftp and scp, PuTTY's psftp
          if it is installed or PSFTP names it, and requests made here: files
          of many lengths on a FAT, a tdfsd and a CP/M drive, right and wrong
          requests, uploads as WinSCP sends them, lost connections, too much
          sent ahead, garbage, a full disk, and two users with FTP, Telnet,
          SSH and ping at once
  ansible the Ansible collection of tools/ansible with TCPIPS.386 on AP 1 (FAT boot
          only; make -C tools/tcpip386 all test): its own test, on a FAT and a tdfsd
          drive. ANSIBLE_PYTHON names a python with ansible-core and paramiko, if
          python3 has not got them
  comm    the comm channels of the master (COMPC, T-functions 34 to 40) with
          COM2, whose other end is this script: nothing touches the port
          before a program uses it, then COMTEST on AP 1 returns every byte,
          alone and under load, the host sends more than fits, does not
          read, or goes away, and COMIO uses it as a 16-bit program on the
          master and an AP. Then the machine starts without that port
  agent   the QEMU guest agent of TCPIP.386 on AP 1 (FAT boot only) on COM2:
          nothing touches the port without an AGENT line, then every command
          as Proxmox sends it, wrong and long lines, hosts that go away or do
          not read, pings with FTP and Telnet at once. Then the host switches
          the machine off and restarts it while an AP has a grown file open
          and an upload runs: fsck.fat and POWER look at what is on the disk.
          At the end a machine whose ACPI tables are not QEMU's, as on a real
          PC, where the port must stay as it is

Before: pcsmp/build.sh, make -C tools/tlink86, pcsmp/tests/build.sh and
CONSOLE=serial pcsmp/mkfatimg.sh work/pcsmp-serial.img.
"""
import argparse, base64, ctypes, ftplib, hashlib, io, json, mmap, os, pty, random, re, select, shutil, signal, socket, struct, subprocess
import sys, tempfile, threading, time, traceback
from datetime import datetime, timedelta, timezone
from zoneinfo import ZoneInfo
import netpeer
from netpeer import ARP, BCAST, IPV4

HERE = os.path.dirname(os.path.realpath(__file__))
REPO = os.path.realpath(f'{HERE}/../..')
HOME = os.path.expanduser('~')

ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument('--boot', choices=('fat', 'pxe'), default='fat')
ap.add_argument('--cpus', type=int, default=4, help='3 to 12 (default 4)')
ap.add_argument('--tests', default='stress,copy,reset')
ap.add_argument('--base', type=int, default=4350, help='console port base: master base+1, AP k base+1+k')
ap.add_argument('--ether', type=int, default=7811, help='tdfsd UDP port; +1 (QEMU), +2 (tdfsd TCP) and for the network tests +3 to +11 (+5, +8 to +11 TCP) are used too')
ap.add_argument('--image', default=f'{REPO}/work/pcsmp-serial.img')
ap.add_argument('--build', default=f'{REPO}/work/pcsmpbuild', help='output directory of pcsmp/build.sh')
ap.add_argument('--programs', default=f'{REPO}/work/tpc3test', help='output directory of pcsmp/tests/build.sh')
ap.add_argument('--tcpip', default=f'{REPO}/tools/tcpip386', help='directory with TCPIP.386 and TCPIP.CFG')
ap.add_argument('--secure', action='store_true', help='ping, telnet, ftp and agent with TCPIPS.386, under the name TCPIP.386')
ap.add_argument('--tdfsd', default=os.environ.get('TDFSD', f'{REPO}/../tdfsd/tdfsd'))
ap.add_argument('--dist86', default=os.environ.get('DIST86', f'{HOME}/src/turbodos86'), help='TurboDOS 86 .CMD files')
ap.add_argument('--rounds', type=int, default=2, help='copy rounds for each AP')
ap.add_argument('--busy', type=int, default=3, help='resets in the middle of file I/O, for each drive and AP')
ap.add_argument('--many', type=int, default=60, help='resets in the test many')
ap.add_argument('--from-master', action='store_true', help='test many: PCSRESET on the master only')
ap.add_argument('--seed', type=int, default=1, help='test many: which AP, drive and state')
ap.add_argument('--states', default='HWWR', help='test many: what the APs do: H holds files, W file I/O, R full ring')
ap.add_argument('--ring-drive', default='', help='test many: where the state R loads its file (default: the local disk, FAT boot; '
                'tdfsd, PXE boot)')
ap.add_argument('--work', default=f'{REPO}/work', help='where the run directory is made')
ap.add_argument('--keep', action='store_true')
A = ap.parse_args()
TESTS = A.tests.split(',')
NETTEST = bool({'frames', 'share', 'ping', 'telnet', 'ftp', 'random', 'ssh', 'detach', 'keys', 'exec', 'sftp', 'ansible', 'agent'} & set(TESTS))
TCPTEST = bool({'telnet', 'ftp', 'random', 'ssh', 'detach', 'keys', 'exec', 'sftp', 'ansible', 'agent'} & set(TESTS))
KEEPS = bool({'ftp', 'random', 'ssh', 'detach', 'keys', 'exec', 'sftp', 'ansible', 'agent'} & set(TESTS))             # the machine writes to its disk image
if not 3 <= A.cpus <= 12 or set(TESTS) - {'stress', 'copy', 'reset', 'dirs', 'special', 'serialno', 'print', 'bootid', 'many', 'pause', 'watch', 'load', 'frames', 'share', 'ping', 'telnet', 'ftp', 'random', 'ssh', 'detach', 'keys', 'exec', 'sftp', 'ansible', 'comm', 'agent'}:
    ap.error('--cpus must be 3 to 12, --tests a list of stress, copy, reset, dirs, special, serialno, print, bootid, many, pause, watch, load, frames, share, ping, telnet, ftp, random, ssh, keys, exec, sftp, ansible, comm, agent')
if NETTEST and A.boot != 'fat': ap.error('frames, share, ping, telnet, ftp, random, ssh, keys, exec, sftp, ansible and agent need --boot fat (virtio-net)')
if TCPTEST and A.cpus < 4: ap.error('telnet, ftp, random, ssh, keys, exec, sftp, ansible and agent need at least 4 CPUs')
if 'random' in TESTS and TESTS != ['random']: ap.error('random starts the machine again and again: run it alone')
if 'agent' in TESTS and TESTS != ['agent']: ap.error('agent switches the machine off: run it alone')
if A.secure and 'random' in TESTS: ap.error('random has TCPIPS.386 anyway')
APS = list(range(1, A.cpus))
IDS = '0123456789AB'
FAT = A.boot == 'fat'
# drives as the consoles see them, and the host directory behind the tdfsd ones
LOCAL = 'A' if FAT else 'O'             # FAT partition of the disk image
CPM = 'K'                               # CP/M (hd1k) slice of the disk image
NET = 'E' if FAT else 'A'               # tdfsd drive A
SRC, OUT = ('F', 'G') if FAT else ('B', 'C')
PROG = 'A:'                             # both boots have the programs on A:

os.makedirs(A.work, exist_ok=True)
RUN = tempfile.mkdtemp(prefix=f'smptest-{A.boot}-c{A.cpus}-', dir=A.work)
lock = threading.Lock()
npass = nfail = 0
logf = open(f'{RUN}/test.log', 'w')

def say(s):
    s = time.strftime('%H:%M:%S ') + s
    with lock:
        print(s, flush=True); logf.write(s + '\n'); logf.flush()

def check(ok, what, detail=''):
    global npass, nfail
    with lock:
        if ok: npass += 1
        else: nfail += 1
    say(('PASS ' if ok else 'FAIL ') + what + ('' if ok or not detail else f' -- {detail}'))
    return ok

class Hang(Exception): pass

UNKNOWN = 'Command not found'

# a line of CKTSMPM about an AP may come right after the prompt
PROMPT = re.compile(r'\n\d{0,2}[A-P](?:\\\S*)?\}\s*(?:AP \d+ stopped: [^\n]*\s*|AP(?: \d+)+ (?:cannot load|loaded) [^\n]*\s*)*\Z')

class Console:
    """One telnet console; 0 is the master, k is AP k."""
    def __init__(self, k):
        self.k, self.name = k, 'master' if k == 0 else f'AP{k}'
        self.log = open(f'{RUN}/console-{k:02d}.log', 'a')
        self.raw = b''
        self.sock = socket.create_connection(('127.0.0.1', A.base + 1 + k), timeout=10)

    def read(self, wait):
        if not select.select([self.sock], [], [], wait)[0]: return ''
        d = self.sock.recv(8192)
        if not d: raise Hang(f'{self.name}: connection closed')
        d, self.raw, out, i = self.raw + d, b'', bytearray(), 0
        while i < len(d):                       # answer and remove telnet options
            if d[i] != 255: out.append(d[i]); i += 1; continue
            n = 3 if i + 1 < len(d) and 251 <= d[i+1] <= 254 else 2
            if i + n > len(d): self.raw = d[i:]; break
            if d[i+1] == 253: self.sock.sendall(bytes([255, 251 if d[i+2] in (1, 3) else 252, d[i+2]]))
            i += n
        text = out.decode('latin1').replace('\r', '').replace('\0', '')
        self.log.write(text); self.log.flush()
        return text

    def flush(self):
        while self.read(0.3): pass

    def send(self, text):
        for ch in text.encode(): self.sock.sendall(bytes([ch])); time.sleep(0.01)

    def until(self, done, timeout, what):
        buf, end = '', time.time() + timeout
        while True:
            x = self.read(0.2); buf += x
            if not x and done(buf): return buf
            if time.time() > end:
                raise Hang(f'{self.name}: {what}: nothing after {timeout} s; last text {buf[-200:]!r}')

    def cmd(self, text, timeout=300):
        self.flush(); self.send(text + '\r')
        return self.known(text, self.until(PROMPT.search, timeout, f'[{text}]'))

    def start(self, text, word, timeout=60):
        """Run a program that does not end; wait until it prints word."""
        self.flush(); self.send(text + '\r')
        o = self.known(text, self.until(lambda b: word in b or PROMPT.search(b), timeout, f'[{text}]'))
        if word not in o: raise Hang(f'{self.name}: [{text}] ended: {o[-200:]!r}')
        return o

    def known(self, text, out):
        if UNKNOWN in out: raise Hang(f'{self.name}: [{text}]: TurboDOS says {UNKNOWN!r}')
        return out

    def start(self, text, word, timeout=120):
        """Run a program that does not end; wait until it prints word."""
        self.flush(); self.send(text + '\r')
        return self.known(text, self.until(lambda b: word in b.split('\n', 1)[-1] or PROMPT.search(b), timeout, f'[{text}]'))

    def listed(self, drive, name):
        """Does DIR count this file? (Its heading repeats the name in any case.)"""
        o = self.cmd(f'DIR {drive}:{name}')
        m = re.search(r'1 FILE |No file', o)
        if not m: raise Hang(f'{self.name}: DIR {drive}:{name} gave {o[-200:]!r}')
        return m[0] != 'No file'

    def delete(self, drive, name):
        """Delete one file. ;N: no questions. Returns what went wrong, or ''."""
        if not self.listed(drive, name): return f'DIR does not show {drive}:{name} before DELETE'
        o = self.cmd(f'DELETE {drive}:{name} ;N')
        if not re.search(r'\.\w+ +deleted', o): return f'DELETE {drive}:{name}: {o[-150:]!r}'
        return f'DIR still shows {drive}:{name} after DELETE' if self.listed(drive, name) else ''

def parallel(jobs):
    """Run (console, function) pairs at the same time; a hang is a FAIL."""
    def one(con, fn):
        try: fn(con)
        except Hang as e: check(False, f'{con.name} answers', str(e))
        except Exception: check(False, f'{con.name} test script', traceback.format_exc())
    ts = [threading.Thread(target=one, args=j) for j in jobs]
    for t in ts: t.start()
    return ts

def join(ts):
    for t in ts: t.join()

# ---- the machine -----------------------------------------------------------
procs = []

def port_free(kind, port):
    s = socket.socket(socket.AF_INET, kind)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, kind == socket.SOCK_STREAM)     # old connections do not count
    try: s.bind(('127.0.0.1', port)); return True
    except OSError: return False
    finally: s.close()

def add_cpm(image):
    """Add an empty 8 MB CP/M partition (type 2Eh) after the FAT one."""
    with open(image, 'r+b') as f:
        start = (f.seek(0, 2) // 512 + 2047) // 2048 * 2048
        f.seek(start * 512); f.write(b'\xE5' * (16384 * 512))
        f.seek(446 + 16); f.write(struct.pack('<8BII', 0, 0xFE, 0xFF, 0xFF, 0x2E, 0xFE, 0xFF, 0xFF, start, 16384))

def start_tdfsd():
    p = subprocess.Popen([A.tdfsd, '-c', f'{RUN}/tdfsd.conf', '-v'], stdin=subprocess.DEVNULL,
                         stdout=open(f'{RUN}/tdfsd.log', 'a'), stderr=subprocess.STDOUT)
    procs[:1] = [p]

def boot():
    for p in [A.ether + 2] + [A.ether + 5] * TCPTEST + [A.ether + n for n in (8, 9, 10, 11) if KEEPS] + [A.base + 1 + k for k in range(A.cpus)]:
        if not port_free(socket.SOCK_STREAM, p): raise SystemExit(f'TCP port {p} is in use')
    for p in (A.ether, A.ether + 1) + ((A.ether + 3, A.ether + 4) if NETTEST else ()) + ((A.ether + 6, A.ether + 7) if TCPTEST else ()):
        if not port_free(socket.SOCK_DGRAM, p): raise SystemExit(f'UDP port {p} is in use')
    drives = {d: f'{RUN}/drives/{d}' for d in 'ABCDEFGHIJ'}
    for d in list(drives.values()) + [f'{RUN}/drives/spool']: os.makedirs(d)
    for f in ('COPY', 'DELETE', 'TYPE') + ('AUTOLOAD', 'RENAME') * TCPTEST: shutil.copyfile(f'{A.dist86}/{f}.CMD', f'{drives["A"]}/{f}.CMD')
    for f in ('PCSLIST.CMD', 'PCSRESET.CMD', 'DIR.CMD', 'CD.CMD', 'MKDIR.CMD', 'OSSLAVEC.SYS', 'OSSLAVES.SYS', 'TPC3.CMD'): shutil.copyfile(f'{A.build}/{f}', f'{drives["A"]}/{f}')
    big = os.urandom(300 * 128)
    open(f'{RUN}/BIGFILE.DAT', 'wb').write(big)
    progs = [f'{A.programs}/{f}' for f in ('STRES386.386', 'HOLD386.386', 'RINGFUL.CMD', 'DEADAP.CMD', 'SPIN386.386', 'SPIN86.CMD', 'SPINDOS.COM')] + [f'{RUN}/BIGFILE.DAT']
    progs += [f'{A.programs}/{f}.386' for f in ('NETECHO', 'CONTAKE') if NETTEST]
    if 'special' in TESTS: progs.append(f'{A.programs}/SPFOPEN.CMD')
    if 'serialno' in TESTS: progs.append(f'{A.programs}/TFN12.CMD')
    if 'print' in TESTS: progs.append(f'{A.dist86}/PRINT.CMD')
    if 'comm' in TESTS: progs += [f'{A.programs}/{f}' for f in ('COMTEST.386', 'COMIO.CMD')]
    if 'agent' in TESTS: progs.append(f'{A.programs}/POWER.386')
    if {'ping', 'telnet', 'ftp', 'agent'} & set(TESTS): progs += [f'{A.tcpip}/TCPIP.386', f'{A.tcpip}/TCPIP.CFG']
    if {'random', 'ssh', 'detach', 'keys', 'exec', 'sftp', 'ansible'} & set(TESTS): progs += [f'{A.tcpip}/TCPIPS.386', f'{A.tcpip}/build/test/WOLFTEST.386']
    if A.secure:                                # it asks for TCPIPS.CFG if nobody names a file
        os.makedirs(f'{RUN}/secure')
        shutil.copyfile(f'{A.tcpip}/TCPIPS.386', f'{RUN}/secure/TCPIP.386')
        shutil.copyfile(f'{A.tcpip}/TCPIP.CFG', f'{RUN}/secure/TCPIPS.CFG')
        progs = [p for p in progs if not p.endswith('/TCPIP.386')] + [f'{RUN}/secure/TCPIP.386', f'{RUN}/secure/TCPIPS.CFG']
    image = f'{RUN}/disk.img'
    shutil.copyfile(A.image, image); add_cpm(image)
    for f in progs:
        shutil.copyfile(f, f'{drives["A"]}/{os.path.basename(f)}')
        subprocess.run(['mcopy', '-o', '-i', f'{image}@@1048576', f, '::/'], check=True)
    if {'ftp', 'sftp', 'ansible'} & set(TESTS): ftp_image(image)
    with open(f'{RUN}/tdfsd.conf', 'w') as f:
        f.write(f'node = 0x0101\nlisten = 127.0.0.1:{A.ether + 2}\nether = udp:127.0.0.1:{A.ether}\n'
                f'sysdir = {drives["A"]}\nsysdrive = A\nspooldir = {RUN}/drives/spool\nnodefile = {RUN}/nodes\n')
        for d, p in drives.items(): f.write(f'drive {d} = {p}\n')
    start_tdfsd()
    time.sleep(0.5)
    if procs[0].poll() is not None: raise SystemExit(f'tdfsd did not start, see {RUN}/tdfsd.log')
    if {'random', 'ssh', 'detach', 'keys', 'exec', 'sftp', 'ansible'} & set(TESTS): random_image(image)
    if {'ssh', 'detach', 'keys', 'exec', 'sftp', 'ansible'} & set(TESTS): ssh_image(image)
    return power_on(image)

def power_on(image, **more):
    """Start the machine (again): its consoles"""
    env = dict(os.environ, CPUS=str(A.cpus), BIND='127.0.0.1', BASE=str(A.base), TDFSD_ETHER=str(A.ether),
               NET_PORT=str(A.ether + 1), NBP=f'{A.build}/bootsmc.0', TFTP=f'{RUN}/tftp',
               MAC=f'52:54:00:{A.ether >> 8:02x}:{A.ether & 255:02x}:{0x5a if FAT else 0x5b:02x}')
    env['TMPDIR'] = RUN                         # QEMU keeps what the VM writes to its disk there, not in /var/tmp
    if {'pause', 'watch', 'load', 'ssh', 'comm', 'agent'} & set(TESTS): env['QMP'], env['RAMFILE'] = f'{RUN}/qmp', f'{RUN}/ram'
    if NETTEST:
        global peer
        if 'peer' not in globals(): peer = netpeer.IPPeer(A.ether + 4, '192.168.0.10')
        env['PEER'] = str(A.ether + 4)
        if TCPTEST:
            env['TELNET'], env['TELNET_PEER'] = str(A.ether + 5), str(A.ether + 7)
            if len(procs) < 2: peer.bridge(A.ether + 7)
        if KEEPS: env['FTP'], env['FTP_DATA'], env['SNAPSHOT'], env['SSH_PORT'] = str(A.ether + 8), str(A.ether + 9), 'off', str(A.ether + 11)
    if {'comm', 'agent'} & set(TESTS): env['HOSTPORT'] = f'{RUN}/hostport'
    env.update(more)
    procs[1:] = [subprocess.Popen([f'{REPO}/pcsmp/run-serial.sh', A.boot, image], env=env, stdin=subprocess.DEVNULL,
                                  stdout=open(f'{RUN}/qemu.log', 'w'), stderr=subprocess.STDOUT)]
    say(f'tdfsd pid {procs[0].pid}, QEMU pid {procs[1].pid}, logs in {RUN}')
    end = time.time() + 240
    cons = []
    while len(cons) < A.cpus:                   # QEMU listens on all of them at once
        try: cons.append(Console(len(cons)))
        except OSError:
            if time.time() > end or procs[1].poll() is not None: raise SystemExit(f'QEMU did not start, see {RUN}/qemu.log')
            time.sleep(0.5)
    def prompt(con):
        while True:
            con.send('\r')
            try: con.until(PROMPT.search, 5, 'prompt'); return
            except Hang:
                if time.time() > end: raise
    before = nfail
    join(parallel([(c, prompt) for c in cons]))
    check(nfail == before, f'boot: the master and {A.cpus - 1} APs show a prompt')
    if nfail > before: raise SystemExit
    try: o = cons[1].cmd('NOSUCHCM'); seen = False
    except Hang as e: o, seen = str(e), UNKNOWN in str(e)
    check(seen, 'the script notices an unknown command', o)
    return cons

def stop():
    for p in reversed(procs):
        if p.poll() is None:
            p.send_signal(signal.SIGCONT)
            p.terminate()
            try: p.wait(10)
            except subprocess.TimeoutExpired: p.kill(); p.wait()

# ---- stress ----------------------------------------------------------------
def stres(con, drive):
    con.cmd(f'{drive}:')
    try:
        fat = ' FAT' if drive == LOCAL else ''
        o = con.cmd(f'{PROG}STRES386 {IDS[con.k]}{fat}', 900)
    finally: con.cmd('A:')
    m = re.search(r'RESULT id=\w PASS=(\d+) FAIL=(\d+)', o)
    bad = [l.strip() for l in o.split('\n') if '[FAIL]' in l]
    want = 12 if fat else 11
    check(m and (int(m[1]), int(m[2])) == (want, 0), f'{con.name} STRES386 on {drive}: ({want} suites)',
          '; '.join(bad) or o[-300:])

def test_stress(cons):
    for drive in (LOCAL, NET):
        say(f'--- STRES386 on all {len(APS)} APs at once, drive {drive}:')
        join(parallel([(c, lambda c: stres(c, drive)) for c in cons[1:]]))

# ---- copy and compare --------------------------------------------------------
SIZES = (1, 128, 129, 16384, 65536, 307200)

def host(drive): return f'{RUN}/drives/{chr(ord(drive) - (4 if FAT else 0))}'

def copies(con, tag, sizes=SIZES):
    """tdfsd -> local FAT disk -> tdfsd, then compare on the host."""
    k, bad = IDS[con.k], []
    for i, size in enumerate(sizes):
        data = os.urandom(size)
        src, tmp, out = f'S{k}{tag}{i}.DAT', f'L{k}{tag}{i}.DAT', f'D{k}{tag}{i}.DAT'
        open(f'{host(SRC)}/{src}', 'wb').write(data)
        for a, b in ((f'{SRC}:{src}', f'{LOCAL}:{tmp}'), (f'{LOCAL}:{tmp}', f'{OUT}:{out}')):
            o = con.cmd(f'COPY {a} {b}', 600)
            if 'copied' not in o: bad.append(f'COPY {a} {b}: {o[-150:]!r}')
        try: got = open(f'{host(OUT)}/{out}', 'rb').read()
        except OSError: got = b''
        # a copy may be padded to whole 128-byte records
        if got[:size] != data or len(got) not in (size, (size + 127) // 128 * 128):
            bad.append(f'{size} bytes: got {len(got)}, contents {"equal" if got[:size] == data else "differ"}')
        else: os.unlink(f'{host(OUT)}/{out}')
        left = con.delete(LOCAL, tmp)
        if left: bad.append(left)
    return check(not bad, f'{con.name} copy and compare {tag} ({len(sizes)} files)', '; '.join(bad))

def test_copy(cons):
    say(f'--- copy and compare on all {len(APS)} APs at once')
    def job(con):
        for r in range(A.rounds): copies(con, f'C{r}')
    join(parallel([(c, job) for c in cons[1:]]))

# ---- reset -------------------------------------------------------------------
HELD = 'missing=0 busy=4 free=1 lock=held'
FREE = 'missing=0 busy=0 free=5 lock=free'
NOLOCKS = 'missing=0 busy=0 free=5 lock=none'       # always so on FAT

def hold(con, drive, mode, i):
    con.cmd(f'{drive}:')
    o = con.start(f'{PROG}HOLD386 {mode} {i}', 'HOLDING')
    return check('HOLDING' in o, f'{con.name} opens and locks files on {drive}: (HOLD386 {mode})', o[-200:])

def probe(con, drive, i, want, what):
    if drive == LOCAL: want, what = NOLOCKS, f'FAT files can be used: {what}'
    con.cmd(f'{drive}:')
    o = con.cmd(f'{PROG}HOLD386 P {i}'); con.cmd('A:')
    m = re.search(r'PROBE (.*)', o)
    return check(m and m[1].strip() == want, what, f'{con.name} sees {m[1].strip() if m else o[-200:]!r}, not {want!r}')

def reset(cons, k, by=0):
    o = cons[by].cmd(f'{PROG if by else ""}PCSRESET {k}', 120)
    check('reset sent' in o and ('restarted' in o or A.from_master), f'PCSRESET {k} on {cons[by].name}', o[-200:])
    con = cons[k]
    # only the banner of the restarted AP ends in a prompt without a command
    con.until(PROMPT.search, 120, 'prompt after the reset')
    check(True, f'AP{k} is back at its prompt')

def hung_lines(k, why='it took no messages', then='Starting it again'):
    return len(re.findall(rf'AP {k} stopped: {why}\. {then}', open(f'{RUN}/console-00.log', errors='replace').read()))

def hung_checks(cons, k, watch, lines):
    """CKTSMPM has stopped AP k, says so, starts it again, and serves the others."""
    for c in (cons[watch], cons[0]):
        for d in ('A', NET):
            t = time.time()
            try: o = c.cmd(f'{PROG if c.k else "A:"}DIR {d}:NOSUCH.FIL', 20)
            except Hang as e: check(False, f'{c.name} answers while AP{k} hangs', str(e)); return
        check(time.time() - t < 10, f'{c.name} answers while AP{k} hangs')
    cons[k].until(PROMPT.search, 60, 'prompt after the automatic restart')
    o = cons[0].cmd('PCSLIST')
    check(re.search(rf'\n\s*{k}\s+UP', o), f'AP{k} is back without PCSRESET', o)
    check(hung_lines(k) == lines, f'one line about AP{k} on the console of the master', f'{hung_lines(k)}, not {lines}')

def reset_one(cons, k, watch):
    con, other = cons[k], cons[watch]
    for drive in (CPM, NET, LOCAL):
        w = f'{drive}: (AP{k})'
        say(f'--- reset AP{k} while it holds files on {drive}:')
        hold(con, drive, 'H', 1)
        probe(other, drive, 1, HELD, f'before the reset AP{watch} finds them in use on {w}')
        reset(cons, k)
        # AP k must stay idle here. The end of any command it runs closes the
        # files of the old session too, as that had the same process id.
        time.sleep(5)
        probe(other, drive, 1, FREE, f'files and locks are free while the restarted AP is idle on {w}')
        say(f'--- reset AP{k} while it holds files on {drive}:, then open others at once')
        hold(con, drive, 'H', 1)
        reset(cons, k)
        hold(con, drive, 'H', 2)
        time.sleep(3)
        probe(other, drive, 1, FREE, f'files and locks of the old session are free on {w}')
        probe(other, drive, 2, HELD, f'files and locks of the new session are kept on {w}')
        con.send(' '); con.until(PROMPT.search, 60, 'end of HOLD386')
        probe(other, drive, 2, FREE, f'the new session closes its files on {w}')
        for n in range(A.busy):
            say(f'--- reset AP{k} in the middle of file I/O on {drive}:, {n + 1} of {A.busy}')
            hold(con, drive, 'W', 3)
            time.sleep(1 + random.random())
            reset(cons, k)
            time.sleep(5)
            probe(other, drive, 3, FREE, f'files and locks are free after a reset during I/O on {w}')
        say(f'--- reset AP{k} while it hangs with a full receive ring, file on {drive}:')
        con.cmd('A:')
        lines = hung_lines(k)
        con.start(f'{PROG}RINGFUL {drive}', 'HUNG')
        hung_checks(cons, k, watch, lines + 1)
        reset(cons, k)
        join(parallel([(other, lambda c: copies(c, 'RF', SIZES[:4])), (con, lambda c: copies(c, 'RF', SIZES[:4]))]))
        for i in (1, 2, 3): con.cmd(f'{drive}:'); con.cmd(f'{PROG}HOLD386 D {i}')
        con.cmd('A:')
        if drive != CPM: stres(con, drive)

def test_reset(cons):
    targets = [1] if len(APS) < 3 else [1, APS[-1]]
    o = cons[0].cmd(f'A:COPY A:BIGFILE.DAT {CPM}:BIGFILE.DAT ;N', 120)   # for RINGFUL; the drive is empty
    check('copied' in o, f'BIGFILE.DAT is on {CPM}:', o)
    for k in targets:
        watch = 2
        done = threading.Event()
        def load(con):
            n = 0
            while not done.is_set(): copies(con, f'X{n % 10}', SIZES[2:5]); n += 1
        # no more than three, so that a host with other work keeps up
        ts = parallel([(cons[j], load) for j in APS if j not in (k, watch)][:3])
        try: reset_one(cons, k, watch)
        except Hang as e: check(False, f'reset of AP{k}: every console answers', str(e))
        finally: done.set(); join(ts)
    o = cons[0].cmd('PCSLIST'); logf.write(o + '\n')
    check(len(re.findall(r'\n\s*\d+\s+UP', o)) == len(APS), f'PCSLIST shows {len(APS)} APs up', o)

def test_dirs(cons):
    say('--- reset AP1 while its current directories are not the root')
    a, b = cons[1:3]
    def where(con, drive): return re.findall(rf'\n({drive}:\S+)', con.cmd(f'CD {drive}:'))[-1:]
    for d in (LOCAL, NET):
        a.cmd(f'MKDIR {d}:SUBDIR')
        for con in (a, b):
            con.cmd(f'CD {d}:SUBDIR'); at = where(con, d)
            check(at == [f'{d}:\\SUBDIR'], f'{con.name} is in {d}:\\SUBDIR', str(at))
    reset(cons, 1)
    for d in (LOCAL, NET):
        at = where(a, d); check(at == [f'{d}:\\'], f'AP1 begins in the root of {d}:', str(at))
        at = where(b, d); check(at == [f'{d}:\\SUBDIR'], f'AP2 is still in {d}:\\SUBDIR', str(at))
        b.cmd(f'CD {d}:/')

def test_special(cons):
    """The special files $.DIR and $.DSK opened with FCB.CR = FFh"""
    say(f'--- special files on {CPM}: opened with a request for the S1 byte')
    cons[0].cmd(f'A:COPY {NET}:COPY.CMD {CPM}:COPY.CMD ;N', 120)
    for con in cons[:2]:
        o = con.cmd(f'{PROG}SPFOPEN {CPM}')
        for f in ('$       DIR', '$       DSK', 'COPY    CMD'): check(f'{f} OPEN=00 S1=00 READ=00' in o, f'{con.name}: {f} opens, S1 is 0, and it reads', o[-300:])
        check('NOSUCH  FIL OPEN=FF' in o, f'{con.name}: a file that is not there does not open', o[-300:])

def test_serialno(cons):
    """TurboDOS 1.44 has no serial number: T-function 12 returns 0"""
    say('--- T-function 12: no serial number')
    for con in cons[:2]:
        o = con.cmd(f'{PROG}TFN12')
        check('ORIGIN=0000 UNIT=0000 VERSION=14' in o, f'{con.name}: origin and unit are 0, version 1.4', o[-200:])

def test_print(cons):
    """Queue A is tdfsd's, so the spool drive must be one of tdfsd's drives"""
    say('--- print: a spooled job gets to tdfsd')
    spool = f'{RUN}/drives/spool'
    for con in cons[:2]:
        drive = 'F' if FAT else 'BA'[con.k]     # OSSLAVES has no SPLDRV: the system disk
        o = con.cmd(f'{PROG}PRINT')
        check(f'SPOOLER on DRIVE {drive} to QUEUE A' in ' '.join(o.split()), f'{con.name}: PRINT shows drive {drive} and queue A', o[-200:])
        old = set(os.listdir(spool))
        o = con.cmd('DIR A:PCSLIST.CMD ;L')
        end = time.time() + 10
        while not (new := [f for f in set(os.listdir(spool)) - old if f.endswith('.prn')]) and time.time() < end: time.sleep(0.2)
        text = open(f'{spool}/{new[0]}', 'rb').read() if new else b''
        check(len(new) == 1 and b'PCSLIST' in text, f'{con.name}: DIR ;L is one job of printer A with the listing in it', f'{new} {text[:80]!r} {o[-200:]!r}')
    left = [f'{d}:{f}' for d in 'ABCDEFGHIJ' for f in os.listdir(f'{RUN}/drives/{d}') if f.startswith('-PRINT')]
    check(not left, 'tdfsd has deleted the spool files', str(left))

def test_bootid(cons):
    """The circuit driver's HELLO has a random boot id, and it stays the same"""
    say('--- tdfsd stands still for 8 s: the master must not look restarted')
    def log(): return open(f'{RUN}/tdfsd.log').read()
    before = log()
    ids = re.findall(r'boot id ([0-9A-F]{8})', before)      # the last: a boot loader has its own
    # the middle bytes came from CRASHN once, which is zero
    check(ids and int(ids[-1], 16) & 0xFFFF00, 'the boot id is random in its middle bytes', str(ids))
    procs[0].send_signal(signal.SIGSTOP); time.sleep(8); procs[0].send_signal(signal.SIGCONT); time.sleep(5)
    new = log()[len(before):]
    check('restarted' not in new and 'sessions dropped' not in new, 'tdfsd sees no restart after it', new[-300:])
    for con in cons[:2]:
        o = con.cmd(f'DIR {NET}:COPY.CMD')
        check(re.search(r'[1-9]\d* FILES? ', o), f'{con.name}: DIR {NET}: works after it', o[-200:])

def test_many(cons):
    """Files stay under the same names, so one that is still open shows at once."""
    rnd, n = random.Random(A.seed), 0
    for n in range(1, A.many + 1):
        k = rnd.choice(APS); con = cons[k]
        other = cons[rnd.choice([j for j in APS if j != k])]
        by = 0 if A.from_master or n % 2 else other.k
        mode = rnd.choice(A.states)
        drive = rnd.choice((CPM, NET)) if mode != 'R' else A.ring_drive or 'A'
        say(f'--- reset {n} of {A.many}: AP{k}, HOLD386 {mode} on {drive}:, by {cons[by].name}' if mode != 'R' else
            f'--- reset {n} of {A.many}: AP{k}, hung with a full ring, {drive}:, by {cons[by].name}')
        if mode == 'R':
            con.cmd('A:'); con.start(f'{PROG}RINGFUL {drive}', 'HUNG')
        elif not hold(con, drive, mode, k): return
        time.sleep(rnd.random())
        reset(cons, k, by)
        if mode != 'R' and not probe(other, drive, k, FREE, f'files and locks are free after reset {n}'): return
    for con in cons[1:]:
        for d in (CPM, NET):
            hold(con, d, 'H', con.k); con.send(' '); con.until(PROMPT.search, 60, 'end of HOLD386')
            con.cmd(f'{PROG}HOLD386 D {con.k}')
        con.cmd('A:')
    check(True, f'{n} resets, and every AP still opens files on both drives')

# ---- pause -------------------------------------------------------------------
class Qmp:
    def __init__(self):
        self.s = socket.socket(socket.AF_UNIX); self.s.connect(f'{RUN}/qmp')
        self.f = self.s.makefile('rw'); self.f.readline(); self('qmp_capabilities')
    def __call__(self, what, **args):
        self.f.write(json.dumps({'execute': what, 'arguments': args}) + '\n'); self.f.flush()
        while True:
            r = json.loads(self.f.readline())
            if 'return' in r: return r['return']
            if 'error' in r: raise OSError(str(r['error']))

def hold_threads(tids, seconds, wanted=lambda: True):
    """Stop threads of QEMU from outside: the host gives a virtual CPU no time.
    If wanted() is not true soon after, let them go on and try again."""
    libc = ctypes.CDLL(None, use_errno=True)
    libc.ptrace.argtypes, libc.ptrace.restype = [ctypes.c_long] * 4, ctypes.c_long
    libc.waitpid.argtypes = [ctypes.c_int, ctypes.c_void_p, ctypes.c_int]
    def ptrace(req, tid):
        if libc.ptrace(req, tid, 0, 0) < 0: raise OSError(ctypes.get_errno(), f'ptrace {req:#x}')
    end = time.time() + 20
    while time.time() < end:
        for t in tids: ptrace(0x4206, t); ptrace(0x4207, t)     # SEIZE, INTERRUPT
        for t in tids: libc.waitpid(t, None, 0x40000000)        # __WALL
        soon = time.time() + 1
        while not (ok := wanted()) and time.time() < soon: time.sleep(0.005)
        if ok: time.sleep(seconds)
        for t in tids: ptrace(17, t)                            # DETACH
        if ok: return
        time.sleep(0.02)
    check(False, 'the receive ring of AP2 fills up')

def selfsum():
    """A 48 KB CP/M-86 program that adds up its own bytes: LOADED OK or DAMAGED."""
    pad = os.urandom(0xBC00); at = 0x200
    total = sum(struct.unpack(f'<{len(pad) // 2}H', pad)) & 0xFFFF
    code = bytes.fromhex('8cc88ed8be') + struct.pack('<H', at)          # DS = CS, SI = pad
    code += b'\xb9' + struct.pack('<H', len(pad) // 2) + bytes.fromhex('31dbfcad01c3e2fb')
    code += b'\xba' + struct.pack('<H', 0x180) + b'\x81\xfb' + struct.pack('<H', total)
    code += b'\x74\x03\xba' + struct.pack('<H', 0x190) + bytes.fromhex('b109cde0b100b200cde0')
    image = bytes(0x100) + code.ljust(0x80, b'\0') + b'LOADED OK\r\n$'.ljust(16, b'\0') + b'DAMAGED\r\n$'
    image = image.ljust(at, b'\0') + pad
    return struct.pack('<BHHHH', 1, len(image) // 16, 0, len(image) // 16, 0xFFF).ljust(128, b'\0') + image

def test_pause(cons):
    """An AP that gets no CPU time for longer than STLTIM while its receive
    ring is full is stopped and started again. Nothing shorter, and no pause of
    the master or of the whole machine, may stop one. Never may an AP go on
    with a message missing. (Pauses above some seconds are left out: tdfsd
    drops a message then, and the AP waits for it for ever.)

    Without KVM, QEMU sometimes stops all CPUs until the one that is held goes
    on. Then it was a pause of the machine, which may stop no AP or only AP 2;
    the case is done again until the others kept running."""
    open(f'{RUN}/drives/A/PAUSE.DAT', 'wb').write(os.urandom(300 * 128))
    open(f'{RUN}/drives/A/SELFSUM.CMD', 'wb').write(selfsum())
    ram = mmap.mmap(os.open(f'{RUN}/ram', os.O_RDONLY), 0, prot=mmap.PROT_READ)
    word = lambda at: struct.unpack_from('<H', ram, at)[0]
    session = lambda k: word(0x7004C + k * 64)
    ticks = lambda k: word(0x7002C + k * 64)                    # 50 Hz
    full = lambda: (word(0x71400) - word(0x71402)) & 7 == 7     # receive ring of AP 2
    check(all(session(k) > 0 for k in APS), 'every AP has a session number', f'{[session(k) for k in APS]}')
    qmp = Qmp(); cpu = {c['cpu-index']: c['thread-id'] for c in qmp('query-cpus-fast')}
    master, ap2 = cpu[0], cpu[ram[0x70020 + 2 * 64]]            # the slot has the APIC ID
    ran = [0]
    def alone(seconds):
        def at_full():
            if full(): ran[0] = ticks(1); return True
        hold_threads([ap2], seconds, at_full); ran[0] = (ticks(1) - ran[0]) / 50
    def machine(seconds): qmp('stop'); time.sleep(seconds); qmp('cont')
    def case(name, pause, hung):
        """-> False if the others stood still too"""
        res, lines, over = {}, hung_lines(2), threading.Event()
        def work(con):
            try:
                # AP 2 loads a program until the pause is over: more messages
                # follow than the ring holds
                for _ in iter(over.is_set, True) if con.k == 2 else range(3):
                    o = con.cmd(f'{NET}:SELFSUM' if con.k == 2 else
                                f'{PROG}COPY {NET}:PAUSE.DAT {CPM}:P{con.k}.DAT ;N', 60)
                    if ('LOADED OK' if con.k == 2 else 'copied') not in o: res[con.k] = o[-200:]; return
                res[con.k] = 'ok'
            except Hang as e: res[con.k] = str(e)[-200:]
        ts = parallel([(cons[k], work) for k in APS[:3]])
        if pause != alone: hold_threads([ap2], 0, full)
        pause(5 if hung or pause != alone else 1); over.set(); join(ts)
        o = cons[0].cmd('PCSLIST'); up = [k for k in APS if re.search(rf'\n\s*{k}\s+UP', o)]
        bad = {k: v for k, v in res.items() if v != 'ok'}; info = f'{up} {bad}\n{o}'
        stopped = hung_lines(2) - lines
        if hung and ran[0] < 3 and not stopped:
            check(up == APS and not bad, f'{name}, the others ran for {ran[0]:.1f} s only: all go on', info)
            return False
        if hung:
            check(stopped == 1 and up == APS and list(bad) == [2],
                  f'{name}: only AP2 is stopped, with one line on the console of the master', info)
            old = session(2); reset(cons, 2)
            check(session(2) == old + 1, 'the reset AP has the next session number', f'{old} -> {session(2)}')
        else: check(up == APS and not bad and not stopped, f'{name}: all go on', info)
        return True
    for name, pause, hung in (('AP2 gets no CPU time for 1 s', alone, False),
                              ('AP2 gets no CPU time for 5 s', alone, True),
                              ('the master gets no CPU time for 5 s', lambda s: hold_threads([master], s), False),
                              ('no CPU gets time for 5 s', lambda s: hold_threads(list(cpu.values()), s), False),
                              ('the machine is paused for 5 s', machine, False)):
        good = tries = 0
        while good < 2 and tries < 12:
            tries += 1; say(f'--- {name}, {good + 1} of 2'); good += case(name, pause, hung)
        check(good == 2, f'{name}: 2 good rounds in {tries}')
    for k in (1, 3): cons[k].cmd(f'{PROG}DELETE {CPM}:P{k}.DAT ;N')

# ---- watch -------------------------------------------------------------------
def test_watch(cons):
    """The watchdog of CKTSMPM: a dead AP is started again, three times. A busy
    one, or one that has to wait, is left alone."""
    qmp = Qmp(); cpu = {c['cpu-index']: c['thread-id'] for c in qmp('query-cpus-fast')}
    ram = mmap.mmap(os.open(f'{RUN}/ram', os.O_RDONLY), 0, prot=mmap.PROT_READ)
    ap2 = cpu[ram[0x70020 + 2 * 64]]
    stops = lambda: len(re.findall(r'AP \d+ stopped: ', open(f'{RUN}/console-00.log', errors='replace').read()))
    was = stops()
    say('--- watchdog: programs that compute for 50 s without a system call')
    def spin(con):
        for prog in (f'{PROG}SPIN386', f'{PROG}SPIN86', f'{PROG}TPC3 {PROG}SPINDOS.COM')[con.k % 3:][:1 if con.k > 3 else 3]:
            o = con.cmd(prog, 300); check('SPIN DONE' in o, f'{con.name} {prog} runs to its end', o[-200:])
    join(parallel([(cons[k], spin) for k in APS]))
    con, other = cons[2], cons[1]
    def dead(mode, why, most, then='Starting it again'):
        lines = hung_lines(2, why, then); con.cmd('A:'); t0 = time.time()
        o = con.start(f'{PROG}DEADAP {mode}', 'HUNG')
        while hung_lines(2, why, then) == lines and time.time() < t0 + 60:
            t = time.time(); other.cmd(f'{PROG}DIR {NET}:NOSUCH.FIL', 20); slow.append(time.time() - t)
            cons[0].cmd('PCSLIST')              # reads the console of the master, so that the log is complete
        t = time.time() - t0; check(hung_lines(2, why, then) == lines + 1 and t < most, f'DEADAP {mode}: stopped after {t:.0f} s: {why}. {then}')
        # after a fatal error the AP can be back before start() returns
        if then == 'Starting it again' and not PROMPT.search(o): con.until(PROMPT.search, 60, 'prompt after the automatic restart')
    slow = []
    for mode, why, most in (('V', 'no sign of life', 25), ('H', 'no sign of life', 25), ('F', 'fatal error', 10)):
        say(f'--- watchdog: DEADAP {mode} on AP2'); slow = []
        dead(mode, why, most)
        check(max(slow) < 5, f'AP1 gets answers all the time, the slowest after {max(slow):.1f} s')
    say('--- watchdog: DEADAP C on AP2, the 4th time in a row')
    dead('C', 'no sign of life', 25, 'PCSRESET 2 starts it again'); time.sleep(20)
    o = cons[0].cmd('PCSLIST'); check(re.search(r'\n\s*2\s+HUNG', o), 'then AP2 stays stopped, and PCSLIST shows HUNG', o)
    reset(cons, 2)
    dead('C', 'no sign of life', 25)
    check(True, 'after PCSRESET the watchdog starts it again'); reset(cons, 2)
    o = cons[0].cmd('PCSLIST'); up = [k for k in APS if re.search(rf'\n\s*{k}\s+UP', o)]
    check(up == APS and stops() == was + 5, 'all APs are up, and no other was stopped', o)
    # Last, and without a command afterwards: after 8 s of silence tdfsd counts its
    # messages from 0 again in versions before PR 21, and the next answer can get lost.
    was = stops()
    for name, pause in (('AP2 gets no CPU time for 5 s', lambda: hold_threads([ap2], 5)),
                        ('the master gets no CPU time for 15 s', lambda: hold_threads([cpu[0]], 15)),
                        ('the machine is paused for 30 s', lambda: (qmp('stop'), time.sleep(30), qmp('cont')))):
        say(f'--- watchdog: {name}'); pause(); time.sleep(15); cons[0].flush()
        state = [ram[0x70340 + (k - 1) * 16] for k in APS]              # 1 = up
        check(state == [1] * len(APS) and stops() == was, f'no AP is stopped when {name}', f'{state} {stops() - was}')

# ---- load ----------------------------------------------------------------------
def new_slaves(master, data):
    """Replace OSSLAVES.SYS on A: of the master, or only delete it."""
    if not FAT:
        if data is None: os.unlink(f'{host("A")}/OSSLAVES.SYS')
        else: open(f'{RUN}/new', 'wb').write(data); os.replace(f'{RUN}/new', f'{host("A")}/OSSLAVES.SYS')
        return
    if master.listed('A', 'OSSLAVES.SYS'):
        bad = master.delete('A', 'OSSLAVES.SYS')
        if bad: raise Hang(bad)
    if data is not None:
        open(f'{host(SRC)}/OSSLAVES.SYS', 'wb').write(data)
        o = master.cmd(f'COPY {SRC}:OSSLAVES.SYS A:')
        if 'copied' not in o: raise Hang(f'COPY OSSLAVES.SYS: {o[-200:]!r}')

def test_load(cons):
    qmp = Qmp(); master = cons[0]
    ram = mmap.mmap(os.open(f'{RUN}/ram', os.O_RDWR), 0)
    word = lambda at: struct.unpack_from('<H', ram, at)[0]
    loading = lambda k: ram[0x70052 + k * 64]                   # LDST
    records = lambda k: word(0x1004E8 + k * 0x100000)           # VREC of DLCSMP
    log = lambda: open(f'{RUN}/console-00.log', errors='replace').read()
    stops = lambda: len(re.findall(r'AP \d+ stopped: ', log()))
    good = open(f'{A.build}/OSSLAVES.SYS', 'rb').read()
    sign = b'SMP/V86 slave, 958KB private RAM'
    check(good.count(sign) == 1, 'the sign-on is in OSSLAVES.SYS')
    was = stops()
    def put(data): new_slaves(master, data)
    def lines(ks, why, since):
        """Lines on the console of the master about the APs ks"""
        return len(re.findall(rf'AP {" ".join(map(str, ks))} cannot load OSSLAVES\.SYS: {re.escape(why)}[^\n]* Trying again\.', log()[since:]))
    def ask(k): ram[0x70048 + k * 64] = 1                       # as PCSRESET does
    def wait(what, seconds):
        end = time.time() + seconds
        while not what() and time.time() < end: master.read(0.2)
        return what()
    def back(ks, seconds, what, text=None):
        for k in ks:
            try: o = cons[k].until(lambda b: PROMPT.search(b), seconds, 'prompt'); ok = text is None or text in o
            except Hang as e: o, ok = str(e), False
            check(ok and not loading(k), f'AP{k}: {what}', o[-300:])
    def fails(ks, data, why, quiet=0):
        """APs ks can not load; the message comes, once, and nothing else happens"""
        put(data); since = len(log())
        for k in ks: cons[k].flush()
        o = master.cmd(f'PCSRESET {ks[0]}')
        for k in ks[1:]: ask(k)
        check('has not loaded OSSLAVES.SYS' in o, f'{why}: PCSRESET says that AP{ks[0]} has not loaded its system', o)
        check(wait(lambda: lines(ks, why, since), 40), f'{why}: the console of the master names the APs {ks}', log()[since:][-400:])
        o = master.cmd('PCSLIST'); check(all(re.search(rf'\n\s*{k}\s+LOAD', o) for k in ks), 'PCSLIST shows LOAD', o)
        others = [k for k in APS if k not in ks]
        end = time.time() + quiet
        while time.time() < end: master.read(1)
        n = len(re.findall('cannot load', log()[since:]))
        check(n <= (1 if len(ks) == 1 else 3) and stops() == was, f'{n} line(s) about it, and the watchdog leaves the waiting APs alone', log()[since:])
        for k in others: o = cons[k].cmd(f'DIR {NET}:NOSUCH.FIL', 60); check('NOSUCH' in o or 'FILE' in o, f'AP{k} goes on working', o)
        put(good)
        back(ks, 60, 'it starts when the right file is there')
        check(wait(lambda: re.search(rf'AP {" ".join(map(str, ks))} loaded OSSLAVES\.SYS\.', log()[since:]), 30), 'the master tells that too', log()[since:])

    say('--- load: a new OSSLAVES.SYS is used after PCSRESET')
    new = good.replace(sign, b'SMP/V86 slave, NEW VERSION OF IT')
    for data, text in ((new, 'NEW VERSION OF IT'), (good, '958KB private RAM')):
        put(data); cons[1].flush(); o = master.cmd('PCSRESET 1'); check('AP restarted' in o, 'PCSRESET 1', o)
        back([1], 30, f'its sign-on says {text!r}', text)
    say('--- load: no OSSLAVES.SYS'); fails([1], None, 'not found on A:', 40)
    say('--- load: no OSSLAVES.SYS, all APs'); fails(APS, None, 'not found on A:')
    say('--- load: a file of another version'); fails([1], good[:12] + b'\x63\0' + good[14:], 'the file is not for this version')
    say('--- load: a file without a header'); fails([1], good[:4] + bytes(8) + good[12:], 'the file is not for this version')
    for n in (1, 100, len(good) // 128 - 1):
        say(f'--- load: only {n} records'); fails([1], good[:n * 128], 'the length of the file is wrong')
    say('--- load: one record too many'); fails([1], good + bytes(128), 'the length of the file is wrong')

    def tdfsd_away(how, seconds, at):
        """tdfsd is away while AP 1 loads, from record at on"""
        since = len(log()); cons[1].flush()
        if at is None: away = True
        else:
            ask(1); away = wait_fast(lambda: loading(1) and records(1) >= at and records(1) < len(good) // 128 - 20)
        if how == 'stopped': procs[0].send_signal(signal.SIGSTOP)
        else: procs[0].kill(); procs[0].wait()
        if at is None: ask(1)
        end = time.time() + seconds
        while time.time() < end: master.read(1)
        got = records(1)
        if FAT: back([1], 60, f'tdfsd is {how}: it loads from the local disk')
        else:
            check(away and loading(1), f'tdfsd is {how} for {seconds} s: AP1 waits ({got} records)', log()[since:])
            if seconds > 20: check('AP 1 cannot load' in log()[since:], 'the console of the master tells it', log()[since:])
        if how == 'stopped': procs[0].send_signal(signal.SIGCONT)
        else: start_tdfsd()
        if not FAT: back([1], 120, f'tdfsd was {how} for {seconds} s: it starts when tdfsd is back')
        say('     ' + ' | '.join(l.strip() for l in log()[since:].split('\n') if l.strip()))
        check(stops() == was and len(re.findall('cannot load', log()[since:])) <= 3, 'few lines, and no AP was stopped by the watchdog', log()[since:])
        for c in cons:
            c.flush(); c.send('\r')
            try: c.until(PROMPT.search, 60, 'prompt'); o = c.cmd(f'DIR {NET}:PCSLIST.CMD', 120)
            except Hang as e: o = str(e)
            check('1 FILE' in o, f'{c.name} works with tdfsd again', o)
    def wait_fast(what):
        end = time.time() + 30
        while not what() and time.time() < end: time.sleep(0.0005)
        return what()
    for how in ('stopped', 'started again'):
        for seconds, at in ((30, None),) if FAT else ((5, 40), (30, 60), (30, None)):
            say(f'--- load: tdfsd is {how}, {seconds} s, from {"before the reset" if at is None else f"record {at}"} on')
            tdfsd_away(how, seconds, at)

    say('--- load: an answer of the master gets lost')
    def lose():
        for i in range(400):
            if i % 20 == 0 or not loading(1): ask(1); wait_fast(lambda: loading(1) and records(1) in range(1, 5))
            qmp('stop')
            for ring in (0x70400, 0x70C00):                     # the answer, or the request
                if loading(1) and word(ring) != word(ring + 2):
                    ram[ring + 2:ring + 4] = ram[ring:ring + 2]; n = records(1); qmp('cont'); end = time.time() + 30
                    while loading(1) and records(1) == n and time.time() < end:
                        if ram[0x70053 + 64] == 4: return True  # LDERR: no answer
                        time.sleep(0.1)
                    break                                       # its reader had it already: once more
            else: qmp('cont'); time.sleep(0.003)
    since = len(log()); check(lose(), 'one message of the download is taken away, and AP1 misses it')
    check(wait(lambda: lines([1], 'no answer from the file server', since), 30), 'the console of the master tells that AP1 gets no answer', log()[since:])
    time.sleep(20); check(loading(1) and stops() == was, 'AP1 waits, and the watchdog leaves it alone')
    cons[1].flush(); o = master.cmd('PCSRESET 1'); check('AP restarted' in o, 'PCSRESET 1 starts it again', o); back([1], 30, 'it is back')

    say('--- load: the machine boots without OSSLAVES.SYS')
    put(None); since = len(log()); qmp('system_reset')
    check(wait(lambda: lines(APS, 'not found on A:', since), 120), f'the console of the master names the APs {APS}', log()[since:])
    master.send('\r'); master.until(PROMPT.search, 60, 'prompt'); time.sleep(20)
    o = master.cmd('PCSLIST'); check(all(re.search(rf'\n\s*{k}\s+LOAD', o) for k in APS), 'PCSLIST shows LOAD', o)
    n = len(re.findall('cannot load', log()[since:])); check(n <= 3, f'{n} line(s) about it')
    for c in cons[1:]: c.flush()
    t = time.time(); put(good); back(APS, 120, 'it starts when the file is there')
    say(f'     all APs were up after {time.time() - t:.0f} s')
    for c in cons[1:]: c.send('\r'); c.until(PROMPT.search, 60, 'prompt'); check(copies(c, 'LD', (1, 65536)), f'{c.name} works')

# ---- frames ------------------------------------------------------------------
FSIZES = (60, 212, 213, 1000, 1514)

def netecho(con, arg=''):
    return re.search(r'(NET owner=(\d+) mac=(\w+) received=(\d+) dropped=(\d+) sent=(\d+)|IN USE BY \d+|NO INTERFACE|ARGS bad=\d+)',
                     con.cmd(f'{PROG}NETECHO {arg}'))

def is_free(con, what):
    m = netecho(con, 'S')
    check(m and m[2] == '0', f'the interface is free: {what}', m[0] if m else 'no status')

def round_trips(card, sizes, count, what, kinds=(IPV4, ARP)):
    """Send frames one at a time; each must come back unchanged."""
    peer.drain()
    bad, times = [], []
    for n in range(count):
        for size in sizes:
            data, kind = os.urandom(size - 14), kinds[n % len(kinds)]
            t = time.time(); peer.send(card if n % 4 else BCAST, kind, data)
            want = peer.mac + card + kind.to_bytes(2, 'big') + data
            got = next(peer.frames(2), None)
            if got == want: times.append((time.time() - t) * 1000)
            else: bad.append(f'{size} bytes: ' + ('nothing came back' if got is None else f'got {len(got)} bytes, {got[:20].hex()}'))
    times.sort()
    say(f'     {len(times)} of {count * len(sizes)} came back' + (f', ms: median {times[len(times)//2]:.1f}, longest {times[-1]:.1f}' if times else ''))
    return check(not bad, f'{what}: {count} round trips each of {", ".join(map(str, sizes))} bytes', f'{len(bad)} bad: ' + '; '.join(bad[:5]))

def burst(card, count, size):
    """Frames sent back to back: all come back, whole, in order and once."""
    peer.drain()
    sent = [i.to_bytes(4, 'big') + os.urandom(size - 18) for i in range(count)]
    for d in sent: peer.send(card, IPV4, d)
    got = [f[14:] for f in peer.frames(3)]
    order = [int.from_bytes(g[:4], 'big') for g in got]
    say(f'     {len(got)} of {count} came back')
    return check(got == sent, f'burst of {count} frames of {size} bytes: all came back whole and in order', str(order))

def slow_reader(a, b, others, card):
    """A program that has the interface and never reads: its frames are lost
    once every buffer is full, and the traffic with tdfsd goes on."""
    say(f'--- frames: NETECHO on AP1 reads nothing; copies on {len(others)} other APs')
    def timed(tag):
        t = time.time(); join(parallel([(c, lambda con: copies(con, tag)) for c in others])); return time.time() - t
    quiet = timed('SQ')
    first = re.search(r'received=(\d+) dropped=(\d+)', a.start(f'{PROG}NETECHO K', 'WAITING'))
    done, sent = threading.Event(), [0]
    def flood():
        while not done.wait(0.05):
            for i in range(64): peer.send(card, IPV4, bytes(1500))
            sent[0] += 64
    t = threading.Thread(target=flood); t.start()
    try: busy = timed('SF')
    finally: done.set(); t.join()
    say(f'     the copies took {quiet:.1f} s, and {busy:.1f} s with {sent[0] / busy:.0f} frames of 1514 bytes a second')
    check(busy < 3 * quiet + 5, 'the copies are not held up', f'{quiet:.1f} s without and {busy:.1f} s with the frames')
    last = netecho(b, 'S')
    if check(last and first, 'the counts', f'{first} {last}'):
        got = [(int(last[i + 3]) - int(first[i])) & 0xFFFF for i in (1, 2)]
        check(got[0] == 128 and got[1] > 0, 'the 128 buffers are full and the rest is dropped', f'received {got[0]}, dropped {got[1]}')
    a.send('\x13\x03'); a.until(PROMPT.search, 60, 'prompt after ^S ^C'); is_free(b, 'the slow program was aborted')
    b.start(f'{PROG}NETECHO', 'ECHO READY')
    peer.drain(); round_trips(card, FSIZES, 10, 'AP2 after the slow program gets only new frames')
    b.send(' '); b.until(PROMPT.search, 60, 'end of NETECHO')

def test_frames(cons):
    a, b = cons[1], cons[2]
    say('--- frames: no program uses the interface')
    m = netecho(a, 'S')
    if not check(m and m[2] == '0', 'NETECHO S shows a free interface', a.name): return
    card = bytes.fromhex(m[3])
    for i in range(50): peer.send(card if i % 2 else BCAST, IPV4 if i % 3 else ARP, bytes(46))
    got = list(peer.frames(2))
    check(not got, 'nothing answers 50 frames', f'{len(got)}: ' + ' '.join(g[:30].hex() for g in got[:4]))
    n = netecho(a, 'S')
    check(n and n[0] == m[0], 'none of them was counted', f'{m[0]} / {n and n[0]}')
    n = netecho(a, 'B')
    check(n and n[0] == 'ARGS bad=0', 'bad pointers, lengths and types are refused', n[0] if n else '')
    is_free(b, 'after NETECHO B')

    say('--- frames: NETECHO on AP1')
    o = a.start(f'{PROG}NETECHO', 'ECHO READY')
    first = re.search(r'received=(\d+) dropped=(\d+) sent=(\d+)', o)
    n = netecho(b)
    check(n and n[0] == 'IN USE BY 1', 'another AP cannot claim it', n[0] if n else '')
    round_trips(card, FSIZES, 40, 'AP1 alone')
    for size in (60, 1514):
        for n in range(3): burst(card, 64, size)
    peer.send(bytes.fromhex('525400FFFF01'), IPV4, bytes(46)); peer.send(card, 0x88B6, bytes(46))
    peer.send(bytes.fromhex('01005E000001'), IPV4, bytes(46))
    check(not list(peer.frames(1)), 'frames to another address, to a multicast address or of another type do not come back')
    round_trips(card, FSIZES, 10, 'after the bursts')

    say(f'--- frames: STRES386 and copies on {len(APS) - 1} other APs meanwhile')
    def load(con):
        for drive in (LOCAL, NET): stres(con, drive)
        copies(con, 'FR')
    ts, n = parallel([(c, load) for c in cons[2:]]), 0
    while any(t.is_alive() for t in ts):
        n += 1; round_trips(card, FSIZES, 20, f'under load {n}')
    join(ts)
    a.send(' '); o = a.until(PROMPT.search, 60, 'end of NETECHO')
    last = re.search(r'ECHOED (\d+)\s+NET owner=0 mac=\w+ received=(\d+) dropped=(\d+) sent=(\d+)', o)
    if check(last, 'NETECHO ends at a key and has released the interface', o[-300:]):
        diff = [(int(last[i + 1]) - int(first[i])) & 0xFFFF for i in (1, 2, 3)]
        say(f'     received {diff[0]}, dropped {diff[1]}, sent {diff[2]}')
        # the counts are 16 bits wide; 12 CPUs take long enough to pass 65536 frames
        check(diff[0] == diff[2] == int(last[1]) & 0xFFFF, 'every frame taken in was sent back', f'{diff}, echoed {last[1]}')

    slow_reader(a, b, cons[2:], card)

    say('--- frames: ways to end')
    a.cmd(f'{PROG}NETECHO X'); is_free(b, 'the program ended without a release')
    o = a.cmd(f'{PROG}NETECHO F')
    check(re.search('fault|exception', o, re.I), 'NETECHO F ends in a fault', o[-200:]); is_free(b, 'the program faulted')
    a.start(f'{PROG}NETECHO K', 'WAITING'); a.send('\x13\x03')      # attention, abort
    a.until(PROMPT.search, 60, 'prompt after ^S ^C'); is_free(b, 'the program was aborted with ^S ^C')
    for n in range(3):
        a.start(f'{PROG}NETECHO', 'ECHO READY')
        for i in range(8): peer.send(card, IPV4, bytes(1000))
        o = cons[0].cmd('PCSRESET 1', 120)
        check('reset sent' in o, 'PCSRESET 1 while NETECHO runs', o[-200:])
        a.until(PROMPT.search, 120, 'prompt after the reset'); is_free(b, 'its AP was reset')
    b.start(f'{PROG}NETECHO', 'ECHO READY')
    round_trips(card, FSIZES, 10, 'AP2 after all that')
    b.send(' '); b.until(PROMPT.search, 60, 'end of NETECHO'); is_free(a, 'AP2 has ended it')

# ---- share: the console of one AP used by a program on another -----------------
INUSE, FREED = '[This console is in use by Telnet]', '[Telnet has released this console]'

def con_status(con, k):
    m = re.search(r'CON ap=(\d+) result=(-?\d+) owner=(\d+) ready=(\d+) up=(\d+) self=(\d+)', con.cmd(f'{PROG}CONTAKE S {k}'))
    return m and tuple(int(m[i]) for i in range(2, 7))

def gets_back(con, what):
    """After a release the console must say so and be its own again."""
    try:
        con.until(lambda s: FREED in s, 30, 'the line after a release')
        con.send('\r'); con.until(PROMPT.search, 30, 'prompt after a release')
        o = con.cmd(f'DIR {PROG}CONTAKE.386')
    except Hang as e: return check(False, f'{con.name} has its console back: {what}', str(e))
    return check('1 FILE' in o, f'{con.name} has its console back: {what}', o[-200:])

def is_taken(con): return con.until(lambda s: INUSE in s, 30, 'the line that Telnet has the console')

def test_share(cons):
    a, b, c = cons[1], cons[2], cons[-1]
    say('--- share: a program on AP1 uses the console of AP2')
    s = con_status(a, 2); check(s == (0, 0, 0, 1, 1), 'the status of AP2: running, not claimed', str(s))
    s = con_status(a, 12); check(s and s[0] == -4, 'there is no AP 12', str(s))
    if A.cpus < 12:
        s = con_status(a, 11); check(s == (0, 0, 0, 0, 1), 'AP 11 is not running', str(s))
        o = a.cmd(f'{PROG}CONTAKE 11'); check('NO CONSOLE -6' in o, 'its console is refused', o[-100:])
    o = a.cmd(f'{PROG}CONTAKE 1'); check('NO CONSOLE -4' in o, "the program's own console is refused", o[-100:])
    b.flush(); o = a.cmd(f'{PROG}CONTAKE B 2')
    check('ARGS bad=0' in o, 'bad pointers, lengths and AP numbers are refused', o[-300:]); gets_back(b, 'CONTAKE B has ended')

    b.flush(); a.start(f'{PROG}CONTAKE 2', 'TAKEN 2'); is_taken(b)
    s = con_status(c, 2) if c is not b else (0, 1, 0, 1, c.k)
    check(s == (0, 1, 0, 1, c.k), 'another AP sees who has it', str(s))
    if c is not b:
        o = c.cmd(f'{PROG}CONTAKE 2'); check('NO INTERFACE -2' in o, 'and cannot have it', o[-100:])
    b.send('NOTHERE\r')
    a.send('\r'); a.until(PROMPT.search, 30, "AP2's prompt on AP1")
    o = a.cmd(f'DIR {PROG}CONTAKE.386'); check('1 FILE' in o and 'NOTHERE' not in o, "AP1 types a command to AP2 and gets the answer", o[-200:])
    m = re.search(r'RESULT id=\w PASS=(\d+) FAIL=(\d+)', a.cmd(f'{PROG}STRES386 2 FAT', 900))
    check(m and m[2] == '0', 'STRES386 on AP2, shown on AP1', m[0] if m else 'no result')
    text = ''.join(f'{i:06d} {"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnop"[i % 30:]}\r\n' for i in range(3000))
    open(f'{host(SRC)}/LINES.TXT', 'w', newline='').write(text)
    want = text.replace('\r', '')
    t = time.time(); o = a.cmd(f'TYPE {SRC}:LINES.TXT'); t = time.time() - t
    check(want in o, f'TYPE of {len(text)} bytes on AP2 comes complete to AP1', f'{len(o)} bytes'); say(f'     {len(text) / t:.0f} bytes a second')
    check(not b.read(1), 'nothing of that is shown on the console of AP2')
    a.send('\x1d'); a.until(PROMPT.search, 30, "AP1's own prompt"); gets_back(b, 'AP1 released it')

    say('--- share: AP2 prints 3000 lines; AP1 takes its console and gives it back all the time')
    b.flush(); a.flush(); b.send(f'TYPE {SRC}:LINES.TXT\r')
    parts, own, end = [], '', time.time() + 300
    while time.time() < end and not any(re.search(r'\n\d?[A-P]}', x) for x in [own] + parts):      # the prompt after TYPE
        a.send(f'{PROG}CONTAKE 2\r'); time.sleep(0.4 + os.urandom(1)[0] / 500); a.send('\x1d')
        o = a.until(PROMPT.search, 60, 'CONTAKE 2'); m = re.search(r'TAKEN 2\n(.*)\nRELEASED\n', o, re.S)
        if not m: check(False, 'CONTAKE 2 takes the console and gives it back', o[-300:]); break
        parts.append(m[1])
        while True:
            x = b.read(0.3 + os.urandom(1)[0] / 500); own += x
            if not x or len(parts) * (len(INUSE) + 2) > 0 and own.count(FREED) >= len(parts): break
    own += b.until(lambda s: True, 5, 'rest')
    # the pieces in the order they were printed: AP2's console, AP1's, AP2's ...
    pieces, whole = re.split('\n' + re.escape(INUSE) + '\n|\n' + re.escape(FREED) + '\n', own), ''
    seen = re.findall(re.escape(INUSE) + '|' + re.escape(FREED), own)
    good = seen == [INUSE, FREED] * len(parts)
    if check(good, f'both lines each time, {len(parts)} times', f'{len(seen)} lines'):
        for n, p in enumerate(parts): whole += pieces[2 * n] + p
        whole += pieces[-1]
        n = next((i for i, (x, y) in enumerate(zip(whole[whole.find("000000 A"):], want)) if x != y), None)
        check(want in whole and not any(pieces[1::2]), 'the pieces from both consoles are the whole file, nothing lost, twice or out of order',
              f'first difference at {n}: {whole[whole.find("000000 A"):][(n or 0) - 60:(n or 0) + 60]!r}')

    say('--- share: ways to end')
    for how, text in (('X', 'the program ended without a release'), ('F', 'the program faulted')):
        b.flush(); a.cmd(f'{PROG}CONTAKE {how} 2'); gets_back(b, text)
    b.flush(); a.start(f'{PROG}CONTAKE H 2', 'WAITING'); is_taken(b)
    a.send('\x13\x03'); a.until(PROMPT.search, 60, 'prompt after ^S ^C'); gets_back(b, 'the program was aborted with ^S ^C')
    for n in range(3):
        b.flush(); a.start(f'{PROG}CONTAKE 2', 'TAKEN 2'); is_taken(b)
        cons[0].cmd('PCSRESET 1', 120); a.until(PROMPT.search, 120, 'prompt after the reset'); gets_back(b, "the program's AP was reset")
    a.start(f'{PROG}CONTAKE 2', 'TAKEN 2'); a.flush()
    cons[0].cmd('PCSRESET 2', 120)
    o = a.until(PROMPT.search, 120, "AP2's prompt on AP1"); check('TurboDOS' in o, 'AP2 is reset meanwhile: its sign-on comes to AP1', o[-300:])
    o = a.cmd(f'DIR {PROG}CONTAKE.386'); check('1 FILE' in o, 'and it can still be used', o[-200:])
    b.flush(); a.send('\x1d'); a.until(PROMPT.search, 30, "AP1's own prompt"); gets_back(b, 'after its reset')

# ---- ping --------------------------------------------------------------------
def pings(mac, ip, count, size, what, gap=0):
    times, bad = peer.ping(mac, ip, count, size, os.urandom, gap=gap)
    n = len(times)
    say(f'     {what}, {size} bytes: {count} sent, {n} answered, {100 * (count - n) / count:.1f} % lost' +
        (f', ms: min {times[0]:.2f} median {times[n // 2]:.2f} 99 % {times[n * 99 // 100]:.2f} max {times[-1]:.2f}' if n else ''))
    return check(not bad, f'{what}: {count} pings of {size} bytes, all answered', f'{len(bad)} bad: ' + '; '.join(bad[:5]))

def test_ping(cons):
    a, b, ip = cons[1], cons[2], '192.168.0.36'          # tools/tcpip386/TCPIP.CFG
    say('--- ping: TCPIP.386 on AP1')
    for n, (text, why) in enumerate((('ADDRESS 192.168.0.300\r\nMASK 255.255.255.0\r\n', 'line 1'),
                                     ('ADDRESS 192.168.0.36\r\n', 'needed'), ('ADDRESS 192.168.0.255\r\nMASK 255.255.255.0\r\n', 'cannot be used'),
                                     ('ADDRESS 10.0.0.1\r\nMASK 255.0.255.0\r\n', 'not a network mask'),
                                     ('ADDRESS 10.0.0.1\r\nMASK 255.0.0.0\r\nGATEWAY 11.0.0.1\r\n', 'not in the network'))):
        open(f'{RUN}/drives/A/BAD{n}.CFG', 'w', newline='').write(text)
        o = a.cmd(f'{PROG}TCPIP {NET}:BAD{n}.CFG')
        check(why in o, f'a bad TCPIP.CFG is refused ({why})', o[-200:])
    is_free(b, 'after the bad files')
    peer.drain()
    o = a.start(f'{PROG}TCPIP', 'ready')
    check(f'address {ip} mask 255.255.255.0 gateway none' in o, 'TCPIP.386 starts with the address in TCPIP.CFG', o[-300:])
    said = [f for f in peer.packets(1) if f[12:14] == b'\x08\x06' and f[28:32] == netpeer.quad(ip)]
    check(said, 'it announces its address (ARP)')
    m = re.search(r'IN USE BY 1', b.cmd(f'{PROG}NETECHO')); check(m, 'another AP cannot claim the card')
    o = b.cmd(f'{PROG}TCPIP'); check('AP 1 already uses the card' in o, 'a second TCPIP.386 is refused', o[-200:])
    macs = peer.who_has(ip)
    if not check(len(macs) == 1, f'ARP: one answer for {ip}', str([x.hex() for x in macs])): return
    mac = macs[0]
    check(said and mac == said[0][6:12] == bytes.fromhex(f'525400{A.ether:04x}5a'), 'it is the address of the card', mac.hex())
    check(not peer.who_has('192.168.0.37'), 'ARP: no answer for 192.168.0.37')
    pings(mac, ip, 1000, 56, 'idle machine'); pings(mac, ip, 100, 1400, 'idle machine')
    pings(mac, ip, 20, 4000, 'idle machine, 3 fragments 5 ms apart', gap=0.005)
    pings(mac, ip, 100, 4000, 'idle machine, 3 fragments at once')
    pings(mac, ip, 100, 8000, 'idle machine, 6 fragments at once')
    for what, kw in (('to another IP address', {'ip': '192.168.0.37'}), ('to the broadcast address', {'ip': '192.168.0.255'}),
                     ('with a bad ICMP checksum', {'bad': 'icmp'}), ('with a bad IP header checksum', {'bad': 'ip'}),
                     ('with a length beyond the frame', {'bad': 'length'})):
        peer.drain()
        for seq in range(20): peer.echo_request(mac, kw.get('ip', ip), seq, os.urandom(56), kw.get('bad')); time.sleep(0.01)
        got = [f for f in peer.packets(1) if f[12:14] == b'\x08\0']
        check(not got, f'no answer to 20 pings {what}', f'{len(got)}: {got[0][:50].hex() if got else ""}')
    pings(mac, ip, 20, 56, 'after the wrong ones')

    say(f'--- ping: STRES386 and copies on {NET}: on {len(APS) - 1} other APs meanwhile')
    def load(con): stres(con, NET); copies(con, 'PI')
    ts, times, sent, bad = parallel([(c, load) for c in cons[2:]]), {56: [], 1400: []}, 0, []
    while any(t.is_alive() for t in ts):
        for size, count in ((56, 100), (1400, 10)):
            t, x = peer.ping(mac, ip, count, size, os.urandom)
            times[size] += t; bad += x; sent += count
        time.sleep(0.2)
    join(ts)
    for size, t in times.items():
        t.sort(); n = len(t)
        if n: say(f'     {size} bytes: {n} answered, ms: min {t[0]:.2f} median {t[n // 2]:.2f} 99 % {t[n * 99 // 100]:.2f} max {t[-1]:.2f}')
    check(sent and not bad, f'under load: {sent} pings, all answered', f'{len(bad)} bad: ' + '; '.join(bad[:5]))

    say(f'--- ping: the load on {len(APS) - 1} other APs with TCPIP.386 idle')
    def full(con):
        for drive in (LOCAL, NET): stres(con, drive)
        copies(con, 'PJ')
    join(parallel([(c, full) for c in cons[2:]]))
    pings(mac, ip, 100, 56, 'after the load')
    a.send('S'); o = a.until(lambda b: 'no buffer' in b, 30, 'counts'); say('     ' + ' / '.join(l[7:] for l in o.split('\n') if l.startswith('TCPIP:')))
    a.send('Q'); a.until(PROMPT.search, 60, 'end of TCPIP.386')
    is_free(b, 'TCPIP.386 has ended')
    times, bad = peer.ping(mac, ip, 3, 56, os.urandom, timeout=0.5)
    check(len(bad) == 3, 'no answers any more')

# ---- telnet ------------------------------------------------------------------
TELNET_IP = '192.168.0.36'

class Telnet(Console):
    """A Telnet client. how: None = a normal one through QEMU's user network,
    or a netpeer.TCP. raw: all bytes from the server without Telnet commands."""
    def __init__(self, name, how=None):
        self.name, self.k, self.how = name, name, how
        self.log = open(f'{RUN}/telnet-{name}.log', 'a')
        self.left, self.raw, self.heard = b'', b'', b''        # heard: the server's commands
        if how:
            e = how.connect()
            if e: raise Hang(f'{name}: {e}')
        else: self.sock = socket.create_connection(('127.0.0.1', A.ether + 5), timeout=30)

    def recv(self, wait):
        """b'' = nothing yet, None = closed"""
        if self.how:
            d = self.how.recv(wait)
            return d if d or not self.how.closed else None
        if not select.select([self.sock], [], [], wait)[0]: return b''
        try: return self.sock.recv(65536) or None
        except ConnectionResetError: return None

    def write(self, data):
        if self.how: self.how.send(data)
        else: self.sock.sendall(data)

    def send(self, text): self.write(text.encode('latin1').replace(b'\xff', b'\xff\xff'))

    def read(self, wait):
        d = self.recv(wait)
        if d is None: raise Hang(f'{self.name}: connection closed')
        d, self.left, out, i = self.left + d, b'', b'', 0
        while i < len(d):
            n = d.find(b'\xff', i)
            if n != i: n = len(d) if n < 0 else n; out += d[i:n]; i = n; continue
            size = 3 if i + 1 < len(d) and 251 <= d[i + 1] <= 254 else 2
            if i + size > len(d): self.left = d[i:]; break
            if d[i + 1] == 255: out += b'\xff'
            else: self.heard += d[i:i + size]
            i += size
        self.raw += out
        text = out.decode('latin1').replace('\r', '').replace('\0', '')
        self.log.write(text); self.log.flush()
        return text

    def ends(self, seconds):
        """The text until the server closes, or None if it does not"""
        end, text = time.time() + seconds, ''
        while time.time() < end:
            try: text += self.read(0.5)
            except Hang: return text
        return None

    def menu(self): return self.until(lambda b: b.endswith('Q = quit: '), 30, 'the menu')

    def answer(self, seconds=15):
        """After a user id or a password: what it says, with the next question"""
        return self.until(lambda b: b.endswith(('Enter user id: ', 'Enter password: ', 'Q = quit: ')), seconds, 'an answer')

    def login(self, user='TEST', password='Secret1'):
        self.answer(); self.send(user + '\r')
        o = self.answer()
        if o.endswith('Enter password: '): self.send(password + '\r'); o = self.answer()
        if not o.endswith('Q = quit: '): raise Hang(f'{self.name}: no login: {o[-200:]!r}')
        return o

    def join(self, k):
        """Choose AP k; '' or the refusal"""
        self.send(f'{k}\r')
        o = self.until(lambda b: f'Connected to AP {k}.' in b or b.endswith('Q = quit: '), 30, f'AP {k}')
        return '' if 'Connected' in o else o

    def close(self):
        if self.how: self.how.reset()
        else: self.sock.close()

def ap_state(menu, k, who=False):
    """who: with the user of the session"""
    m = re.search(rf'AP {k} +(\S.*)', menu)
    return m and (m[1].strip() if who else re.sub(r'( by|,) [A-Z0-9]+$', '', m[1].strip()))

def telnet(name, k=None, how=None, user='TEST', password='Secret1'):
    t = Telnet(name, how); m = t.login(user, password)
    if k:
        e = t.join(k)
        if e: raise Hang(f'{name}: AP {k}: {e!r}')
        t.send('\r'); t.until(PROMPT.search, 30, f'the prompt of AP {k}')
    return t if k else (t, m)

def state(k):
    t, m = telnet('state'); t.close()
    return ap_state(m, k)

def wait_state(k, want, seconds):
    end = time.time() + seconds
    while state(k) != want:
        if time.time() > end: return False
        time.sleep(1)
    return True

def telnet_options():
    """The negotiation, byte for byte"""
    s = socket.create_connection(('127.0.0.1', A.ether + 5), timeout=10)
    def get(wait=0.4):
        d = b''
        while select.select([s], [], [], wait)[0]:
            x = s.recv(4096)
            if not x: return d + b'<closed>'
            d += x
        return d
    d = get(1); check(d.startswith(bytes.fromhex('fffb01fffb03')), 'first it says WILL ECHO, WILL SUPPRESS-GO-AHEAD', d[:40].hex())
    for what, sent, want in (('DO ECHO and DO SGA after that: no answer', 'fffd01fffd03', ''), ('DO TERMINAL-TYPE: WONT', 'fffd18', 'fffc18'),
                             ('DO BINARY: WONT', 'fffd00', 'fffc00'), ('WILL NAWS: DONT', 'fffb1f', 'fffe1f'), ('WILL ECHO: DONT', 'fffb01', 'fffe01'),
                             ('WILL SGA: DO', 'fffb03', 'fffd03'), ('WILL SGA again: no answer', 'fffb03', ''),
                             ('WONT and DONT for what is off: no answer', 'fffc1ffffe18', ''), ('DONT ECHO: WONT', 'fffe01', 'fffc01'),
                             ('and again: no answer', 'fffe01', ''), ('no echo now', '39', ''), ('DO ECHO: WILL', 'fffd01', 'fffb01'),
                             ('echo again', '39', '39'), ('subnegotiation, also with IAC IAC in it: skipped', 'fffa1f00ffff1801fff0' + 'fffa18fffffff0', ''),
                             ('NOP, DM, BRK, IP, AO, EC, EL, GA: nothing', 'fff1fff2fff3fff4fff5fff7fff8fff9', ''),
                             ('ARE YOU THERE', 'fff6', b'\r\n[Yes]\r\n'.hex())):
        s.sendall(bytes.fromhex(sent)); d = get()
        check(d.hex() == want, f'options: {what}', d.hex())
    for b in bytes.fromhex('fffd27fffa27ff'): s.sendall(bytes([b])); time.sleep(0.05)
    s.sendall(bytes.fromhex('fffffd05')); d = get(); check(d.hex() == 'fffc27fffc05', 'options: one byte at a time; a subnegotiation without its end stops at the next command', d.hex())
    s.sendall(bytes.fromhex('fff0')); s.sendall(b'\x08\x08\x7ftest\rsecret1\rq\r'); d = get(3); check(d.endswith(b'Bye\r\n<closed>'), 'Q ends the connection', str(d))
    s.close()

def users(lines, file='USERS.TXT', end='\r\n'):
    """A file of users on the tdfsd drive A"""
    p = f'{host(NET)}/{file}'
    open(p + '.new', 'wb').write('\r\n'.join(lines).encode('latin1') + end.encode('latin1')); os.rename(p + '.new', p)

def telnet_login(cons, mac, tcp):
    """Who gets in. The file of users is on the tdfsd drive, so that this script can change it."""
    a, b, c = cons[1], cons[2], cons[3]
    head = f'ADDRESS {TELNET_IP}\r\nMASK 255.255.255.0\r\nTELNET 2 3\r\n'
    def cfg(name, more): open(f'{host(NET)}/{name}', 'w', newline='').write(head + more)
    say('--- telnet: the file of users')
    for n, bad in enumerate(('USERS', 'USERS USERID.SYS', 'USERS A:', 'USERS A:X*.SYS', 'USERS Q:X.SYS', 'USERS A:NINECHARS.SYS', 'USERS A:X.SYS B:Y.SYS')):
        cfg(f'TELU{n}.CFG', bad + '\r\n'); o = a.cmd(f'{PROG}TCPIP {NET}:TELU{n}.CFG')
        check('line 4: expected one file' in o, f'"{bad}" is refused', o[-200:])
    cfg('TELD.CFG', ''); cfg('TELU.CFG', f'USERS {NET}:USERS.TXT\r\n')
    junk = ['no commas', 'NOUU,PW', 'EMPTYUU,PW,', 'BIGUU,PW,32', 'BADP,PW,0X', 'NINECHARS,PW,0', 'LONGPW,123456789,0', 'BADDRV,PW,0,Q', 'BADDRV2,PW,0,AB:',
            ',PW,0', ';NOTE,PW,0', 'CON\x07TROL,PW,0', 'N\0UL,PW,0', 'LONG,PW,0,A,' + 'x' * 200]
    for what, file, lines in (('no file', 'TELD', None), ('no file on a tdfsd drive', 'TELU', None), ('an empty file', 'TELU', []), ('only wrong lines', 'TELU', junk),
                              ('a file of 20 KB', 'TELU', ['TEST,PW,0'] + ['; ' + 'x' * 60] * 330)):
        if lines is not None: users(lines, end='\r\n' if lines else '')
        o = a.start(f'{PROG}TCPIP {NET}:{file}.CFG', 'ready'); e = tcp().connect(); t, x = peer.ping(mac, TELNET_IP, 3, 56, os.urandom)
        check('Telnet is OFF' in o and e == 'refused' and not x, f'{what}: Telnet is off, port 23 closed, ping goes on', f'{o[-300:]} {e} {x}')
        say('     ' + next((l for l in o.split('\n') if 'OFF' in l), '')); a.send('Q'); a.until(PROMPT.search, 60, 'end of TCPIP.386')

    good = junk + ['Test, Secret1 ,0P,A:,DIR', 'jo,pw,5,b', 'JO,OTHER,0P', 'OPEN,,0', 'UU31,PW,31', 'LASTONE,abcdefgh,7,C:,\x1aAFTER,PW,0']
    users(good, end='')
    o = a.start(f'{PROG}TCPIP {NET}:TELU.CFG', 'ready'); check(f'users in {NET}:USERS.TXT, AP 2 3\n' in o, 'the file has users: Telnet is on', o[-300:])
    def attempts(what, rows):
        """All at once: (user id, password, the answer that is wanted)"""
        ts = [Telnet(f'login{i}') for i in range(len(rows))]
        for t, (user, pw, want) in zip(ts, rows):
            try:
                t.answer(); t.raw = b''; t.send(user + '\r'); o = t.answer()
                if pw is not None and o.endswith('password: '): t.send(pw + '\r'); o = t.answer()
            except Hang as e: o = str(e)
            check(want in o, f'{what}: {user!r}, {pw!r}: {want}', repr(o))
            if pw and len(pw) > 2 and b'password: ' in t.raw: check(pw.encode() not in t.raw and re.search(rb'password: \r\n', t.raw), 'and the password is not echoed', str(t.raw))
        for t in ts: t.close()
        time.sleep(1)
    MENU, NO_ID, NO_PW = 'Q = quit', 'Invalid user id', 'Incorrect password'
    say('--- telnet: right and wrong')
    attempts('right', [('TEST', 'SECRET1', MENU), ('test', 'secret1', MENU), ('lastone', 'ABCDEFGH', MENU), ('Jo', 'pw', MENU), ('OPEN', None, MENU),
                       ('UU31', 'PW', MENU), ('TESX\bT', 'secrex\x7ft1', MENU), ('\b\bTEST', '\bSECRET1', MENU)])
    attempts('wrong', [('NOBODY', None, NO_ID), ('TES', None, NO_ID), ('TESTTESTT', None, NO_ID), ('AFTER', None, NO_ID), ('TEST', '', NO_PW), ('TEST', 'SECRET', NO_PW),
                       ('TEST', 'SECRET12', NO_PW), ('LASTONE', 'ABCDEFGHI', NO_PW), ('JO', 'OTHER', NO_PW), ('TEST', 'SECRET1\x01', NO_PW)])
    names = [x.split(',')[0] for x in junk]
    for i in range(0, len(names), 7): attempts('a wrong line', [(x, None, NO_ID) for x in names[i:i + 7] if x])
    for end, what in (('\r\n', 'CR LF'), ('\r\0', 'CR NUL'), ('\n', 'LF')):
        t = Telnet('ends'); t.answer(); t.write(b'TEST' + end.encode()); t.answer(); t.write(b'SECRET1' + end.encode()); o = t.answer()
        check(MENU in o and o.count('AP 2') == 1, f'{what} ends a line, once', repr(o)); t.close()
    x = tcp(); t = Telnet('early', x); x.send(b'TEST\r\nSECRET1\r\n3\r\n'); o = t.until(lambda o: 'Connected to AP 3.' in o, 20, 'AP 3')
    check(True, 'input that comes before the questions works'); t.send('\r'); t.until(PROMPT.search, 30, 'the prompt of AP 3')
    x = Telnet('empty'); x.answer(); x.send('\r'); o = x.answer(); check(o.endswith('Enter user id: ') and 'Invalid' not in o, 'an empty user id: it asks again', repr(o)); x.close()

    say('--- telnet: the limits')
    x = Telnet('three'); x.answer(); t0 = time.time(); x.send('NOBODY\r'); x.until(lambda o: NO_ID in o, 10, NO_ID); t1 = time.time() - t0
    check(1.5 < t1 < 4, f'the answer to a wrong user id comes after about 2 s ({t1:.1f})')
    x.send('TEST\rWRONG\rWRONG\rSECRET1\r'); o = x.ends(20); check(o is not None and o.count(NO_PW) == 2 and MENU not in o, 'three wrong tries in all: closed', repr(o))
    idle, busy, junky, begin = Telnet('idle1'), Telnet('idle2'), tcp(), time.time(); junky.connect()
    worst, over = 0, {}
    while time.time() < begin + 75 and len(over) < 2:
        for x in (idle, busy):
            if x.name in over: continue
            try:
                x.read(0.1)
                if x is busy: x.send('A')
            except (Hang, OSError): over[x.name] = time.time() - begin
        if not junky.closed and time.time() < begin + 20: junky.send(os.urandom(300)); junky.recv(0.05)
        t0 = time.time(); o = t.cmd(f'DIR {PROG}CONTAKE.386', 30); worst = max(worst, time.time() - t0)
        if '1 FILE' not in o: check(False, 'a session goes on meanwhile', o)
    check(len(over) == 2 and all(57 < v < 66 for v in over.values()), 'no login after 60 s: closed, whether something is typed or not', str(over))
    junky.reset(); say(f'     DIR in a session meanwhile, with random bytes on another connection: {worst:.1f} s at most')

    say('--- telnet: many connections without a login')
    time.sleep(1); many, full, begin = [], 0, time.time()
    for i in range(16):
        x = Telnet(f'many{i}')
        try: x.answer(3); many.append(x)
        except (Hang, OSError): full += 1
    check(len(many) == 11 and full == 5, 'with one session: 11 more get in, 5 are refused', f'{len(many)} {full}')
    stop, tries, worst = time.time() + 20, 0, 0
    for x in many: x.send('TEST\r')
    while time.time() < stop:                                   # everyone tries passwords
        for i, x in enumerate(many):
            try:
                if x.read(0.01).endswith('password: '): x.send('WRONG\r'); tries += 1
            except (Hang, OSError):
                try: x = many[i] = Telnet(f'again{i}'); x.answer(3); x.send('TEST\r')
                except (Hang, OSError): pass
        t0 = time.time(); o = t.cmd(f'DIR {PROG}CONTAKE.386', 30); worst = max(worst, time.time() - t0)
        if '1 FILE' not in o: check(False, 'a session goes on meanwhile', o)
    check(tries > 20 and worst < 5, f'{tries} wrong passwords in 20 s: the session goes on, DIR took {worst:.1f} s at most')
    ms, x = peer.ping(mac, TELNET_IP, 50, 56, os.urandom); check(not x, f'and so does ping, {ms[-1] if ms else 0:.0f} ms at most', str(x))
    for x in many: x.close()
    time.sleep(2); x, m = telnet('after'); x.close(); check(True, 'when they are gone a login works')

    say('--- telnet: the file changes while it runs')
    users(['TEST,NEWPASS,0', 'JO,PW,5']); attempts('changed', [('TEST', 'SECRET1', NO_PW), ('TEST', 'NEWPASS', MENU), ('OPEN', None, NO_ID)])
    os.rename(f'{host(NET)}/USERS.TXT', f'{host(NET)}/USERS.OLD'); attempts('no file any more', [('TEST', 'NEWPASS', 'Unable to log on'), ('OPEN', None, 'Unable to log on')])
    users([]); attempts('an empty file', [('TEST', 'NEWPASS', 'Unable to log on')])
    users(good, end=''); attempts('and back', [('TEST', 'SECRET1', MENU)])
    procs[0].send_signal(signal.SIGSTOP); x = Telnet('away'); x.answer(); x.send('TEST\r'); t0 = time.time(); slow, late = 0, 0
    while time.time() < t0 + 20:
        t1 = time.time(); ms, bad = peer.ping(mac, TELNET_IP, 1, 56, os.urandom, timeout=15); slow = max(slow, time.time() - t1); late += len(bad); time.sleep(0.2)
    try: o = x.read(1)
    except Hang as e: o = str(e)
    procs[0].send_signal(signal.SIGCONT)
    check(MENU not in o and 'password' not in o, f'tdfsd stops answering: no login; everything waits for {slow:.1f} s, {late} pings lost', repr(o)); x.close(); time.sleep(35)
    attempts('tdfsd is back', [('TEST', 'SECRET1', MENU)])
    o = t.cmd(f'DIR {PROG}CONTAKE.386', 60); check('1 FILE' in o, 'and the session goes on', o[-200:])
    t.close(); check(wait_state(3, 'detached', 10), 'it is detached')

    say('--- telnet: whose session it is')
    j = telnet('jo', 2, user='JO', password='PW'); m = telnet('x'); m[0].close(); check(ap_state(m[1], 2, True) == 'in use by JO', 'the menu shows the user', m[1])
    j.close(); wait_state(2, 'detached', 10)
    o, m = telnet('open', user='OPEN'); check(ap_state(m, 2, True) == 'detached, JO' and ap_state(m, 3, True) == 'detached, TEST', 'and whose the detached ones are', m)
    for what in ('2', 'R 2', '3', 'r3'): o.send(what + '\r'); m = o.menu(); check('belongs to another user' in m, f'another user is refused: {what}', m)
    x = telnet('priv', 2); o.send('\r'); m = o.menu(); check(ap_state(m, 2, True) == 'in use by TEST', 'a privileged user can connect', m); x.close(); wait_state(2, 'detached', 10)
    o.send('\r'); m = o.menu(); check(ap_state(m, 2, True) == 'detached, JO', 'and it stays the session of its user', m)
    j = telnet('jo', 2, user='JO', password='PW'); check(True, 'who can connect again'); j.close(); wait_state(2, 'detached', 10)
    j, m = telnet('jo', user='JO', password='PW'); j.send('R 2\r'); m = j.menu(); check('Given back' in m and ap_state(m, 2, True) == 'free', 'and give it back', m)
    check(o.join(2) == '', 'then it is free for another user'); o.close(); wait_state(2, 'detached', 10); j.send('2\r'); m = j.menu()
    check('another user' in m and ap_state(m, 2, True) == 'detached, OPEN', 'whose session it is now', m); j.close()
    x, m = telnet('priv')
    for k in (2, 3): x.send(f'R {k}\r'); m = x.menu(); check('Given back' in m, f'a privileged user gives back AP {k}', m)
    x.close()

    say('--- telnet: the console of TCPIP.386')
    out = ''
    while d := a.read(0.5): out += d
    lines = [l for l in out.split('\n') if l.strip()]
    if A.secure: check(sum(READY in l for l in lines) == 1, 'TCPIPS.386 has said once that its random numbers are ready'); lines = [l for l in lines if READY not in l]
    check(re.search(r'TEST logged on from 192\.168\.0\.\d+\n', out) and re.search(r'no login from 192\.168\.0\.\d+, 3 wrong\n', out), 'it shows logins and failed connections', out[-500:])
    check(re.search(r'\d+ more connections without a login\n', out), 'when there are many, only their number', out[-500:])
    check(not re.search(r'[^\n -~]', out) and all(l.startswith('TCPIP: Telnet: ') for l in lines), 'nothing else, no control characters', repr([l for l in lines if not l.startswith('TCPIP: Telnet: ')][:5]))
    check(not re.search('NOBODY|WRONG|(?i:secret|newpass)', out), 'and nothing that was typed', out[-500:]); say(f'     {len(lines)} lines')
    a.send('S'); o = a.until(lambda x: 'AP 3 ' in x, 30, 'counts'); say('     ' + ' / '.join(l[7:] for l in o.split('\n') if 'Telnet' in l))
    m = re.search(r'logins (\d+), wrong user ids (\d+), wrong passwords (\d+), connections without a login (\d+)', o); check(m and all(int(x) > 5 for x in m.groups()), 'S shows the counts', o)
    a.send('Q'); a.until(PROMPT.search, 60, 'end of TCPIP.386'); gets_back(b, 'Telnet has ended'); gets_back(c, 'Telnet has ended')

def test_telnet(cons):
    a, b, c, master = cons[1], cons[2], cons[3], cons[0]
    ks = APS[1:6]; others = [x for x in cons[1:] if x.k not in ks + [1]]
    say(f'--- telnet: TCPIP.386 on AP1, Telnet to AP {ks}')
    for n, bad in enumerate(('TELNET', 'TELNET 0', 'TELNET 12', 'TELNET 2 2', 'TELNET 2,3', 'TELNET 2 3 4 5 6 7 8 9 10 11 1 2')):
        open(f'{RUN}/drives/A/TELB{n}.CFG', 'w', newline='').write(f'ADDRESS {TELNET_IP}\r\nMASK 255.255.255.0\r\n{bad}\r\n')
        o = a.cmd(f'{PROG}TCPIP {NET}:TELB{n}.CFG'); check('line 3: expected AP numbers' in o, f'"{bad}" is refused', o[-200:])
    peer.arp_for = '192.168.0.10'
    o = a.start(f'{PROG}TCPIP', 'ready'); check('elnet' not in o, 'with the TCPIP.CFG as shipped Telnet is off', o[-300:])
    mac = peer.who_has(TELNET_IP)[0]
    tcp = lambda **kw: netpeer.TCP(peer, mac, TELNET_IP, **kw)
    e = tcp().connect(); check(e == 'refused', 'port 23 is closed', e)
    a.send('Q'); a.until(PROMPT.search, 60, 'end of TCPIP.386')
    open(f'{RUN}/drives/A/TEL.CFG', 'w', newline='').write(f'ADDRESS {TELNET_IP}\r\nMASK 255.255.255.0\r\ntelnet 1 {" ".join(map(str, ks))} ; test\r\n')
    start = f'{PROG}TCPIP {NET}:TEL.CFG'
    telnet_login(cons, mac, tcp)
    users(('Test,Secret1,0P,A:,DIR', 'JO,PW,5'))
    o = b.cmd(f'COPY {NET}:USERS.TXT A:USERID.SYS ;N'); a.flush()
    o = a.start(start, 'ready')
    check('cannot use AP 1' in o and f'users in A:USERID.SYS, AP {" ".join(map(str, ks))}\n' in o, 'Telnet is on, not for its own AP', o[-300:])

    stop, sent, bad = threading.Event(), [0], []
    def ping_all_the_time():
        while not stop.is_set():
            t, x = peer.ping(mac, TELNET_IP, 10, 56, os.urandom); sent[0] += 10; bad.extend(x); rtt.extend(t); time.sleep(0.3)
    rtt = []; pinger = threading.Thread(target=ping_all_the_time, daemon=True); pinger.start()

    e = tcp(port=24).connect(); check(e == 'refused', 'port 24 is closed', e)
    telnet_options()
    idle, idle_t = telnet('idle')[0], time.time()              # chooses nothing: looked at again below

    say('--- telnet: the menu')
    t, m = telnet('t'); check([ap_state(m, k) for k in ks] == ['free'] * len(ks) and ap_state(m, 1) is None, 'the menu shows the APs, all free', m)
    for text, want in (('1', 'Not a choice'), ('12', 'Not a choice'), ('0', 'Not a choice'), ('2x', 'Not a choice'), ('9999999', 'Not a choice'),
                       ('HELLO', 'Not a choice'), ('R', 'Not a choice'), ('R 2', 'not detached'), ('Q2', 'Not a choice'), ('', 'AP 2')):
        t.send(text + '\r'); o = t.menu(); check(want in o, f'menu: {text!r}: {want}', o)
    b.flush(); t.send('3\b2\r'); t.until(lambda x: 'Connected to AP 2.' in x, 30, 'AP 2'); is_taken(b)
    t.send('\r'); o = t.until(PROMPT.search, 30, 'the prompt'); check(True, 'connected to AP 2 (with a corrected typing error), it shows its prompt')
    u, m = telnet('u'); check(ap_state(m, 2) == 'in use' and ap_state(m, 3) == 'free', 'a second connection sees AP 2 in use', m)
    o = u.join(2); check('is in use' in o, 'and is refused there', o); u.send('R 2\r'); o = u.menu(); check('is in use' in o, 'it cannot give AP 2 back', o)
    check(u.join(3) == '', 'it gets AP 3')
    u.send('\r'); u.until(PROMPT.search, 30, 'the prompt of AP 3')

    say('--- telnet: a session')
    for x, name in ((t, 'AP 2'), (u, 'AP 3')):
        o = x.cmd(f'DIR {PROG}CONTAKE.386'); check('1 FILE' in o, f'DIR on {name}', o[-200:])
    o = t.cmd(f'DIR {PROG}CONTAK.38\x1b[D\x1b[D\x1b[DE\x1b[F6'); check('1 FILE' in o, 'a command corrected with the arrow keys and End', o[-200:])
    o = t.cmd('\x1b[A'); check('1 FILE' in o, 'and called back with the up arrow', o[-200:])
    for end, what in (('\r\n', 'CR LF'), ('\r\0', 'CR NUL'), ('\r', 'CR')):
        t.flush(); t.write(end.encode()); time.sleep(1); o = ''.join(iter(lambda: t.read(0.3), ''))
        check(len(re.findall(r'\n\d{0,2}[A-P]}', o)) == 1, f'{what} is one Return', repr(o))
    t.flush(); t.raw = b''; t.send(f'{PROG}CONTAKE E\r'); t.until(lambda x: ']' in x[100:], 30, 'CONTAKE E')
    i = t.raw.find(b'['); want = b''.join(b'\r\0' if x == 13 else bytes([x]) for x in range(256))
    check(t.raw[i + 1:i + 1 + len(want) + 1] == want + b']', 'every byte value comes through, FF as FF FF and CR as CR NUL', t.raw[i:i + 270].hex())
    t.flush(); keys = bytes(x for x in range(1, 256) if x not in (3, 19, 17, 16, 12, 1, 90)); got = ''
    for i in range(0, len(keys), 40): t.send(keys[i:i + 40].decode('latin1').replace('\r', '\r\0')); got += t.until(lambda x: x.count(' ') >= len(keys[i:i + 40]), 30, 'keys')
    check(got.split() == [f'{x:02X}' for x in keys], 'and so does every key, FF too', got)
    t.send('Z'); t.until(PROMPT.search, 30, 'end of CONTAKE E')
    text = ''.join(f'{i:06d} {"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnop"[i % 30:]}\r\n' for i in range(3000))
    open(f'{host(NET)}/TLINES.TXT', 'w', newline='').write(text)
    lines, show = text.replace('\r', ''), f'TYPE {NET}:TLINES.TXT'
    both = {}
    def one(x):
        t0 = time.time(); both[x.name] = x.cmd(show); both[x.name + 't'] = time.time() - t0
    one(t); check(lines in both['t'], f'TYPE of {len(text)} bytes comes complete', f'{len(both["t"])} bytes'); say(f'     {len(text) / both["tt"]:.0f} bytes a second')
    join(parallel([(x, one) for x in (t, u)])); check(lines in both.get('t', '') and lines in both.get('u', ''), 'and on two sessions at once')
    say(f'     {len(text) / both["tt"]:.0f} and {len(text) / both["ut"]:.0f} bytes a second')
    check(not b.read(1) and INUSE in c.read(1), 'none of that is on the own consoles of AP 2 and AP 3')

    say('--- telnet: detach and connect again')
    data = os.urandom(3000000); open(f'{host(NET)}/TBIG.DAT', 'wb').write(data)
    t.flush(); t.send(f'COPY {NET}:TBIG.DAT {NET}:TBIG2.DAT ;N\r'); time.sleep(1); t.close()
    check(wait_state(2, 'detached', 10), 'the connection is closed while AP 2 copies: detached')
    p = f'{host(NET)}/TBIG2.DAT'; end = time.time() + 120
    while time.time() < end and not (os.path.exists(p) and open(p, 'rb').read()[:len(data)] == data): time.sleep(1)
    check(os.path.exists(p) and open(p, 'rb').read()[:len(data)] == data, 'the copy goes on and is complete')
    t = telnet('t', 2); t.flush(); t.send(show + '\r'); time.sleep(0.5); t.close()
    t, m = telnet('t'); check(ap_state(m, 2) == 'detached', 'closed again while it types', m)
    t.send('2\r'); o = t.until(PROMPT.search, 60, 'the end of TYPE').split('it.\n', 1)[-1]
    tail = o[:o.rfind('\n')].strip('\n'); n = len(tail)
    check('Connected' not in tail and n > 1000 and tail in lines and '002999' in tail, f'connected again: the rest of the file, {n} bytes, and the prompt', o[:100] + ' ... ' + o[-100:])
    o = t.cmd(f'DIR {PROG}CONTAKE.386'); check('1 FILE' in o, 'and it goes on as usual', o[-200:])

    say('--- telnet: clients that stop reading or vanish')
    t.close(); u.close(); check(wait_state(2, 'detached', 10) and wait_state(3, 'detached', 10), 'both closed: detached')
    raw = tcp(); s = telnet('stops', 2, raw); s.flush(); s.raw = b''
    s.send(show + '\r'); s.read(0.3); raw.window = 0; raw.segment(netpeer.ACK)
    u = telnet('u', 3); worst = 0
    for i in range(20):
        t0 = time.time(); o = u.cmd(f'DIR {PROG}CONTAKE.386'); worst = max(worst, time.time() - t0); raw.recv(0.2)
        if '1 FILE' not in o: check(False, 'AP 3 works meanwhile', o); break
    say(f'     20 times DIR on AP 3 meanwhile, the slowest {worst:.1f} s')
    before = len(s.raw); raw.recv(5)
    check(not raw.closed and before < len(text) / 2, f'a client that takes nothing for {20 * worst + 5:.0f} s or less keeps its connection, {before} bytes came before')
    raw.window = 8192; raw.segment(netpeer.ACK); s.until(PROMPT.search, 120, 'the rest'); got = s.raw.replace(b'\r', b'').replace(b'\0', b'').decode('latin1')
    check(lines in got, 'then it gets every byte that was held up', f'{len(got)} bytes')
    s.send(show + '\r'); s.read(0.3); raw.vanish(); gone = time.time()
    check(state(2) == 'in use', 'it vanishes without a word: still in use at first')

    say('--- telnet: malformed input')
    rnd = random.Random(1)
    for i in range(40):                                        # in the menu, then before the login
        junk = b''.join(rnd.choice((b'\xff', b'\xff\xfa', b'\xff\xf0', b'\xff\xfb', b'\xff\xfd', b'\xff\xff', bytes([rnd.choice([x for x in range(256) if x not in b'0123456789'])]))) for _ in range(3000))
        x = tcp(); t = Telnet('junk', x)
        if i < 30: t.login()
        while junk and not x.closed: n = rnd.choice((1, 2, 3, 100, 1460)); x.send(junk[:n]); junk = junk[n:]; x.recv(0.002)
        x.recv(0.05); x.reset(); junk_end = time.time()
    x = tcp(); Telnet('sub', x).login(); x.recv(0.5); x.send(b'\xff\xfa\x18')
    for i in range(70): x.send(bytes(1400)); x.recv(0.02)
    x.send(b'\xff\xf0Q\r'); d = x.recv(3); check(b'Bye' in d, 'a subnegotiation of 98,000 bytes is skipped', str(d[-60:]) + x.closed); x.vanish()
    x = tcp(); Telnet('sum', x).login(); x.recv(0.5)
    x.segment(24, b'Q\r', bad=True); d = x.recv(0.5); check(not d and not x.closed, 'a segment with a bad checksum is ignored', str(d))
    x.segment(24, b'Q\r', options=b'\x02\xff\x05\x00'); x.segment(24, b'Q\r', options=b'\x08\x00\x01\x01'); x.segment(24, b'Q\r', seq=x.seq + 100000); x.recv(1); x.reset()
    v = tcp(); q = Telnet('split', v); q.login(); v.send(b'\r', 1); q.menu()
    u.flush(); u.write(bytes.fromhex('fffa18' + '00' * 50 + 'fff0fffd18fffb1f')); o = u.cmd(f'DIR {PROG}CONTAKE.386'); check('1 FILE' in o, 'a session goes on after options and a subnegotiation', o[-200:])
    u.close(); wait_state(3, 'detached', 10); q.send('3\r'); q.until(lambda x: 'Connected to AP 3.' in x, 30, 'AP 3')
    q.flush(); v.send(f'DIR {PROG}CONTAKE.386\r\n'.encode(), 1); o = q.until(PROMPT.search, 30, 'DIR'); check('1 FILE' in o, 'a command in segments of one byte', o[-200:]); q.close()

    say('--- telnet: too many connections')
    time.sleep(max(0, junk_end + 125 - time.time()))           # some ignored our reset, sent beyond their closed window: until the menu closes them
    many = []
    for i in range(40): many.append(socket.create_connection(('127.0.0.1', A.ether + 5), timeout=10))
    end, seen = time.time() + 8, [b''] * 40
    while time.time() < end:
        for x in select.select([y for y in many if y.fileno() >= 0], [], [], 0.5)[0]:
            i = many.index(x)
            try: d = x.recv(4096)
            except OSError: d = b''
            if d: seen[i] += d
            else: x.close()
    n, r = sum(b'user id: ' in x for x in seen), sum(b'in use. Try' in x for x in seen)
    check(8 <= n <= 12 and n + r <= 40 and r > 0, f'40 at once: {n} are asked for a user id, {r} are told that all are in use, {40 - n - r} get nothing')
    for x in many: x.close()
    time.sleep(1); check(state(3) == 'detached', 'after that a new one gets the menu')
    for i in range(300): tcp().segment(netpeer.SYN); time.sleep(0.002)
    t0 = time.time(); m = None
    while m is None and time.time() < t0 + 90:
        try: x, m = telnet('flood'); x.close()
        except (Hang, OSError): time.sleep(1)
    check(m, f'300 connections that are never completed: after {time.time() - t0:.0f} s a new one gets the menu')

    end = idle.ends(max(1, idle_t + 150 - time.time())); check(end is not None and 'Nothing chosen' in end, 'a connection that chooses nothing is closed', str(end))
    check(wait_state(2, 'detached', max(1, gone + 150 - time.time())), 'the client that vanished is noticed: detached'); say(f'     after {time.time() - gone:.0f} s or less')
    t = telnet('t', 2); t.close(); wait_state(2, 'detached', 10)

    say('--- telnet: give back to the own console')
    b.flush(); t, m = telnet('t'); t.send('r2\r'); o = t.menu(); check('Given back' in o and ap_state(o, 2) == 'free', 'R 2: AP 2 is free again', o); gets_back(b, 'after R 2')
    c.flush(); t.send('R 3\r'); t.menu(); gets_back(c, 'after R 3')

    say(f'--- telnet: STRES386 and copies on all {len(APS) - 1} other APs, AP 2 through Telnet, AP 3 on its own console')
    check(t.join(2) == '', 'AP 2 again'); t.send('\r'); t.until(PROMPT.search, 30, 'the prompt of AP 2'); t.k = 2
    def work(con): stres(con, LOCAL); stres(con, NET); copies(con, 'PT')
    more = [telnet(f'm{k}', k) for k in ks[2:]]
    for x, k in zip(more, ks[2:]): x.k = k
    join(parallel([(x, work) for x in [t, c] + more + others]))
    more.append(telnet('u', 3)); more[-1].k = 3
    join(parallel([(x, work) for x in [t] + more]))
    both.clear(); join(parallel([(x, one) for x in [t] + more]))
    check(all(lines in both.get(x.name, '') for x in [t] + more), f'then TYPE on {len(more) + 1} sessions at once, all complete')

    say('--- telnet: resets and the end')
    t.flush(); master.cmd('PCSRESET 2', 120); o = t.until(PROMPT.search, 120, 'AP 2 after its reset'); check('TurboDOS' in o, 'AP 2 is reset: its sign-on comes over Telnet', o[-300:])
    o = t.cmd(f'DIR {PROG}CONTAKE.386'); check('1 FILE' in o, 'and it works', o[-200:])
    b.flush(); a.send('S'); o = a.until(lambda x: 'AP 3 ' in x, 30, 'counts'); check('AP 2 in use by TEST from 192.168.0.2' in o, 'S shows who uses what', o); say('     ' + ' / '.join(l[7:] for l in o.split('\n') if l.startswith('TCPIP:') and 'Telnet: ' not in l))
    c.flush(); a.send('Q'); o = t.ends(20); check(o is not None and 'is ending' in o, 'Q on AP1: the client is told and the connection closed', str(o))
    stop.set(); pinger.join()
    a.until(PROMPT.search, 60, 'end of TCPIP.386'); gets_back(b, 'TCPIP.386 has ended'); gets_back(c, 'TCPIP.386 has ended')
    rtt.sort(); check(not bad, f'{sent[0]} pings during all that, all answered', f'{len(bad)} bad: ' + '; '.join(bad[:5]))
    say(f'     ms: median {rtt[len(rtt) // 2]:.2f} 99 % {rtt[len(rtt) * 99 // 100]:.2f} max {rtt[-1]:.2f}')
    for how in ('^S ^C', 'a reset of AP 1'):
        a.start(start, 'ready'); b.flush(); t = telnet('t', 2)
        if how == '^S ^C': a.send('\x13\x03')
        else: master.cmd('PCSRESET 1', 120)
        a.until(PROMPT.search, 120, f'the prompt after {how}'); gets_back(b, f'TCPIP.386 ended with {how}'); t.close()
    say('--- telnet: TCPIP.386 started by AP 1 itself (WARMST01.AUT)')
    o = a.cmd(f'AUTOLOAD TCPIP {NET}:TEL.CFG') + a.cmd('RENAME AUTOLOAD.AUT WARMST01.AUT')
    a.flush(); master.cmd('PCSRESET 1', 120); a.until(lambda x: 'TCPIP: ready' in x, 60, 'TCPIP.386 by itself after a reset')
    t = telnet('t', 2); o = t.cmd(f'DIR {PROG}CONTAKE.386'); check('1 FILE' in o, 'it starts after a reset and Telnet works', o[-200:]); t.close()
    a.send('Q'); a.until(lambda x: 'TCPIP: ready' in x, 60, 'TCPIP.386 again after Q'); check(state(2) == 'free', 'after Q it starts again')
    b.cmd('DELETE WARMST01.AUT ;N'); a.send('Q'); a.until(PROMPT.search, 60, 'end of TCPIP.386'); check(True, 'without the file it does not')

# ---- ftp ---------------------------------------------------------------------
FTP_FREE = 6 << 20                      # what the test ftp leaves free on the FAT drive

def ftp_image(image):
    """A read-only file on A:, and one that fills most of it"""
    at = f'{image}@@1048576'
    open(f'{RUN}/RO.TXT', 'wb').write(b'do not touch\r\n')
    subprocess.run(['mcopy', '-i', at, f'{RUN}/RO.TXT', '::/'], check=True)
    subprocess.run(['mattrib', '+r', '-i', at, '::/RO.TXT'], check=True)
    free = int(re.sub(r'\D', '', subprocess.run(['mdir', '-i', at, '::/'], check=True, capture_output=True, text=True).stdout.strip().split('\n')[-1]))
    with open(f'{RUN}/FILL.DAT', 'wb') as f: f.truncate(free - FTP_FREE)
    subprocess.run(['mcopy', '-i', at, f'{RUN}/FILL.DAT', '::/'], check=True)
    os.unlink(f'{RUN}/FILL.DAT')

def fat_check():
    """After the end of the machine: is the FAT drive as it should be?"""
    image, part = f'{RUN}/disk.img', f'{RUN}/fat.img'
    if not os.path.exists(image): return
    with open(image, 'rb') as f, open(part, 'wb') as g:
        f.seek(446 + 8); start, n = struct.unpack('<II', f.read(8))
        f.seek(start * 512); shutil.copyfileobj(io.BytesIO(f.read(n * 512)), g)
    p = subprocess.run(['/sbin/fsck.fat', '-n', part], capture_output=True, text=True)
    check(p.returncode == 0, 'fsck.fat finds nothing wrong with the FAT drive', p.stdout[-800:])
    names = subprocess.run(['mdir', '-/', '-b', '-i', part, '::/'], capture_output=True, text=True).stdout
    check('$FTP$' not in names and '.$$$' not in names, 'and no temporary file is left on it', str(re.findall(r'.*\$.*', names)))
    os.unlink(part)

def fat_repair():
    """Repair the FAT drive of the machine, which is off. What was wrong"""
    image, part = f'{RUN}/disk.img', f'{RUN}/fat.img'
    with open(image, 'r+b') as f:
        f.seek(446 + 8); start, n = struct.unpack('<II', f.read(8))
        f.seek(start * 512); open(part, 'wb').write(f.read(n * 512))
        p = subprocess.run(['/sbin/fsck.fat', '-a', '-w', part], capture_output=True, text=True)
        f.seek(start * 512); f.write(open(part, 'rb').read())
    os.unlink(part)
    return '\n'.join(l for l in p.stdout.split('\n') if l.strip() and not l.startswith(('fsck.fat', part, 'Performing changes'))).strip()

class Ftp(ftplib.FTP):
    """ftplib with PASV or EPSV. ftplib itself uses EPSV only for IPv6."""
    def __init__(self, user='TEST', password='Secret1', epsv=False, timeout=60):
        super().__init__(timeout=timeout)
        self.epsv = epsv
        self.connect('127.0.0.1', A.ether + 8)
        if user: self.login(user, password)
    def makepasv(self):
        if self.epsv: return ftplib.parse229(self.sendcmd('EPSV'), self.sock.getpeername())
        return ftplib.parse227(self.sendcmd('PASV'))
    def put(self, path, data): return self.storbinary(f'STOR {path}', io.BytesIO(data))
    def get(self, path):
        out = []; self.retrbinary(f'RETR {path}', out.append); return b''.join(out)
    def ls(self, path=''):
        out = []; self.retrlines(f'LIST {path}'.strip(), out.append); return out
    def names(self, path=''): return [x.split()[-1] for x in self.ls(path)]
    def says(self, command):
        """The answer, also when it is an error"""
        try: return self.sendcmd(command)
        except ftplib.Error as e: return str(e)
    def data(self, command):
        """Start a transfer; the data socket"""
        return self.transfercmd(command)
    def drop(self):                                         # end with a reset
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('ii', 1, 0)); self.close()

def refused(fn, *codes):
    """'' if fn fails with one of these answers"""
    try: r = fn()
    except ftplib.Error as e: return '' if str(e)[:3] in codes else str(e)
    except OSError as e: return repr(e)
    return f'no error: {r!r}'

def differs(got, want):
    return '' if got == want else f'{len(got)} bytes, not {len(want)}' if len(got) != len(want) else \
        f'different from byte {next(i for i in range(len(want)) if got[i] != want[i])}'

def on_host(path, drive=NET):
    """The bytes of a file on a tdfsd drive, whatever the case of its name"""
    d = host(drive)
    for part in path.split('/'): d += '/' + next(x for x in os.listdir(d) if x.upper() == part.upper())
    return open(d, 'rb').read()

LISTED = re.compile(r'([d-])r([w-])[x-]r-[x-]r-[x-] +1 turbodos turbodos +(\d+) (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) +(\d+) +(\d{4}) ([^ ]+)\Z')

def ftp_logins(cons, a, start):
    say('--- ftp: logins')
    WRONG = '530 Wrong user id or password'
    f = Ftp(None)
    check(f.welcome.startswith('220 '), 'it greets', f.welcome)
    for c in ('PWD', 'CWD /A', 'LIST', 'NLST', 'PASV', 'EPSV', 'RETR /A/RO.TXT', 'STOR /A/X', 'DELE /A/X', 'MKD /A/X', 'RMD /A/X', 'RNFR /A/X', 'RNTO /A/X', 'SIZE /A/RO.TXT', 'MDTM /A/RO.TXT', 'TYPE I'):
        o = f.says(c); check(o.startswith('530 '), f'not logged in: {c} is refused', o)
    check(all(f.says(c)[:3] == w for c, w in (('SYST', '215'), ('FEAT', '211'), ('NOOP', '200'), ('PASS x', '503'), ('USER', '501'))), 'SYST, FEAT and NOOP work')
    t0 = time.time(); o = f.says('USER NOBODY'), f.says('PASS x'); t = time.time() - t0
    check(o[0].startswith('331') and o[1] == WRONG and 1.5 < t < 4, f'an unknown user gets no other answer than a wrong password, after {t:.1f} s', str(o))
    f.says('USER TEST'); o = f.says('PASS SECRET'); check(o == WRONG, 'wrong password', o)
    f.says('USER TEST'); o = f.says('PASS SECRET12'); check(o == WRONG, 'a password that is too long', o)
    try: o = f.getresp()
    except (ftplib.Error, EOFError) as e: o = str(e)
    check('421' in o, 'after three it closes', o)
    for user, pw in (('anonymous', 'me@here'), ('ANONYMOU', 'x'), ('ftp', ''), ('TEST', ''), ('LOCKED', 'PW'), ('', '')):
        x = Ftp(None)
        try: o = x.login(user, pw)
        except (ftplib.Error, EOFError) as e: o = str(e)
        check(not o.startswith('230'), f'no login for {user!r} {pw!r}', o); x.close(); time.sleep(0.2)
    for user, pw in (('test', 'SECRET1'), ('JO', 'pw'), ('OPEN', 'anything')):
        x = Ftp(user, pw); check(x.pwd() == '/', f'{user} gets in'); check(x.says('USER JO')[:3] == '503', 'a second USER is refused'); check(x.quit().startswith('221'), 'QUIT')
    x, y = Ftp(), Ftp()
    e = refused(lambda: Ftp(), '421'); check(not e, 'a third user is told that all connections are in use', e)
    x.quit(); time.sleep(0.5); z = Ftp('JO', 'PW'); check(z.pwd() == '/', 'and gets in when one has left'); z.quit(); y.quit()
    os.rename(f'{host(NET)}/USERS.TXT', f'{host(NET)}/USERS.OLD')
    e = refused(lambda: Ftp(), '530'); check(not e, 'no file of users any more: nobody gets in', e)
    os.rename(f'{host(NET)}/USERS.OLD', f'{host(NET)}/USERS.TXT'); time.sleep(0.3)
    f = Ftp(None); t0 = time.time(); e = ''
    try: f.sock.settimeout(75); e = f.getresp()
    except (ftplib.Error, EOFError, OSError) as x: e = str(x)
    check('421' in e and 55 < time.time() - t0 < 66, f'no login: closed after {time.time() - t0:.0f} s', e)

def ftp_commands(mac):
    say('--- ftp: commands')
    f = Ftp()
    for c, want in (('SYST', '215 UNIX'), ('TYPE A', '200'), ('TYPE I', '200'), ('type a n', '200'), ('TYPE L 8', '200'), ('TYPE E', '504'), ('TYPE', '501'),
                    ('MODE S', '200'), ('MODE B', '504'), ('STRU F', '200'), ('STRU R', '504'), ('PORT 127,0,0,1,4,1', '502'), ('EPRT |1|127.0.0.1|1025|', '502'),
                    ('EPSV 1', '229'), ('EPSV 2', '522'), ('EPSV ALL', '200'), ('PASV', '227'), ('ABOR', '226'), ('REST 5', '502'), ('APPE X', '502'), ('SITE HELP', '502'),
                    ('AUTH TLS', '502'), ('NOSUCH', '502'), ('', '502'), ('NOOP', '200'), ('CDUP', '250'), ('LIST', '425'), ('RETR /A/RO.TXT', '425'), ('STOR /A/NEW.TXT', '425'), ('RNTO /A/X', '503')):
        o = f.says(c); check(o.startswith(want), f'{c!r}: {want}', o)
    check('\n EPSV\n' in f.sendcmd('FEAT') and '\n SIZE\n' in f.sendcmd('FEAT'), 'FEAT lists SIZE and EPSV')
    f.sendcmd('RNFR /A/RO.TXT'); f.sendcmd('NOOP'); check(f.says('RNTO /A/RX.TXT')[:3] == '503', 'RNTO must come right after RNFR')
    say('--- ftp: paths')
    for c, want in (('CWD /A', '/A'), ('CWD ..', '/'), ('CWD ..', '/'), ('CWD a', '/A'), ('CWD /a:/', '/A'), ('CWD .', '/A'), ('CWD ../E/./', '/E'), ('CDUP', '/'), ('CWD //K//', '/K'), ('CWD /', '/')):
        o = f.says(c); check(o[:3] == '250' and f.pwd() == want, f'{c}: {want}', f'{o} {f.pwd()}')
    for c in ('CWD /Q', 'CWD /D', 'CWD /A/NODIR', 'CWD /A/RO.TXT', 'CWD /K/X', 'CWD /AB', 'CWD 1', 'CWD /A/NODIR/..x', 'RETR', 'RETR /', 'RETR /A', 'STOR /A', 'STOR /', 'DELE /A', 'DELE /', 'RMD /A', 'RMD /', 'MKD /A', 'MKD /Q', 'RNFR /', 'RNFR /A',
              'SIZE /A', 'SIZE /A/NOFILE.X', 'DELE /A/NOFILE.X', 'RETR /A/NOFILE.X', 'MDTM /A/NOFILE.X'):
        if c[:4] in ('RETR', 'STOR'): f.sendcmd('PASV')
        o = f.says(c); check(o[:3] in ('550', '501'), f'{c} is refused', o)
    for drive in (LOCAL, NET, CPM):
        for name in ('A*.TXT', 'A?.TXT', '$.DIR', '$.DSK', 'NINECHARS.X', 'X.FOUR', 'A.B.C', '.X', 'A B', 'A:X', 'A\\X', 'X.', '[X]', 'A;1', 'A=B', '...', 'X' * 200, 'Y/' * 80):
            f.sendcmd('EPSV'); o = f.says(f'STOR /{drive}/{name}'); check(o[:3] in ('550', '500'), f'no such name on {drive}: {name[:20]}', o)
            for c in ('DELE', 'SIZE') if name[0] in 'A$' else ():
                o = f.says(f'{c} /{drive}/{name}'); check(o[:3] == '550', f'{c} {name}', o)
    root = f.ls('/'); names = [x.split()[-1] for x in root]
    check(names[0] == 'A' and set('AEFGHIJK') <= set(names) and 'D' not in names and all(x.startswith('drwx') for x in root), f'/ shows the drives: {" ".join(names)}', str(root[:3]))
    say('--- ftp: by hand')
    def raw(data, seconds=3):
        s = socket.create_connection(('127.0.0.1', A.ether + 8), timeout=10); out = b''
        s.sendall(b'USER TEST\r\nPASS SECRET1\r\n' + data); s.settimeout(seconds)
        try:
            while d := s.recv(4096): out += d
        except OSError: pass
        s.close(); return out.decode('latin1')
    o = raw(b'PWD\r\nCWD /A\r\nPWD\r\nNOOP\r\nQUIT\r\n'); check(o.count('\r\n') == 8 and '"/A"' in o and '221' in o, 'many commands at once are answered in turn', repr(o))
    o = raw(b'PWD\nnoop\n'); check('257' in o and '200 OK' in o, 'LF alone ends a line', repr(o))
    o = raw(b'X' * 5000 + b'\r\nPWD\r\nQUIT\r\n'); check(o.count('\n500 ') == 1 and '257' in o, 'a line of 5000 characters: one error, then it goes on', repr(o))
    o = raw(b'CWD /A\x00B\r\nCWD /\xc4\r\n\x01\x02\r\nPWD\r\nQUIT\r\n'); check(o.count('\n500 ') == 3 and '"/"' in o, 'binary characters in a command', repr(o))
    o = raw(b'\xff\xf4\xff\xf2ABOR\r\n\xff\xfb\x06PWD\r\nQUIT\r\n'); check('226' in o and '257' in o, 'Telnet commands before ABOR are ignored', repr(o))
    o = raw(os.urandom(20000) + b'\r\nPWD\r\nQUIT\r\n', 20); check('257' in o, '20 KB of random bytes do no harm', repr(o[-200:]))
    check(f.says('NOOP')[:3] == '200', 'the other user has noticed nothing'); f.quit()
    time.sleep(1)
    say('--- ftp: the data connection')
    f = Ftp(); port = f.makepasv()[1]
    check(port in (A.ether + 9, A.ether + 10) and '(127,0,0,1,' in f.sendcmd('PASV'), 'PASV gives the address and the ports of TCPIP.CFG', str(port))
    x = netpeer.TCP(peer, mac, TELNET_IP, port=port); x.connect(); x.recv(1)
    check(x.closed == 'reset', 'a data connection from another address is reset', x.closed or 'still open')
    check(f.get('/A/RO.TXT') == b'do not touch\r\n', 'the right one works after that')
    f.sendcmd('PASV'); s = socket.create_connection(('127.0.0.1', port)); time.sleep(0.5); s2 = socket.create_connection(('127.0.0.1', port)); s2.settimeout(3)
    try: o = s2.recv(10)
    except ConnectionResetError: o = b''
    except OSError as e: o = e
    check(o == b'', 'a second data connection is closed', repr(o)); f.voidcmd('NOOP')
    s.close(); s2.close(); f.sendcmd('ABOR')
    s = socket.create_connection(('127.0.0.1', port)); s.settimeout(3)
    try: o = s.recv(10)
    except ConnectionResetError: o = b''
    except OSError as e: o = e
    check(o == b'', 'none is taken without PASV', repr(o)); s.close()
    f.sendcmd('EPSV'); t0 = time.time(); o = f.sendcmd('RETR /A/RO.TXT'); e = ''
    try: f.sock.settimeout(45); e = f.getresp()
    except ftplib.Error as x: e = str(x)
    check(o[:3] == '150' and e[:3] == '425' and 27 < time.time() - t0 < 35, f'no data connection comes: 425 after {time.time() - t0:.0f} s', f'{o} {e}'); f.quit()

FTP_SIZES = (0, 1, 127, 128, 129, 1000, 1460, 4096, 16384, 65535, 65536, 100001, 1048577)

def ftp_files(cons, drive, sizes=FTP_SIZES):
    """Files, lists and directories on one drive"""
    f, dirs, bad = Ftp(epsv=drive == NET), drive != CPM, []
    say(f'--- ftp: files on {drive}:')
    top = f'/{drive}'
    if dirs:
        check(f.mkd(f'{top}/ftpdir') == f'{top}/FTPDIR', 'MKD'); check(f.says(f'MKD {top}/FTPDIR')[:3] == '550', 'MKD of what exists')
        f.cwd(f'{top}/FTPDIR'); f.mkd('sub'); f.cwd('SUB'); check(f.pwd() == f'{top}/FTPDIR/SUB', 'CWD into a new directory'); f.cwd('..')
    else:
        check(f.says(f'MKD {top}/X')[:3] == '550', 'no directories on a CP/M drive'); f.cwd(top)
    for i, size in enumerate(sizes):
        data, name = os.urandom(size), f'f{i}.dat'
        try:
            r = f.put(name, data); n = f.size(name); e = differs(f.get(name), data)
            if e or n != size or r[:3] != '226': bad.append(f'{size}: {r}, SIZE {n}, {e}')
            if drive == NET and (e := differs(on_host(f'FTPDIR/{name}'), data)): bad.append(f'{size} on the host: {e}')
        except (ftplib.Error, OSError) as e: bad.append(f'{size}: {e!r}'); break
    check(not bad, f'{len(sizes)} files of 0 to {max(sizes)} bytes go there and back, same bytes and SIZE', '; '.join(bad))
    lines = f.ls(); found = {m[7]: m for m in map(LISTED.match, lines) if m}
    check(len(found) == len(lines) and all(int(found[f'F{i}.DAT'][3]) == n for i, n in enumerate(sizes)), 'LIST has a line that clients understand for each, with its length', str(lines[:4]))
    if dirs:
        check(found['SUB'][1] == 'd', 'and the directory')
        years = {m[6] for n, m in found.items() if n != 'SUB'}; say(f'     dates: {years}, MDTM {f.says("MDTM F1.DAT")}')
    check(sorted(f.nlst('F1*.DAT')) == sorted(f'F{i}.DAT' for i in range(len(sizes)) if str(i)[0] == '1') and f.nlst('*.XYZ') == [], 'NLST with a pattern', str(f.nlst('F1*.DAT')))
    n = f.nlst(f'{f.pwd()}/F?.dat'); check(len(n) == min(10, len(sizes)) and f.size(n[0]) == sizes[0], 'and with a path: names that RETR takes', str(n))
    check(f.names('-la f1.dat') == ['F1.DAT'] and f.ls('-a') == f.ls(), 'LIST of one file, and options are ignored')
    a, b = os.urandom(50000), os.urandom(777)
    f.put('SAME.X', a); f.put('SAME.X', b); check(f.get('SAME.X') == b, 'STOR replaces a file')
    f.voidcmd('TYPE A'); t = b'one\r\ntwo\nthree\x1a\x00\xff'; f.put('TEXT.TXT', t); f.voidcmd('TYPE A'); check(f.get('TEXT.TXT') == t, 'TYPE A changes nothing')
    e = refused(lambda: f.rename('SAME.X', 'F1.DAT'), '550'); check(not e and f.get('SAME.X') == b, 'RNTO never replaces a file', e)
    f.rename('SAME.X', 'other.y'); check(f.get('OTHER.Y') == b and f.says('SIZE SAME.X')[:3] == '550', 'RNFR and RNTO')
    if dirs:
        f.rename('OTHER.Y', 'SUB/MOVED.Y'); check(f.get(f'{top}/FTPDIR/SUB/MOVED.Y') == b, 'into another directory')
        f.rename(f'{top}/FTPDIR/SUB/MOVED.Y', f'{top}/FTPDIR/OTHER.Y'); check(f.get('OTHER.Y') == b, 'and back with whole paths')
        f.rename('SUB', 'SUB2'); check('SUB2' in f.names() and 'SUB' not in f.names(), 'a directory gets another name'); f.rename('SUB2', 'SUB')
        check(f.says('RNFR SUB')[:3] == '350' and f.says('RNTO SUB/IN')[:3] == '550', 'not into itself')
        check(f.says('DELE SUB')[:3] == '550' and f.says('RMD OTHER.Y')[:3] == '550' and f.says('STOR SUB')[:3] in ('425', '550'), 'DELE is for files and RMD for directories')
    other = NET if drive != NET else LOCAL
    check(f.says('RNFR OTHER.Y')[:3] == '350' and f.says(f'RNTO /{other}/OTHER.Y')[:3] == '550', 'not to another drive')
    f.delete('OTHER.Y'); f.delete('TEXT.TXT'); check(f.says('DELE OTHER.Y')[:3] == '550', 'DELE')
    con = cons[2]; data = os.urandom(12345)
    f.put(f'{top}/ONDISK.DAT', data); o = con.cmd(f'COPY {drive}:ONDISK.DAT {OUT}:ONDISK{drive}.DAT ;N')
    got = on_host(f'ONDISK{drive}.DAT', OUT)
    check(got[:12345] == data and len(got) <= 12416, 'another AP reads the same file', f'{len(got)} {o[-100:]!r}'); f.delete(f'{top}/ONDISK.DAT')
    if dirs:
        check(f.says(f'RMD {top}/FTPDIR')[:3] == '550', 'RMD of a directory that is not empty'); f.rmd('SUB')
        for n in f.names(): f.delete(n)
        f.cwd('/'); f.rmd(f'{top}/FTPDIR'); check(f.says(f'CWD {top}/FTPDIR')[:3] == '550', 'RMD')
    else:
        for i in range(len(sizes)): f.delete(f'F{i}.DAT')
    check(not [n for n in f.names(top) if n.startswith('$FTP$')], 'no temporary files'); f.quit()

def ftp_special():
    say('--- ftp: read-only files, user areas and other clients')
    f = Ftp()
    d = host(NET); open(f'{d}/RONET.TXT', 'wb').write(b'also not\r\n'); os.chmod(f'{d}/RONET.TXT', 0o444); os.makedirs(f'{d}/5', exist_ok=True); open(f'{d}/5/HIDDEN.TXT', 'w').write('x')
    for p, text in ((f'/{LOCAL}/RO.TXT', b'do not touch\r\n'), (f'/{NET}/RONET.TXT', b'also not\r\n')):
        o = f.says(f'DELE {p}'), f.says(f'RNFR {p}'), f.says(f'RNTO {p}2'[:-4] + 'X'), refused(lambda: f.put(p, b'new'), '550')
        check(o[0][:3] == '550' and o[2][:3] == '550' and not o[3] and f.get(p) == text, f'{p} is read-only and stays so', str(o))
        check(next(x for x in f.ls(p[:2]) if x.endswith(p[3:])).startswith('-r--'), 'and LIST shows it')
    n = f.names(f'/{NET}'); check('5' not in n and 'RONET.TXT' in n and f.says(f'CWD /{NET}/5')[:3] == '550' and f.says(f'SIZE /{NET}/5/HIDDEN.TXT')[:3] == '550', 'the files of other users on tdfsd are not there', str(n)); f.quit(); time.sleep(0.5)
    url, data, tmp = f'ftp://127.0.0.1:{A.ether + 8}', os.urandom(300001), f'{RUN}/client.tmp'
    def run(*w): return subprocess.run(w, capture_output=True, timeout=120)
    open(tmp, 'wb').write(data)
    for extra in ([], ['--disable-epsv']):
        p = run('curl', '-sS', *extra, '-u', 'TEST:Secret1', '-T', tmp, f'{url}/{LOCAL}/CURL.DAT'); time.sleep(0.3)
        q = run('curl', '-sS', *extra, '-u', 'TEST:Secret1', f'{url}/{LOCAL}/CURL.DAT'); time.sleep(0.3)
        check(p.returncode == q.returncode == 0 and q.stdout == data, f'curl {" ".join(extra) or "with EPSV"} there and back', f'{p.stderr} {q.stderr}')
    p = run('curl', '-sS', '-u', 'TEST:Secret1', f'{url}/{LOCAL}/'); time.sleep(0.3); check(b'CURL.DAT' in p.stdout and p.returncode == 0, 'curl lists a directory', str(p))
    p = run('curl', '-sS', '--ftp-create-dirs', '-u', 'TEST:Secret1', '-T', tmp, f'{url}/{NET}/CU/RL/CURL.DAT'); time.sleep(0.3); check(p.returncode == 0, 'curl makes directories', str(p.stderr))
    p = run('curl', '-sS', '-u', 'TEST:Wrong', f'{url}/'); check(p.returncode == 67, 'curl: wrong password', str(p)); time.sleep(0.3)
    p = run('wget', '-q', '-O', tmp, '--user=TEST', '--password=Secret1', f'{url}/{LOCAL}/CURL.DAT'); time.sleep(0.3); check(p.returncode == 0 and open(tmp, 'rb').read() == data, 'wget', str(p.stderr))
    p = run('wget', '-q', '-r', '-nH', '-P', f'{RUN}/tree', '--user=TEST', '--password=Secret1', f'{url}/{NET}/CU/'); time.sleep(0.3)
    got = [x for r, _, n in os.walk(f'{RUN}/tree') for x in n if x == 'CURL.DAT' and open(f'{r}/{x}', 'rb').read() == data]
    check(got == ['CURL.DAT'], 'wget -r takes a whole directory', f'{p.returncode} {p.stderr[-300:]}')
    f = Ftp(); f.delete(f'/{LOCAL}/CURL.DAT'); f.delete(f'/{NET}/CU/RL/CURL.DAT'); f.rmd(f'/{NET}/CU/RL'); f.rmd(f'/{NET}/CU'); f.quit()

def ftp_together(cons, mac):
    say('--- ftp: two users, Telnet and ping at once')
    t = telnet('ftp', 3); f, g = Ftp(), Ftp('JO', 'PW', epsv=True); bad, rate = [], {}
    f.mkd(f'/{LOCAL}/ONE'); g.mkd(f'/{NET}/TWO'); f.cwd(f'/{LOCAL}/ONE'); g.cwd(f'/{NET}/TWO')
    for x, where in ((f, LOCAL), (g, NET)):                                 # one alone
        data = os.urandom(1 << 20); t0 = time.time(); x.put('SPEED.DAT', data); t1 = time.time(); ok = x.get('SPEED.DAT') == data; t2 = time.time()
        check(ok, f'1 MB on {where}: alone: in {1024 / (t1 - t0):.0f} KB/s, out {1024 / (t2 - t1):.0f} KB/s')
        t0 = time.time(); ms, x1 = peer.ping(mac, TELNET_IP, 100, 56, os.urandom); rate[where] = ms[-1] if ms else 0
    end = time.time() + 40
    def user(x, name):
        n = 0
        while time.time() < end:
            data = os.urandom(random.randrange(400000))
            try:
                x.put('SAME.DAT', data)
                if (e := differs(x.get('SAME.DAT'), data)): bad.append(f'{name}: {e}')
                if x.size('SAME.DAT') != len(data) or sorted(x.names()) != ['SAME.DAT', 'SPEED.DAT']: bad.append(f'{name}: {x.ls()}')
            except (ftplib.Error, OSError) as e: bad.append(f'{name}: {e!r}'); return
            n += 1
        rate[name] = n
    ts = [threading.Thread(target=user, args=j) for j in ((f, 'one'), (g, 'two'))]
    for x in ts: x.start()
    ms, lost, slow, logins = [], [], 0, 0
    while any(x.is_alive() for x in ts):
        m, x = peer.ping(mac, TELNET_IP, 20, 56, os.urandom); ms += m; lost += x
        t0 = time.time(); o = t.cmd(f'DIR {PROG}CONTAKE.386', 60); slow = max(slow, time.time() - t0)
        if '1 FILE' not in o: bad.append(f'DIR: {o[-100:]}')
        try: x, m = telnet('users'); x.close(); logins += 1                 # reads the file of users by its name
        except (Hang, OSError) as e: bad.append(f'login: {e}')
    for x in ts: x.join()
    check(not bad, f'{rate.get("one")} and {rate.get("two")} files of up to 400 KB, same name in two directories: all the same; {logins} Telnet logins meanwhile', '; '.join(bad[:5]))
    ms.sort(); check(not lost and ms, f'{len(ms)} pings, all answered', '; '.join(lost[:5]))
    if ms: say(f'     ping ms: median {ms[len(ms) // 2]:.1f} 99 % {ms[len(ms) * 99 // 100]:.1f} max {ms[-1]:.1f}; DIR over Telnet {slow:.1f} s at most')
    for x in (f, g):
        for n in x.names(): x.delete(n)
        d = x.pwd(); x.cwd('/'); x.rmd(d); x.quit()
    t.close(); check(wait_state(3, 'detached', 10), 'AP 3 is detached'); t, m = telnet('ftp'); t.send('R 3\r'); check('Given back' in t.menu(), 'and given back'); t.close()
    gets_back(cons[3], 'given back in Telnet')

def by_hand(mac, command):
    """A transfer from this script's own host: control and data connection, and
    a function that sends something and waits for an answer"""
    c = netpeer.TCP(peer, mac, TELNET_IP, port=21); c.connect()
    def ask(line, want, seconds=5):
        c.send(line); o, end = b'', time.time() + seconds
        while want not in o and time.time() < end and not c.closed: o += c.recv(0.2)
        if want not in o: raise Hang(f'{line!r}: {o!r}, {c.closed}')
        return o
    ask(b'USER JO\r\n', b'331'); ask(b'PASS PW\r\n', b'230'); o = ask(b'EPSV\r\n', b'|)')
    s = netpeer.TCP(peer, mac, TELNET_IP, port=int(re.search(rb'\|(\d+)\|', o)[1])); s.connect()
    ask(command.encode() + b'\r\n', b'150')
    return c, s, ask

def ftp_broken(cons, mac):
    say('--- ftp: aborted and lost transfers')
    old, big = os.urandom(3000), os.urandom(3 << 20)
    def clean(p, what):
        """The old file is there and nothing else is new"""
        time.sleep(1); f = Ftp()
        e = differs(f.get(p), old); n = [x for x in f.names(p[:2]) if x.startswith('$FTP$')]
        check(not e and not n, f'{what}: the old file on {p[1]}: is unchanged, no other is left', f'{e} {n}'); f.quit()
    def lost(x, s, how):
        if how == 'ABOR':
            x.sock.sendall(b'\xff\xf4\xff\xf2ABOR\r\n'); o = ''
            try: x.getresp()
            except ftplib.Error as e: o = str(e)
            check(o[:3] == '426' and x.getresp()[:3] == '226', 'ABOR: 426, then 226', o); s.close()
            check(x.says('NOOP')[:3] == '200', 'and the connection goes on'); x.quit()
        elif how == 'control reset': x.drop(); s.close()
        else: s.close(); x.close()                              # as when the client is killed
    for drive in (LOCAL, NET, CPM):
        p = f'/{drive}/KEEP.DAT'; f = Ftp(); f.put(p, old); f.put(f'/{drive}/BIG.DAT', big[:1 << 20]); f.quit()
        for how in ('ABOR', 'control reset', 'killed'):
            x = Ftp(); s = x.data(f'STOR {p}'); s.sendall(big[:200000]); time.sleep(0.3); lost(x, s, how); clean(p, f'STOR, {how}')
            x = Ftp(); s = x.data(f'RETR /{drive}/BIG.DAT'); s.recv(10000); lost(x, s, how)
        for how in ('data reset', 'gone without a word')[:1 + (drive == NET)]:       # QEMU's user network makes a normal end of a reset
            c, s, ask = by_hand(mac, f'STOR {p}')
            for i in range(20): s.send(big[i * 1000:i * 1000 + 1000]); s.recv(0.02)
            if how == 'data reset': s.reset(); o = ask(b'', b'426'); check(b'426' in o, 'a data connection that is reset: 426', repr(o)); ask(b'QUIT\r\n', b'221')
            else: s.vanish(); c.vanish(); time.sleep(130); x, y = Ftp(), Ftp(); x.quit(); y.quit(); check(True, 'a client that vanished: both places are free after 130 s')
            clean(p, f'STOR, {how}')
        f = Ftp(); check(f.get(f'/{drive}/BIG.DAT') == big[:1 << 20], 'the file that was read is still good')
        f.delete(f'/{drive}/BIG.DAT'); f.quit()
    say('--- ftp: clients that stop')
    g = Ftp(); g.put(f'/{LOCAL}/BIG.DAT', big[:1 << 20]); c, s, ask = by_hand(mac, f'RETR /{LOCAL}/BIG.DAT')
    got = s.recv(1); s.window = 0; s.segment(netpeer.ACK); t0 = time.time()      # alive, but it takes no more
    data = big[:500000]; g.put(f'/{LOCAL}/SECOND.DAT', data); ok = g.get(f'/{LOCAL}/SECOND.DAT') == data
    check(ok and 0 < len(got) < 1 << 20, f'one stops reading after {len(got)} bytes: the other sends and gets 500 KB in {time.time() - t0:.1f} s')
    m, x = peer.ping(mac, TELNET_IP, 50, 56, os.urandom); check(not x, 'and pings are answered', str(x[:3]))
    o = b''
    while b'426' not in o and time.time() < t0 + 90: s.recv(0.2); o += c.recv(0.2)
    check(b'426' in o and 55 < time.time() - t0 < 75, f'after {time.time() - t0:.0f} s it is given up', repr(o)); ask(b'QUIT\r\n', b'221'); c.vanish(); s.vanish()
    time.sleep(0.5); f = Ftp('JO', 'PW', timeout=90)      # longer than the 60 s of the server
    s = f.data(f'STOR /{LOCAL}/KEEP.DAT'); s.sendall(b'x' * 5000); t0 = time.time(); o = ''
    try: f.getresp()
    except (ftplib.Error, OSError) as e: o = str(e)
    check(o[:3] == '426' and 55 < time.time() - t0 < 75, f'one that sends no more too, after {time.time() - t0:.0f} s', o); s.close()
    check(g.get(f'/{LOCAL}/KEEP.DAT') == old, 'the old file is unchanged'); g.delete(f'/{LOCAL}/SECOND.DAT'); g.delete(f'/{LOCAL}/BIG.DAT'); f.quit(); g.quit()

def ftp_full(cons):
    say('--- ftp: full disks')
    big = os.urandom(12 << 20)
    for drive in (LOCAL, CPM):
        f = Ftp(); p = f'/{drive}/KEEP.DAT'; old = f.get(p); t0 = time.time(); o = ''
        try: f.put(p, big)
        except ftplib.Error as e: o = str(e)
        except OSError:
            try: f.getresp()
            except ftplib.Error as e: o = str(e)
        check(o[:3] == '452', f'{drive}: 452 when it is full, after {time.time() - t0:.0f} s', o); time.sleep(0.5)
        check(f.get(p) == old and not [n for n in f.names(f'/{drive}') if n.startswith('$FTP$')], 'the old file is there, the new one is not')
        f.put(p, big[:100000]); check(f.get(p) == big[:100000], 'and there is room again'); f.put(p, old); f.quit()

def ftp_in_use(cons):
    say('--- ftp: files that another AP has open')
    for drive in (NET, CPM, LOCAL):
        hold(cons[2], drive, 'H', 1); f = Ftp(); p = f'/{drive}/HR1_0.DAT'
        if drive == LOCAL:                                          # FAT drives have no locks
            check(f.size(p) == 1024 and len(f.get(p)) == 1024, 'a FAT drive has no locks: RETR gets the file')
        else:
            o = refused(lambda: f.put(p, b'new'), '550'), f.says(f'DELE {p}'), f.says(f'RNFR {p}'), f.says(f'RNTO /{drive}/HR1_X.DAT')
            check(not o[0] and o[1][:3] == o[3][:3] == '550', f'{drive}: STOR, DELE and RNTO are refused', str(o))
            check(f.size(p) == 1024 and len(f.get(p)) == 1024, 'RETR gets it: who holds it lets others read')
        cons[2].send(' '); cons[2].until(PROMPT.search, 60, 'end of HOLD386')
        check(f.size(p) == 1024 and len(f.get(p)) == 1024, 'then it can be read')
        s = f.data(f'RETR {p}'); s.close(); f.sock.settimeout(60)
        try: f.getresp()
        except ftplib.Error: pass
        f.delete(p); check(f.says(f'SIZE {p}')[:3] == '550', 'and deleted')
        cons[2].cmd(f'{drive}:'); cons[2].cmd(f'{PROG}HOLD386 D 1'); cons[2].cmd('A:'); f.quit()

def ftp_many(mac):
    say('--- ftp: many connections')
    f, bad = Ftp(), []; t0 = time.time(); data = os.urandom(500)
    for i in range(150):
        f.epsv = bool(i & 1)
        try:
            f.put(f'/{NET}/MANY.DAT', data)
            if f.get(f'/{NET}/MANY.DAT') != data: bad.append(str(i))
        except (ftplib.Error, OSError) as e: bad.append(f'{i}: {e!r}'); break
    check(not bad, f'300 small transfers in one login, {300 / (time.time() - t0):.0f} a second', '; '.join(bad[:3])); f.delete(f'/{NET}/MANY.DAT')
    for i in range(3):                      # the server closed first and still remembers the ports: may they be used again?
        x = netpeer.TCP(peer, mac, TELNET_IP, port=21); x.vanish(); x.me = 19999; peer.tcp[x.me] = x
        e = [x.connect(1.5) for _ in range(1 + (i > 0))][-1]
        if e == '': x.send(b'QUIT\r\n'); x.recv(3); x.segment(netpeer.FIN | netpeer.ACK); time.sleep(0.3)
        check(e == '' and x.closed == 'closed', f'connection {i + 1} from the same port of the client', e or x.closed); x.vanish()
    n = {}; xs = []
    for i in range(40):
        try: x = Ftp(None, timeout=3); xs.append(x); k = x.welcome[:3]
        except (ftplib.Error, OSError, EOFError) as e: k = str(e)[:3]
        n[k] = n.get(k, 0) + 1
    check(n.get('220') == 1 and n.get('421', 0) > 0, f'40 connections besides one login: {n}')
    check(f.says('NOOP')[:3] == '200' and f.names('/')[0] == 'A', 'the login goes on')
    t, m = telnet('ftpmany'); t.close(); check(True, 'and Telnet lets one in')
    for x in xs: x.close()
    for i in range(300): netpeer.TCP(peer, mac, TELNET_IP, port=21).segment(netpeer.SYN); time.sleep(0.002)
    check(f.says('NOOP')[:3] == '200' and f.get(f'/{LOCAL}/RO.TXT') == b'do not touch\r\n', '300 connections that are never completed: the login goes on'); f.quit()
    t0 = time.time(); x = None
    while x is None and time.time() < t0 + 90:
        try: x = Ftp(timeout=5)
        except (ftplib.Error, OSError, EOFError): time.sleep(1)
    check(x, f'and after {time.time() - t0:.0f} s a new one gets in'); x and x.quit()
    x = netpeer.TCP(peer, mac, TELNET_IP, port=21); x.connect(); x.recv(1); x.vanish()

def ftp_away():
    say('--- ftp: tdfsd stops in the middle of a file')
    f = Ftp(); data = os.urandom(1 << 20); f.put(f'/{NET}/AWAY.DAT', data); s = f.data(f'RETR /{NET}/AWAY.DAT'); got = s.recv(1000)
    procs[0].send_signal(signal.SIGSTOP); time.sleep(4); procs[0].send_signal(signal.SIGCONT); s.settimeout(60)
    try:
        while d := s.recv(65536): got += d
        s.close(); r = f.getresp()
    except (ftplib.Error, OSError) as e: r = str(e)
    check((got == data and r[:3] == '226') or (len(got) < len(data) and r[:3] in ('451', '426')), f'4 s without tdfsd: {len(got)} bytes, {r}')
    time.sleep(1); check(f.get(f'/{NET}/AWAY.DAT') == data, 'after that the file can be read'); f.delete(f'/{NET}/AWAY.DAT'); f.quit()

def test_ftp(cons):
    a, port = cons[1], A.ether + 9
    say('--- ftp: TCPIP.386 on AP1')
    head = f'ADDRESS {TELNET_IP}\r\nMASK 255.255.255.0\r\n'
    def cfg(name, more): open(f'{host(NET)}/{name}', 'w', newline='').write(head + more)
    for n, bad in enumerate(('FTP 80', 'FTP 65535', 'FTP X', 'FTP 50021 1.2.3', 'FTP 50021 1.2.3.4 5', 'FTP 1.2.3.4')):
        cfg(f'FTPB{n}.CFG', bad + '\r\n'); o = a.cmd(f'{PROG}TCPIP {NET}:FTPB{n}.CFG'); check('line 3: expected FTP, or like' in o, f'"{bad}" is refused', o[-200:])
    for n, bad in enumerate(('TIMEZONE', 'TIMEZONE EST', 'TIMEZONE -13', 'TIMEZONE 15', 'TIMEZONE 5:60', 'TIMEZONE -5 UK', 'TIMEZONE -5 US 1')):
        cfg(f'FTPZ{n}.CFG', bad + '\r\n'); o = a.cmd(f'{PROG}TCPIP {NET}:FTPZ{n}.CFG'); check('line 3: expected hours from UTC' in o, f'"{bad}" is refused', o[-200:])
    peer.arp_for = '192.168.0.10'
    o = a.start(f'{PROG}TCPIP', 'ready'); check('FTP' not in o and 'time zone' not in o, 'with the TCPIP.CFG as shipped FTP is off', o[-300:]); mac = peer.who_has(TELNET_IP)[0]
    check([netpeer.TCP(peer, mac, TELNET_IP, port=p).connect() for p in (21, 50021)] == ['refused'] * 2, 'its ports are closed')
    a.send('Q'); a.until(PROMPT.search, 60, 'end of TCPIP.386')
    if os.path.exists(f'{host(NET)}/USERS.TXT'): os.unlink(f'{host(NET)}/USERS.TXT')             # from the test telnet
    cfg('FTP.CFG', f'TELNET 2 3\r\nFTP {port} 127.0.0.1\r\nUSERS {NET}:USERS.TXT\r\n'); start = f'{PROG}TCPIP {NET}:FTP.CFG'
    o = a.start(start, 'ready'); check('FTP is OFF' in o and netpeer.TCP(peer, mac, TELNET_IP, port=21).connect() == 'refused', 'without a file of users FTP is off', o[-300:])
    a.send('Q'); a.until(PROMPT.search, 60, 'end of TCPIP.386')
    users(('Test,Secret1,0P,A:,DIR', 'JO,PW,5', 'OPEN,,0', 'LOCKED,PW,99'))
    cfg('FTPONLY.CFG', f'ftp\r\nUSERS {NET}:USERS.TXT\r\n'); o = a.start(f'{PROG}TCPIP {NET}:FTPONLY.CFG', 'ready')
    check('data on ports 50021 and 50022' in o and [netpeer.TCP(peer, mac, TELNET_IP, port=p).connect() for p in (21, 23)] == ['', 'refused'], 'FTP works without Telnet, with ports of its own', o[-300:])
    time.sleep(1); c = netpeer.TCP(peer, mac, TELNET_IP, port=21); c.connect(); c.send(b'USER JO\r\nPASS PW\r\nPASV\r\n'); o = c.recv(2)
    check(b'(192,168,0,36,195,101)' in o or b'(192,168,0,36,195,102)' in o, 'PASV gives its own address if the FTP line has none', repr(o)); c.reset()
    a.send('Q'); a.until(PROMPT.search, 60, 'end of TCPIP.386')
    o = a.start(start, 'ready'); check(f'FTP on port 21 for the users in {NET}:USERS.TXT, data on ports {port} and {port + 1}\n' in o, 'FTP is on', o[-300:])

    ftp_logins(cons, a, start); ftp_commands(mac)
    for drive in (LOCAL, NET, CPM): ftp_files(cons, drive)
    ftp_special(); ftp_together(cons, mac); ftp_broken(cons, mac); ftp_in_use(cons); ftp_many(mac); ftp_full(cons); ftp_away()

    say('--- ftp: the other APs work too, 5 minutes without a command')
    f = Ftp(); t0 = time.time(); g = Ftp('JO', 'PW'); bad, n = [], 0
    ts = parallel([(c, lambda c: (stres(c, LOCAL), stres(c, NET), copies(c, 'FT'))) for c in cons[2:]])
    while time.time() < t0 + 240 or any(t.is_alive() for t in ts):
        data = os.urandom(200000); p = f'/{(LOCAL, NET, CPM)[n % 3]}/LOAD.DAT'; n += 1
        try:
            g.put(p, data)
            if (e := differs(g.get(p), data)): bad.append(f'{p}: {e}')
            g.delete(p)
        except (ftplib.Error, OSError) as e: bad.append(f'{p}: {e!r}'); break
    join(ts); check(not bad, f'{n} files there and back meanwhile', '; '.join(bad[:4])); g.quit()
    try: f.sock.settimeout(max(5, t0 + 315 - time.time())); o = f.getresp()
    except (ftplib.Error, OSError, EOFError) as e: o = str(e)
    check(o[:3] == '421', 'a login without commands is closed', o)

    say('--- ftp: the end')
    out = ''
    while d := a.read(0.5): out += d
    check(re.search(r'FTP: TEST logged on from 192\.168\.0\.\d+\n', out) and re.search(r'FTP: no login from 192\.168\.0\.\d+, 3 wrong\n', out), 'the console shows logins and failed ones', out[-500:])
    check(not re.search(r'[^\n -~]', out) and not re.search('(?i:secret|nobody|anonym)', out), 'and nothing that was typed', out[-500:])
    a.send('S'); o = a.until(lambda x: 'failed transfers' in x, 30, 'counts'); say('     ' + ' / '.join(l[7:] for l in o.split('\n') if l.startswith('TCPIP:')))
    f = Ftp(); s = f.data(f'STOR /{LOCAL}/KEEP.DAT'); s.sendall(b'x' * 50000); time.sleep(0.5); a.send('Q'); o = ''
    try:
        f.sock.settimeout(20)
        while True: o += f.getline()
    except (ftplib.Error, OSError, EOFError): pass
    a.until(PROMPT.search, 60, 'end of TCPIP.386'); check('421' in o, 'Q in the middle of a STOR: the client is told', o); s.close()
    a.start(start, 'ready'); f = Ftp(); check(len(f.get(f'/{LOCAL}/KEEP.DAT')) == 3000 and '$FTP$0.NEW' not in f.names(f'/{LOCAL}'), 'the old file is unchanged, no other is left')
    s = f.data(f'STOR /{LOCAL}/KEEP.DAT'); s.sendall(b'x' * 50000); time.sleep(0.5); a.send('\x13\x03'); a.until(PROMPT.search, 120, 'the prompt after ^S ^C'); s.close(); f.close()
    a.start(start, 'ready'); f = Ftp(); check(len(f.get(f'/{LOCAL}/KEEP.DAT')) == 3000, 'after ^S ^C in the middle of a STOR too'); say(f'     left: {[n for n in f.names(f"/{LOCAL}") if n[0] == "$"]}')
    f.put(f'/{LOCAL}/KEEP.DAT', b'new'); check(f.get(f'/{LOCAL}/KEEP.DAT') == b'new' and '$FTP$0.NEW' not in f.names(f'/{LOCAL}'), 'the next STOR takes away what was left')
    for d in (LOCAL, NET, CPM): f.delete(f'/{d}/KEEP.DAT')
    f.quit(); time.sleep(1); a.send('Q'); a.until(PROMPT.search, 60, 'end of TCPIP.386')

# ---- random --------------------------------------------------------------------
# TCPIPS.386: its CPU check, its random numbers, its host key. The machine is started
# again and again, and in between we look at its disk.
KEY, SED, TMP = 'TCPIPS.KEY', 'TCPIPS.SED', 'TCPIPS.$$$'
SETUP = f'ADDRESS {TELNET_IP}\r\nMASK 255.255.255.0\r\n'
FILES = f'SEED {LOCAL}:{SED}\r\nHOSTKEY {LOCAL}:{KEY}\r\n'
READY, PRINT = 'random numbers ready after', re.compile(r'host key 256 (SHA256:\S+) \(ED25519\)')

def disk(tool, *args, ok=True):
    at = f'{RUN}/disk.img@@1048576'
    p = subprocess.run([tool, '-i', at, *args], capture_output=True)
    if ok and p.returncode: raise Hang(f'{tool} {args}: {p.stderr[-200:]!r}')
    return p.stdout if p.returncode == 0 else None

def put(name, data):
    open(f'{RUN}/put', 'wb').write(data)
    disk('mattrib', '-r', f'::/{name}', ok=False); disk('mcopy', '-o', f'{RUN}/put', f'::/{name}')
def get(name): return disk('mtype', f'::/{name}', ok=False)
def remove(*names):
    for n in names: disk('mattrib', '-r', f'::/{n}', ok=False); disk('mdel', f'::/{n}', ok=False)
def disk_free(): return int(re.sub(r'\D', '', disk('mdir', '::/').decode().strip().split('\n')[-1]))

def random_image(image):
    subprocess.run(['mcopy', '-o', '-i', f'{image}@@1048576', f'{A.tcpip}/build/test/TCPIPS.386', '::/TESTS.386'], check=True)

def power_off(cons):
    """As if the power failed: QEMU gets no chance to do anything more"""
    for c in cons: c.sock.close()
    procs[1].kill(); procs[1].wait()

def keygen(*args):
    p = subprocess.run(['ssh-keygen', *args], stdin=subprocess.DEVNULL, capture_output=True, text=True)
    return p.stdout.strip() if p.returncode == 0 else f'ssh-keygen: {p.stderr.strip()}'

def key_file(data):
    p = f'{RUN}/key'
    if os.path.exists(p): os.unlink(p)
    os.close(os.open(p, os.O_CREAT, 0o600)); open(p, 'wb').write(data)
    return p

def new_key(*args):
    for f in ('new', 'new.pub'):
        if os.path.exists(f'{RUN}/{f}'): os.unlink(f'{RUN}/{f}')
    keygen('-q', '-C', 'made elsewhere', '-f', f'{RUN}/new', *args)
    return open(f'{RUN}/new', 'rb').read()

class Secure:
    """TCPIPS.386 on AP 1, or with test the build with the hooks"""
    def __init__(self, a, config=FILES, test=''):
        self.a = a
        open(f'{host(NET)}/R.CFG', 'w', newline='').write(SETUP + config + test)
        self.out = a.start(f'{PROG}{"TESTS" if test else "TCPIPS"} {NET}:R.CFG', 'TCPIP: ready')
    def until(self, word, timeout=60):
        if word not in self.out: self.out += self.a.until(lambda b: word in b or PROMPT.search(b), timeout, word)
        return word in self.out
    def key(self):
        """Its fingerprint"""
        self.until('host key 256')
        m = PRINT.search(self.out)
        return m[1] if m else ''
    def s(self):
        self.a.send('S')
        return self.a.until(lambda b: 'TCPIPS: host key' in b, 30, 'counts')
    def q(self):
        self.a.send('Q'); self.out += self.a.until(PROMPT.search, 60, 'the end of TCPIPS.386')

def seed_number(data): return struct.unpack('<I', data[12:16])[0] if data and len(data) == 128 else None
def seed_good(data): return data is not None and len(data) == 128 and data[:12] == b'TCPIPS-SEED\0' and hashlib.sha256(data[:96]).digest() == data[96:]

def random_cpus(image, cons):
    say('--- random: CPUs')
    a = cons[1]
    for word, why in (('CPU386', 'is a 386'), ('CPU486', 'has no CPUID'), ('NOTSC', 'has no time stamp counter')):
        o = a.cmd(f'{PROG}TESTS {NET}:NOTHERE.CFG {word}')
        check(f'this CPU {why}' in o and 'use TCPIP.386' in o and 'NOTHERE' not in o.split('\n', 1)[1], f'a CPU that {why}: it says so and ends', o[-300:])
    o = a.cmd(f'{PROG}WOLFTEST', 900)
    check('WOLFTEST: 0 failed' in o and o.count('WOLFTEST ok') == 11, "wolfSSL's own tests", o[-600:])
    for cpu, want in (('pentium', 'RDSEED no, RDRAND no'), ('pentium,-tsc', None), ('qemu64', 'RDSEED no, RDRAND no'), ('max', 'RDSEED yes, RDRAND yes'), ('max,-rdseed', 'RDSEED no, RDRAND yes')):
        power_off(cons); cons = power_on(image, CPU=cpu); a = cons[1]
        if want is None:
            o = a.cmd(f'{PROG}TCPIPS {NET}:NOTHERE.CFG'); check('has no time stamp counter' in o and 'use TCPIP.386' in o, f'{cpu}: it says so and ends', o[-300:]); continue
        p = Secure(a, ''); ready = p.until(READY); o = p.s(); p.q(); say('     ' + next((l for l in o.split('\n') if 'CPU' in l), ''))
        hw = re.search(r'events (\d+) bits, seed file 0, CPU (\d+)', p.out)
        check(ready and want in o and hw and int(hw[1]) >= 64 and (int(hw[2]) == 192) == ('yes' in want), f'{cpu}: {want}, random numbers ready', p.out[-300:] + o)
        if cpu != 'max': continue
        for how, bad in (('ONES', True), ('ZEROS', True), ('REPEAT', True), ('NONE', False)):
            p = Secure(a, '', f'TEST HARDWARE {how}\r\n'); ready = p.until(READY); o = p.s(); p.q()
            check(ready and 'seed file 0, CPU 0' in p.out and ('BAD VALUES' in o) == bad, f'RDSEED and RDRAND that give {how}: not counted, ready all the same', p.out[-300:] + o)
        p = Secure(a, '', 'TEST CLOCK FIXED\r\nTEST HARDWARE REAL\r\n'); time.sleep(20); o = p.s()
        check('NOT READY: events 0 of 64 bits' in o and READY not in p.out + o, 'a good CPU but events without any change: never ready', o)
        check(peer.who_has(TELNET_IP) and peer.ping(peer.who_has(TELNET_IP)[0], TELNET_IP, 3, 56, os.urandom), 'and the network works', ''); p.q()
    power_off(cons)

def random_files(image):
    say('--- random: the first start, and the next ones')
    remove(KEY, SED, TMP); cons = power_on(image); a = cons[1]
    p = Secure(a); f1 = p.key(); o = p.s(); say('     ' + ' / '.join(l[8:] for l in o.split('\n') if l.startswith('TCPIPS:')))
    check('no seed file' in p.out and f'no host key {LOCAL}:{KEY} yet' in p.out and 'made a new host key' in p.out and 'SSH' not in p.out.replace('OPENSSH', ''), 'no seed and no key: both are made', p.out)
    check(p.out.index('no host key') < p.out.index(READY) < p.out.index('made a new'), 'the key only after the random numbers are ready')
    check(f1 and PRINT.search(o)[1] == f1 and 'seed file written' in o, 'S shows the same fingerprint', o)
    p.q(); check(p.out.count('NOT SAFE') == 0, 'it is not the test build')
    p = Secure(a); check(p.key() == f1 and 'made a new' not in p.out, 'the next start has the same key', p.out)
    check(p.until(READY) and 'seed file 192' in p.out, 'and counts the seed file', p.out)
    power_off(cons)
    k, s1 = get(KEY), get(SED)
    check(keygen('-lf', key_file(k)).split()[:2] == ['256', f1], 'ssh-keygen sees the same fingerprint', keygen('-lf', key_file(k)))
    pub = keygen('-yf', key_file(k)); check(pub.startswith('ssh-ed25519 '), 'and makes the public key from the private one', pub)
    open(f'{RUN}/msg', 'w').write('x'); [os.unlink(f'{RUN}/msg.sig') for _ in (1,) if os.path.exists(f'{RUN}/msg.sig')]
    keygen('-Y', 'sign', '-n', 'file', '-f', f'{RUN}/key', f'{RUN}/msg')
    sig = f'{RUN}/msg.sig'; v = subprocess.run(['ssh-keygen', '-Y', 'check-novalidate', '-n', 'file', '-s', sig], stdin=open(f'{RUN}/msg'), capture_output=True, text=True)
    check(v.returncode == 0 and f1 in v.stdout, 'a signature of OpenSSH with it is good', v.stdout + v.stderr)
    check(seed_good(s1), 'the seed file is as it should be', repr(s1))
    cons = power_on(image); a = cons[1]; p = Secure(a); check(p.key() == f1, 'the same key after the power failed', p.out); p.until(READY); p.q(); power_off(cons)
    s2 = get(SED); check(seed_good(s2) and seed_number(s2) == seed_number(s1) + 3 and s1[16:80] != s2[16:80], 'the seed was replaced at the start, when ready and at the end', f'{seed_number(s1)} {seed_number(s2)}')
    check(get(TMP) is None and get(KEY) == k, 'the key file is as it was')

    say('--- random: FTP and the two files')
    cons = power_on(image); a = cons[1]; users(('Test,Secret1,0P,A:,DIR',))
    p = Secure(a, FILES + f'FTP {A.ether + 9} 127.0.0.1\r\nUSERS {NET}:USERS.TXT\r\n'); p.key(); peer.arp_for = '192.168.0.10'
    f = Ftp(); names = f.names(f'/{LOCAL}'); check('TCPIPS.386' in names and not {KEY, SED, TMP} & set(names), 'FTP does not list them', str(names)); bad = []
    for n in (KEY, SED, TMP, KEY.lower()):
        path = f'/{LOCAL}/{n}'
        for what, fn in (('RETR', lambda: f.get(path)), ('STOR', lambda: f.put(path, b'x')), ('DELE', lambda: f.delete(path)), ('SIZE', lambda: f.sendcmd(f'SIZE {path}')),
                         ('RNFR', lambda: f.rename(path, f'/{LOCAL}/X.X')), ('MDTM', lambda: f.sendcmd(f'MDTM {path}')), ('MKD', lambda: f.mkd(path)), ('dots', lambda: f.get(f'/{LOCAL}/../{LOCAL}/./{n}'))):
            if (e := refused(fn, '550', '553', '450', '501', '500', '502')): bad.append(f'{what} {n}: {e}')
        f.put(f'/{LOCAL}/Y.Y', b'x')
        if (e := refused(lambda: f.rename(f'/{LOCAL}/Y.Y', path), '550', '553')): bad.append(f'RNTO {n}: {e}')
        f.delete(f'/{LOCAL}/Y.Y')
    check(not bad, 'and refuses to read, write, delete and rename them', '; '.join(bad))
    f.put(f'/{NET}/{KEY}', b'x'); check(f.get(f'/{NET}/{KEY}') == b'x', 'a file with that name on another drive is only a file'); f.delete(f'/{NET}/{KEY}')
    f.quit(); time.sleep(1); p.q()
    check(all(n in a.cmd(f'DIR {LOCAL}:TCPIPS.*') for n in ('KEY', 'SED')), 'DIR on a console shows them')
    say('--- random: other places')
    for drive in (NET, CPM):
        p = Secure(a, f'SEED {drive}:{SED}\r\nHOSTKEY {drive}:{KEY}\r\n'); p.until(READY); time.sleep(2); o = p.s(); p.q()
        check(o.count('ERROR') == 1 and 'not on a FAT drive' in p.out and 'seed file 0' in p.out and not PRINT.search(p.out + o), f'{drive}: is not a FAT drive: no key, no seed', p.out + o)
        check(not a.listed(drive, KEY) and not a.listed(drive, SED), f'nothing is written to {drive}:')
    p = Secure(a, ''); p.until(READY); o = p.s(); p.q(); check('no HOSTKEY line' in o and 'seed file none' in o, 'without the lines there is neither', o)
    for bad in ('SEED', 'SEED TCPIPS.SED', 'SEED A:', 'SEED A:X/Y', 'SEED A:*.SED', 'HOSTKEY A:X.$$$', 'SEED A:X.X Y', 'HOSTKEY A:X.X\r\nHOSTKEY A:X.Y', 'HOSTKEY A:X.X\r\nSEED A:X.X', 'TEST HARDWARE ONES', 'TEST CLOCK FIXED'):
        open(f'{host(NET)}/RB.CFG', 'w', newline='').write(SETUP + bad + '\r\n'); o = a.cmd(f'{PROG}TCPIPS {NET}:RB.CFG'); check(' line ' in o and 'expected' in o or 'must be two' in o, f'{bad!r} is refused', o[-200:])
    power_off(cons)
    return k, f1

def random_damage(image, k, f1):
    say('--- random: a key from elsewhere, and keys that are no good')
    text = k.decode(); body = ''.join(text.split('\n')[1:-2]); raw = base64.b64decode(body)
    def wrap(b): e = base64.b64encode(b).decode(); return ('-----BEGIN OPENSSH PRIVATE KEY-----\n' + '\n'.join(e[i:i+70] for i in range(0, len(e), 70)) + '\n-----END OPENSSH PRIVATE KEY-----\n').encode()
    def flip(at): b = bytearray(raw); b[at] ^= 1; return wrap(bytes(b))
    other = new_key('-t', 'ed25519', '-N', ''); f2 = keygen('-lf', f'{RUN}/new').split()[1]
    priv = raw.index(raw[62:94], 94)                   # the public half again, in the private part
    cases = [('one bit of the private half', flip(priv + 32 + 4 + 5)), ('one bit of the first public half', flip(70)), ('one bit of the second', flip(priv + 3)), ('one bit of the last', flip(priv + 32 + 4 + 32 + 3)),
             ('one bit of the check number', flip(99)), ('the file cut in half', k[:len(k) // 2]), ('without its last line', k[:k.index(b'-----END')]), ('an empty file', b''), ('zeros', bytes(400)),
             ('more after it', k + b'more'), ('a file of 3000 bytes', k + b'\n' * 2600), ('a passphrase', new_key('-t', 'ed25519', '-N', 'secret')), ('an ECDSA key', new_key('-t', 'ecdsa', '-N', '')), ('an RSA key', new_key('-t', 'rsa', '-b', '2048', '-N', ''))]
    for i, (_, data) in enumerate(cases): put(f'BAD{i}.KEY', data)
    put('OTHER.KEY', other); put('OTHERCR.KEY'[:7] + '.KEY', other.replace(b'\n', b'\r\n')); put('RO.KEY', k); disk('mattrib', '+r', '::/RO.KEY')
    cons = power_on(image); a = cons[1]
    for n, want in (('OTHER', f2), ('OTHERCR', f2), ('RO', f1)):
        p = Secure(a, f'HOSTKEY {LOCAL}:{n}.KEY\r\n'); f = p.key(); p.q(); check(f == want and 'made a new' not in p.out, {'OTHER': 'a key that ssh-keygen made is used', 'OTHERCR': 'also with CR LF', 'RO': 'a read-only key too'}[n], p.out)
    for i, (what, _) in enumerate(cases):
        p = Secure(a, f'HOSTKEY {LOCAL}:BAD{i}.KEY\r\n'); p.until(READY); time.sleep(0.5); o = p.s(); p.q()
        why = {'a passphrase': 'passphrase', 'an ECDSA key': 'not an Ed25519', 'an RSA key': 'Ed25519|too long', 'a file of 3000 bytes': 'too long'}.get(what, 'damaged')
        check(re.search(why, p.out) and 'ERROR' in o and 'made a new' not in p.out and not PRINT.search(p.out + o), f'{what}: an error, no new key', p.out + o)
    power_off(cons)
    check(all(get(f'BAD{i}.KEY') == d for i, (_, d) in enumerate(cases)) and get('OTHER.KEY') == other, 'none of these files was changed')
    remove(*[f'BAD{i}.KEY' for i in range(len(cases))], 'OTHER.KEY', 'OTHERCR.KEY', 'RO.KEY')

    say('--- random: seeds that are no good')
    good = get(SED); bit = bytearray(good); bit[40] ^= 1
    for what, data, why in (('one bit is wrong', bytes(bit), 'damaged'), ('it is short', good[:100], 'damaged'), ('it is long', good * 3, 'not a seed'), ('it is something else', b'KEEP ME!' * 16, 'not a seed'), ('it is something else, and short', b'KEEP', 'not a seed'), ('it is empty', b'', 'no seed file'), ('it is read-only', good, 'does not count')):
        put(SED, data)
        if 'read-only' in what: disk('mattrib', '+r', f'::/{SED}')
        cons = power_on(image); p = Secure(cons[1]); ok = p.until(READY) and why in p.out and 'seed file 0' in p.out; f = p.key(); o = p.s(); p.q(); power_off(cons); s = get(SED)
        if 'read-only' in what: check(ok and s == good and 'NOT WRITTEN' in o, f'{what}: does not count, is not changed, and it says so', p.out + o); remove(SED)
        elif why == 'not a seed': check(ok and s == data and 'NOT WRITTEN' in o, f'{what}: does not count and is not changed', p.out + o); remove(SED)
        else: check(ok and f == f1 and seed_good(s) and s[16:80] != good[16:80], f'{what}: does not count, and a new one is written', p.out + repr(s))

def random_crash(image):
    say('--- random: a full disk, and the power fails in the middle')
    remove(KEY, SED, TMP); n = disk_free(); open(f'{RUN}/fill', 'wb').truncate(n); disk('mcopy', f'{RUN}/fill', '::/FILL.DAT'); os.unlink(f'{RUN}/fill')
    cons = power_on(image); p = Secure(cons[1]); ready = p.until(READY); time.sleep(3); o = p.s(); p.q()
    check(ready and 'cannot write the host key' in p.out + o and 'cannot write the seed file' in p.out + o and 'ERROR' in o and not PRINT.search(p.out + o), 'a full disk: ready, but no key and no seed, and it says so', p.out + o)
    power_off(cons); left = [n for n in (KEY, SED, TMP) if get(n)]; check(not left, 'nothing of them is on the disk', str(left)); remove('FILL.DAT', KEY, SED, TMP)
    key = f'HOSTKEY {LOCAL}:{KEY}\r\n'; seed = f'SEED {LOCAL}:{SED}\r\n'
    for point in ('half', 'temporary'):
        cons = power_on(image); p = Secure(cons[1], key, f'TEST STOP {point}\r\n'); stopped = p.until(f'TEST: stopped at {point}'); power_off(cons)
        check(stopped and get(KEY) is None, f'the power fails while the key is written ({point}): there is no key file', p.out)
        # A file that was being written has clusters that its directory entry does not name
        # yet. Nothing else may be wrong, and we free them for the check at the end.
        o = fat_repair(); check(not o or (point == 'half' and re.fullmatch(r'Reclaimed 1 unused cluster .*', o)), 'the FAT drive has at most one lost cluster from it', o)
        cons = power_on(image); p = Secure(cons[1], key); f = p.key(); p.q(); power_off(cons)
        check(f and 'made a new' in p.out and keygen('-lf', key_file(get(KEY))).split()[1:2] == [f] and get(TMP) is None, 'the next start makes one and leaves no temporary file', p.out); remove(KEY)
    cons = power_on(image); p = Secure(cons[1], seed); p.until(READY); p.q(); power_off(cons); s0 = get(SED)
    for point in ('half', 'seed'):
        cons = power_on(image); p = Secure2(cons[1], seed, point); power_off(cons); s = get(SED)
        check(seed_good(s) and s[16:80] != s0[16:80], f'the power fails at the start ({point}): the old seed is gone, and nothing of it was used', repr(s)); s0 = s
        cons = power_on(image); p = Secure(cons[1], seed); p.until(READY); p.q(); power_off(cons); check('seed file 192' in p.out, 'the next start has a good one', p.out); s0 = get(SED)

def Secure2(a, config, point):
    """A test build that stops before it is ready"""
    open(f'{host(NET)}/R.CFG', 'w', newline='').write(SETUP + config + f'TEST STOP {point}\r\n')
    return a.start(f'{PROG}TESTS {NET}:R.CFG', f'TEST: stopped at {point}')

def random_snapshot(image):
    say('--- random: a disk that forgets')
    remove(KEY, TMP); before = get(SED); seen = []
    for i in range(3):
        cons = power_on(image, SNAPSHOT='on'); p = Secure(cons[1]); f = p.key(); p.q(); power_off(cons)
        m = re.search(r'events (\d+) bits, seed file (\d+)', p.out); seen.append((f, m and int(m[1]), m and int(m[2])))
    say(f'     {seen}')
    check(get(SED) == before and all(s[2] == 192 and s[1] >= 64 for s in seen), 'three starts with the same seed: it cannot be seen, but each has events of its own', str(seen))
    check(len({s[0] for s in seen}) == 3 and seen[0][0], 'and each makes another key')

def test_random(cons):
    image = f'{RUN}/disk.img'
    for f in ('ssh-keygen', 'mtype'):
        if not shutil.which(f): raise SystemExit(f'the test random needs {f}')
    random_cpus(image, cons)
    k, f1 = random_files(image); random_damage(image, k, f1); random_crash(image); random_snapshot(image)

# ---- ssh -----------------------------------------------------------------------
# The SSH server of TCPIPS.386 with the clients of others: OpenSSH, and PuTTY's plink and
# Dropbear's dbclient if they are there. The host key is one that ssh-keygen made, so
# every connection also checks that the server has the key it should have.
SSHKEY = 'SSHTEST.KEY'
PLINK, DBCLIENT = os.environ.get('PLINK') or shutil.which('plink'), os.environ.get('DBCLIENT') or shutil.which('dbclient')

def ssh_image(image):
    global ssh_pub, ssh_print
    key = new_key('-t', 'ed25519', '-N', '')
    ssh_pub = ' '.join(open(f'{RUN}/new.pub').read().split()[:2]); ssh_print = keygen('-lf', f'{RUN}/new').split()[1]
    open(f'{RUN}/sshkey', 'wb').write(key)
    subprocess.run(['mcopy', '-o', '-i', f'{image}@@1048576', f'{RUN}/sshkey', f'::/{SSHKEY}'], check=True)
    open(f'{RUN}/known', 'w').write(f'[127.0.0.1]:{A.ether + 11} {ssh_pub}\n')
    open(f'{RUN}/askpass', 'w').write('#!/bin/sh\necho x >> "$SSHTEST_ASKED"\nprintf "%s\\n" "$SSHTEST_PASSWORD"\n'); os.chmod(f'{RUN}/askpass', 0o700)

def ssh_args(user='TEST', *more, tty='-tt'):
    # ssh takes the first of two values, so more comes first
    return ['ssh', '-F', 'none', *more, '-p', str(A.ether + 11), '-l', user, *([tty] if tty else []), '-e', 'none', '-o', f'UserKnownHostsFile={RUN}/known', '-o', 'GlobalKnownHostsFile=none',
            '-o', 'StrictHostKeyChecking=yes', '-o', 'IdentityFile=none', '-o', 'IdentityAgent=none', '-o', 'UpdateHostKeys=no', '-o', 'ConnectTimeout=60', '127.0.0.1']

def ssh_env(password, name='x'):
    asked = f'{RUN}/asked-{name}'
    if os.path.exists(asked): os.unlink(asked)
    return dict(os.environ, SSH_ASKPASS=f'{RUN}/askpass', SSH_ASKPASS_REQUIRE='force', SSHTEST_PASSWORD=password, SSHTEST_ASKED=asked, DROPBEAR_PASSWORD=password, HOME=RUN, TERM='vt100')

class Ssh(Telnet):
    """A client on a terminal of its own. client: ssh, plink or dbclient"""
    def __init__(self, name, user='TEST', password='Secret1', *more, client='ssh'):
        self.name, self.k, self.how, self.raw, self.heard, self.left = name, name, None, b'', b'', b''
        self.log = open(f'{RUN}/ssh-{name}.log', 'a'); self.errors = f'{RUN}/ssh-{name}.err'
        port = str(A.ether + 11)
        args = {'ssh': lambda: ssh_args(user, *more), 'plink': lambda: [PLINK, '-ssh', '-batch', '-t', '-P', port, '-l', user, '-pw', password, '-hostkey', ssh_print, *more, '127.0.0.1'],
                'dbclient': lambda: [DBCLIENT, '-y', '-y', '-t', '-p', port, '-l', user, *more, '127.0.0.1']}[client]()
        self.fd, tty = pty.openpty()
        self.p = subprocess.Popen(args, stdin=tty, stdout=tty, stderr=open(self.errors, 'w'), env=ssh_env(password, name), start_new_session=True)
        os.close(tty); clients.append(self.p)

    def recv(self, wait):
        if not select.select([self.fd], [], [], wait)[0]: return b''
        try: return os.read(self.fd, 65536) or None
        except OSError: return None

    def write(self, data):
        while data: n = os.write(self.fd, data[:512]); data = data[n:]
    def send(self, text): self.write(text.encode('latin1'))

    def read(self, wait):
        d = self.recv(wait)
        if d is None: raise Hang(f'{self.name}: connection closed: {self.error()}')
        self.raw += d
        text = d.decode('latin1').replace('\r', '').replace('\0', '')
        self.log.write(text); self.log.flush()
        return text

    def error(self): return open(self.errors).read()[-300:]
    def status(self, seconds=20):
        try: return self.p.wait(seconds)
        except subprocess.TimeoutExpired: return None

    def close(self):
        """Without a word, as when its machine stops: the kernel closes the connection"""
        if self.p.poll() is None: self.p.kill()
        self.p.wait(); os.close(self.fd)

clients = []

def ssh_clients_here():
    for f in ('ssh', 'ssh-keygen', 'ssh-keyscan'):
        if not shutil.which(f): raise SystemExit(f'this test needs {f}')
    return ['ssh'] + ['plink'] * bool(PLINK) + ['dbclient'] * bool(DBCLIENT)

def ssh(name, k=None, user='TEST', password='Secret1', *more, client='ssh'):
    """As telnet(): the session, with its menu if no AP is asked for"""
    t = Ssh(name, user, password, *more, client=client); m = t.menu()
    if k:
        e = t.join(k)
        if e: raise Hang(f'{name}: AP {k}: {e!r}')
        t.send('\r'); t.until(PROMPT.search, 30, f'the prompt of AP {k}')
    return t if k else (t, m)

class Relay:
    """A port here that leads to port 22 over a netpeer.TCP, so that this script can lose or
    change what a client sends. flip: this byte of the client gets another bit."""
    def __init__(self, tcp, flip=None):
        self.tcp, self.flip, self.sent, self.data, self.up = tcp, flip, 0, b'', True
        self.s = socket.create_server(('127.0.0.1', 0)); self.port = self.s.getsockname()[1]
        threading.Thread(target=self.run, daemon=True).start()
    def run(self):
        c, _ = self.s.accept(); self.s.close(); e = self.tcp.connect()
        while self.up and not e and not self.tcp.closed:
            d = self.tcp.recv(0.01)
            try:
                if d: c.sendall(d)
                if select.select([c], [], [], 0)[0]:
                    d = bytearray(c.recv(1400))
                    if not d: self.tcp.reset(); break
                    if self.flip is not None and self.sent <= self.flip < self.sent + len(d): d[self.flip - self.sent] ^= 1 << self.flip % 8
                    self.sent += len(d); self.data += d; self.tcp.send(bytes(d))
            except OSError: self.tcp.reset(); break
        c.close()
    def args(self): return ('-p', str(self.port), '-o', f'HostKeyAlias=[127.0.0.1]:{A.ether + 11}')
    def vanish(self): self.up = False; self.tcp.vanish()

def ssh_try(user, password, *more, tty=None, command=(), stdin=b'', timeout=60, name='try'):
    """One ssh that ends by itself: (status, output, errors, how often it asked for a password)"""
    try: p = subprocess.run(ssh_args(user, *more, tty=tty) + list(command), input=stdin, capture_output=True, env=ssh_env(password, name), timeout=timeout, start_new_session=True)
    except subprocess.TimeoutExpired as e: return None, e.stdout or b'', (e.stderr or b'').decode(), 0
    asked = f'{RUN}/asked-{name}'
    return p.returncode, p.stdout, p.stderr.decode(), len(open(asked).read().split()) if os.path.exists(asked) else 0

def ssh_raw(data=b'', seconds=3, port=None):
    """What the server says to someone who is no SSH client, and whether it has closed"""
    s = socket.create_connection(('127.0.0.1', port or A.ether + 11), timeout=10); got, end = b'', time.time() + seconds
    try:
        s.sendall(data)
        while time.time() < end:
            if not select.select([s], [], [], 0.2)[0]: continue
            d = s.recv(4096)
            if not d: return got, True
            got += d
    except OSError: return got, True
    finally: s.close()
    return got, False

def ssh_packet(payload):
    n = 8 - (len(payload) + 5) % 8; n += 8 if n < 4 else 0
    return struct.pack('>IB', len(payload) + n + 1, n) + payload + bytes(n)

def ssh_kexinit(kex=b'curve25519-sha256', key=b'ssh-ed25519', cipher=b'aes128-ctr', mac=b'hmac-sha2-256'):
    lists = [kex, key, cipher, cipher, mac, mac, b'none', b'none', b'', b'']
    return ssh_packet(b'\x14' + os.urandom(16) + b''.join(struct.pack('>I', len(x)) + x for x in lists) + bytes(5))

def ssh_counts(p):
    o = p.s(); p.out += o; m = re.search(r'SSH connections (\d+), refused (\d+), not ready (\d+), lost (\d+)\n.*SSH key exchanges (\d+), longest step (\d+) ms, memory (\d+) KB, at most (\d+) KB', o)
    return o, dict(zip(('connections', 'refused', 'unready', 'lost', 'keys', 'longest', 'memory', 'most'), map(int, m.groups()))) if m else {}

def ssh_config(a, mac, base):
    say('--- ssh: the config file')
    for bad in ('SSH', 'SSH 0', 'SSH 12', 'SSH 2 2', 'SSH 22', 'SSH 2222', 'SSH 80 2', 'SSH 65535 2', 'SSH 2,3', 'SSH X', 'SSH 2222 2223 2', 'SSH 22 2 3 4 5 6 7 8 9 10 11 1 2'):
        open(f'{host(NET)}/RB.CFG', 'w', newline='').write(SETUP + bad + '\r\n'); o = a.cmd(f'{PROG}TCPIPS {NET}:RB.CFG'); check('line 3: expected AP numbers' in o, f'{bad!r} is refused', o[-200:])
    open(f'{host(NET)}/RB.CFG', 'w', newline='').write(SETUP + 'SSH 50022 2\r\nFTP\r\n'); o = a.cmd(f'{PROG}TCPIPS {NET}:RB.CFG'); check('has a port of the FTP data' in o, 'a port that FTP has is refused', o[-200:])
    port = lambda n: netpeer.TCP(peer, mac, TELNET_IP, port=n)
    for what, config, why in (('no SSH line', base, None), ('no HOSTKEY line', f'USERS {NET}:USERS.TXT\r\nSSH 2 3\r\n', 'SSH is OFF: it needs a HOSTKEY'), ('no users', f'USERS {NET}:NOUSERS.TXT\r\nHOSTKEY {LOCAL}:{SSHKEY}\r\nSSH 2 3\r\n', 'SSH is OFF: ')):
        p = Secure(a, config); p.until(READY); time.sleep(0.5); closed = port(22).connect(); o = p.s(); p.q()
        check(closed == 'refused' and 'SSH on port' not in p.out and 'SSH connections' not in o and (why is None and 'SSH is OFF' not in p.out or why is not None and why in p.out), f'{what}: SSH is off, port 22 closed', f'{closed} {p.out}')
    p = Secure(a, base + 'SSH 2222 1 2\r\n'); p.until(READY); time.sleep(0.5); x = port(2222); e = x.connect(); d = x.recv(1); x.reset()
    check('SSH cannot use AP 1' in p.out and f'SSH on port 2222 for the users in {NET}:USERS.TXT, AP 2\n' in p.out and not e and d.startswith(b'SSH-2.0-') and [port(n).connect() for n in (22, 23)] == ['refused'] * 2, 'SSH without Telnet, on another port, not for its own AP', f'{p.out[-500:]} {e} {d}')
    p.q()
    p = Secure(a, base + 'SSH 2 3\r\nTELNET 2 3\r\n', 'TEST CLOCK FIXED\r\n'); d, closed = ssh_raw(); o, n = ssh_counts(p); t, m = telnet('early'); t.close()
    check(d.startswith(b'SSH is not ready') and closed and n.get('unready') == 1 and n.get('connections') == 0, 'no random numbers: SSH refuses everyone', f'{d} {n}')
    check('SSH: refused 192.168.0.2, there are no random numbers yet' in o and ap_state(m, 2) == 'free', 'it says so on the console, and Telnet works', o[:300]); p.q()

def ssh_logins(p):
    say('--- ssh: who gets in')
    k = subprocess.run(['ssh-keyscan', '-t', 'ed25519', '-p', str(A.ether + 11), '127.0.0.1'], capture_output=True, text=True).stdout
    check(ssh_pub in k and p.key() == ssh_print, 'the key it shows is the one in the file, with the fingerprint on the console', k + ssh_print)
    for user, pw in (('TEST', 'Secret1'), ('test', 'SECRET1'), ('Jo', 'pw'), ('OPEN', 'anything'), ('OPEN', '')):
        r, o, e, n = ssh_try(user, pw, stdin=b'q\r'); check(r == 0 and b'Q = quit: ' in o and b'Bye' in o and n == 1 and b'Enter' not in o, f'{user!r}, {pw!r}: the menu, asked once', f'{r} {o} {e} {n}')
    time.sleep(1)
    rows = [('NOBODY', 'PW'), ('TEST', 'SECRET2'), ('TEST', ''), ('TEST', 'Secret1x9'), ('TESTTESTT', 'Secret1'), ('JO', 'PW\x01')]
    for i in range(0, len(rows), 3):
        got = {}
        def one(k): t0 = time.time(); got[k] = ssh_try(*rows[k], stdin=b'q\r', name=f'bad{k}'), time.time() - t0
        ts = [threading.Thread(target=one, args=(k,)) for k in range(i, i + 3)]; [t.start() for t in ts]; join(ts)
        for k in range(i, i + 3):
            (r, o, e, n), took = got[k]; check(r == 255 and not o and n == 3 and took >= 6, f'{rows[k][0]!r}, {rows[k][1]!r}: refused three times, two seconds each', f'{r} {o} {e} {n} {took:.1f}')
    new_key('-t', 'ed25519', '-N', '')
    r, o, e, n = ssh_try('TEST', 'Secret1', '-o', 'PreferredAuthentications=none'); check(r == 255 and '(password)' in e and not o, 'without a password: refused, and it offers only "password"', f'{r} {o} {e}')
    r, o, e, n = ssh_try('OPEN', '', '-o', 'PreferredAuthentications=none'); check(r == 255 and not o, 'also for a user who has none', f'{r} {o} {e}')
    r, o, e, n = subprocess.run([x if x != 'IdentityFile=none' else f'IdentityFile={RUN}/new' for x in ssh_args('TEST', '-o', 'PreferredAuthentications=publickey', '-v', tty=None)], capture_output=True, text=True, stdin=subprocess.DEVNULL), '', '', 0
    check(r.returncode == 255 and not r.stdout and 'Authenticated' not in r.stderr, 'a key of the user: refused', r.stderr[-300:])
    open(f'{RUN}/known2', 'w').write(f'[127.0.0.1]:{A.ether + 11} ' + ' '.join(open(f'{RUN}/new.pub').read().split()[:2]) + '\n')
    r, o, e, n = ssh_try('TEST', 'Secret1', '-o', f'UserKnownHostsFile={RUN}/known2'); check(r == 255, 'a client that knows another key stops', e)
    r, o, e, n = ssh_try('TEST', 'Secret1'); say(f'     nothing to read: {r}'); check(r == 0 and b'Q = quit: ' in o, 'input that has ended: the menu, and the connection ends', f'{r} {o} {e}')

def ssh_algorithms():
    say('--- ssh: algorithms')
    r, o, e, n = ssh_try('TEST', 'Secret1', '-vv', stdin=b'q\r'); peer_part = e.split('peer server KEXINIT proposal')[1]
    lists = {}
    for k, v in re.findall(r'debug2: ([\w ]+?): (\S*)', peer_part): lists.setdefault(k, v); say('     ' + str({k: v for k, v in lists.items() if k in ('KEX algorithms', 'host key algorithms', 'ciphers stoc', 'MACs stoc', 'compression stoc')}))
    check(set(lists['KEX algorithms'].split(',')) <= {'curve25519-sha256', 'curve25519-sha256@libssh.org', 'kex-strict-s-v00@openssh.com', 'kex-strict-s', 'ext-info-s'} and lists['host key algorithms'] == 'ssh-ed25519' and all(lists[f'ciphers {d}'] == 'aes128-gcm@openssh.com,aes128-ctr' and lists[f'MACs {d}'] == 'hmac-sha2-256' and lists[f'compression {d}'] == 'none' for d in ('ctos', 'stoc')), 'it offers what we want and nothing else', str(lists))
    check('kex-strict-s-v00@openssh.com' in lists['KEX algorithms'], 'and strict key exchange')
    for want in ('Ciphers=aes128-gcm@openssh.com', 'Ciphers=aes128-ctr'):
        r, o, e, n = ssh_try('TEST', 'Secret1', '-o', want, '-v', stdin=b'q\r'); used = re.search(r'client->server cipher: (.*)', e); check(r == 0 and used and want.split('=')[1] in used[1], f'{want} works: {used and used[1]}', e[-300:])
    for bad in ('KexAlgorithms=diffie-hellman-group14-sha256,ecdh-sha2-nistp256', 'KexAlgorithms=diffie-hellman-group1-sha1,diffie-hellman-group14-sha1', 'HostKeyAlgorithms=rsa-sha2-256,ecdsa-sha2-nistp256', 'Ciphers=aes128-cbc,3des-cbc', 'Ciphers=chacha20-poly1305@openssh.com,aes256-ctr'):
        r, o, e, n = ssh_try('TEST', 'Secret1', '-o', bad); check(r == 255 and 'no matching' in e and n == 0, f'{bad}: refused', e)
    r, o, e, n = ssh_try('TEST', 'Secret1', '-o', 'Ciphers=aes128-ctr', '-o', 'MACs=hmac-sha1,umac-64@openssh.com'); check(r == 255 and 'no matching MAC' in e, 'aes128-ctr with only weak MACs: refused', e)

def ssh_refusals(p):
    say('--- ssh: what it does not do')
    for what, more, command in (('a command', (), ('DIR',)), ('a command on a terminal', ('-tt',), ('DIR',)), ('the subsystem sftp', ('-s',), ('sftp',))):
        t0 = time.time(); r, o, e, n = ssh_try('TEST', 'Secret1', *more, command=command); check(r not in (0, None) and b'AP 2' not in o and time.time() - t0 < 20, f'{what}: refused', f'{r} {o} {e}')
    r, o, e, n = ssh_try('TEST', 'Secret1', '-W', f'{TELNET_IP}:23'); check(r == 255 and 'open failed' in e and not o, 'a connection through it: refused', f'{r} {o} {e}')
    r, o, e, n = ssh_try('TEST', 'Secret1', '-R', '2300:127.0.0.1:23', '-o', 'SetEnv=X=Y', '-A', stdin=b'q\r'); check(r == 0 and b'Bye' in o and 'forwarding failed' in e, 'a port of ours for the client and variables: refused, and the shell goes on', f'{r} {o} {e}')
    r, o, e, n = ssh_try('TEST', 'Secret1', '-R', '2300:127.0.0.1:23', '-o', 'ExitOnForwardFailure=yes', stdin=b'q\r'); check(r == 255, 'or not, if the client wants that', f'{r} {o} {e}')

def on_screen(text):
    """The last line, as a terminal shows it"""
    line, x = [], 0
    for ch in text:
        if ch == '\n': line, x = [], 0
        elif ch == '\r': x = 0
        elif ch == '\b': x = max(0, x - 1)
        elif ch >= ' ': line[x:x + 1] = ch; x += 1
    return ''.join(line).rstrip()

def ssh_editing(b):
    """FANLED through SSH: the keys of a terminal are escape sequences"""
    say('--- ssh: editing the command line'); want, left = f'DIR {PROG}TYPE.CMD', '\x1b[D'
    for client in CLIENTS:
        t = ssh('edit', 2, client=client)
        for keys, what in ((f'DIR {PROG}TYPX.CMD{left * 4}\x7fE', 'arrows and Backspace'), ('\x1b[A', 'up, the last command'), (f'IR {PROG}TYPE.CMD\x1b[HD\x1b[F', 'Home and End'), (f'RUBBISH\x15{want}', '^U')):
            t.flush(); t.raw = b''; t.send(keys); t.until(lambda x: x, 20, what); t.flush(); line = on_screen(t.raw.decode('latin1')); t.send('\r'); o = t.until(PROMPT.search, 30, what)
            check(line.split('}')[-1] == want and '1 FILE' in o, f'{client}: {what}', f'{line!r} {o[-200:]!r}')
        t.flush(); t.send(f'DIR {PROG}TYPX'); t.flush(); t.close(); wait_state(2, 'detached', 20)
        u, m = telnet('edit'); u.join(2); u.send('\x7fE.CMD\r'); o = u.until(PROMPT.search, 30, 'the prompt'); check('1 FILE' in o, f'{client}: a line left half typed goes on in Telnet', repr(o[-200:]))
        u.close(); wait_state(2, 'detached', 20)
    u, m = telnet('edit'); u.send('R 2\r'); u.menu(); u.close(); gets_back(b, 'after the line editor')

def ssh_sessions(cons, p):
    a, b, c = cons[1:4]
    say('--- ssh: a session')
    b.flush(); t, m = ssh('t'); check([ap_state(m, k) for k in (1, 2, 3)] == [None, 'free', 'free'], 'the menu shows the APs', m)
    t.send('9\r'); check('Not a choice' in t.menu(), 'a wrong choice'); t.raw = b''; t.send('3\b2\r'); t.until(lambda x: 'Connected to AP 2.' in x, 30, 'AP 2'); is_taken(b)
    check(b'3\b \b2\r\n' in t.raw, 'it shows what is typed', repr(t.raw[:40])); t.send('\r'); t.until(PROMPT.search, 30, 'the prompt of AP 2')
    o = t.cmd(f'DIR {PROG}CONTAKE.386'); check('1 FILE' in o, 'DIR', o[-200:])
    import fcntl, termios
    for size in ((50, 132), (1, 1), (24, 80)): fcntl.ioctl(t.fd, termios.TIOCSWINSZ, struct.pack('HHHH', *size, 0, 0)); t.p.send_signal(signal.SIGWINCH); time.sleep(0.1)
    o = t.cmd(f'DIR {PROG}CONTAKE.386'); check('1 FILE' in o, 'the window gets another size: nothing happens', o[-200:])
    for client in CLIENTS:
        if client != 'ssh': t.close(); wait_state(2, 'detached', 20); t = ssh('t', 2, client=client)
        t.flush(); t.raw = b''; t.send(f'{PROG}CONTAKE E\r'); t.until(lambda x: ']' in x[100:], 30, 'CONTAKE E')
        i = t.raw.find(b'['); check(t.raw[i + 1:i + 258] == bytes(range(256)) + b']', f'{client}: every byte value comes through', t.raw[i:i + 270].hex())
        t.flush(); keys = bytes(x for x in range(1, 256) if x not in (3, 19, 17, 16, 12, 1, 90)); got = ''
        for i in range(0, len(keys), 40): t.send(keys[i:i + 40].decode('latin1')); got += t.until(lambda x: x.count(' ') >= len(keys[i:i + 40]), 30, 'keys')
        check(got.split() == [f'{x:02X}' for x in keys], f'{client}: and so does every key', got)
        t.send('Z'); t.until(PROMPT.search, 30, 'end of CONTAKE E')
    t.close(); wait_state(2, 'detached', 20)

    say('--- ssh: long output, two at once, new keys')
    global lines
    text = ''.join(f'{i:06d} {"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnop"[i % 30:]}\r\n' for i in range(3000))
    open(f'{host(NET)}/TLINES.TXT', 'w', newline='').write(text); lines, show = text.replace('\r', ''), f'TYPE {NET}:TLINES.TXT'
    def typed(x): t0 = time.time(); o = x.cmd(show); return lines in o, f'{len(text) / (time.time() - t0):.0f} bytes a second'
    for client, more in [('ssh', ('-o', 'Ciphers=aes128-gcm@openssh.com')), ('ssh', ('-o', 'Ciphers=aes128-ctr'))] + [(x, ()) for x in CLIENTS[1:]]:
        t = ssh('t', 2, 'TEST', 'Secret1', *more, client=client); ok, speed = typed(t); check(ok, f'TYPE of {len(text)} bytes, {client} {" ".join(more[1:])}: complete, {speed}'); t.close(); wait_state(2, 'detached', 20)
    t, u, both = ssh('t', 2), ssh('u', 3), {}
    join(parallel([(x, lambda x: both.__setitem__(x.name, typed(x))) for x in (t, u)])); check(both.get('t', [0])[0] and both.get('u', [0])[0], 'two sessions at once', str(both)); t.close(); u.close()
    before = ssh_counts(p)[1]['keys']; wait_state(2, 'detached', 20)
    t = ssh('t', 2, 'TEST', 'Secret1', '-o', 'RekeyLimit=16K'); ok, speed = typed(t); n = ssh_counts(p)[1]['keys'] - before
    check(ok and n >= 5, f'the client wants new keys every 16 KB: {n} key exchanges, {speed}', str(n))
    for i in range(3): o = t.cmd(f'DIR {PROG}CONTAKE.386')
    check('1 FILE' in o, 'and the session goes on', o[-200:]); t.close(); wait_state(2, 'detached', 20)

    say('--- ssh: from SSH to Telnet and back')
    t = ssh('t', 2); t.flush(); u, m = telnet('u'); check(ap_state(m, 2, True) == 'in use by TEST' and 'is in use' in u.join(2), 'Telnet shows and refuses an AP that SSH uses', m)
    t.send(show + '\r'); time.sleep(0.3); t.close(); check(wait_state(2, 'detached', 10), 'the client is killed while AP 2 types: detached')
    u.send('2\r'); o = u.until(PROMPT.search, 60, 'the end of TYPE').split('it.\n', 1)[-1]; tail = o[:o.rfind('\n')].strip('\n')
    check(len(tail) > 1000 and tail in lines and '002999' in tail, f'connected again with Telnet: the rest, {len(tail)} bytes, and the prompt', o[:100])
    t, m = ssh('t'); check(ap_state(m, 2, True) == 'in use by TEST' and 'is in use' in t.join(2), 'SSH shows and refuses an AP that Telnet uses', m)
    u.close(); wait_state(2, 'detached', 10); check(t.join(2) == '', 'and gets it when Telnet has left'); t.send('\r'); t.until(PROMPT.search, 30, 'the prompt of AP 2'); t.close(); wait_state(2, 'detached', 10)
    t, m = ssh('t', None, 'JO', 'PW'); o = t.join(2); check('belongs to another user' in o, 'another user does not get it', o); t.close()
    u, m = telnet('u'); u.send('R 2\r'); o = u.menu(); check('Given back' in o, 'Telnet gives back what SSH left', o); u.close(); gets_back(b, 'after R 2')

    say('--- ssh: no terminal, end of the input')
    r, o, e, n = ssh_try('TEST', 'Secret1', stdin=f'2\r{show}\r'.encode()); time.sleep(1); u, m = telnet('u')
    check(r == 0 and b'Connected to AP 2.' in o and b'quit: 2' not in o and ap_state(m, 2) == 'detached', 'a pipe: no echo; when it has ended the AP is detached', f'{r} {o[-300:]} {e} {m}')
    u.send('2\r'); u.until(PROMPT.search, 60, 'the prompt'); u.close(); wait_state(2, 'detached', 10); u, m = telnet('u'); u.send('R 2\r'); u.menu(); u.send('R 3\r'); u.menu(); u.close()

def ssh_clients(cons, p, tcp):
    say('--- ssh: clients that stop reading or vanish')
    show = f'TYPE {NET}:TLINES.TXT'
    t = ssh('stops', 2); t.flush(); t.raw = b''; t.send(show + '\r'); t.read(0.2); t.p.send_signal(signal.SIGSTOP)
    u = ssh('u', 3); worst = 0
    for i in range(15):
        t0 = time.time(); o = u.cmd(f'DIR {PROG}CONTAKE.386'); worst = max(worst, time.time() - t0)
        if '1 FILE' not in o: check(False, 'AP 3 works meanwhile', o); break
    t.p.send_signal(signal.SIGCONT); o = t.until(PROMPT.search, 120, 'the rest'); check(lines in t.raw.replace(b'\r', b'').decode('latin1'), f'a client stopped while AP 3 did 15 times DIR (slowest {worst:.1f} s): then it gets every byte')
    t.close(); wait_state(2, 'detached', 10)
    r = Relay(tcp()); t = Ssh('gone', 'TEST', 'Secret1', *r.args()); t.menu(); t.join(2); t.send('\r'); t.until(PROMPT.search, 30, 'the prompt'); t.send(show + '\r'); t.read(0.3); r.vanish(); gone = time.time()
    check(state(2) == 'in use', 'it vanishes without a word: still in use at first'); t.close(); u.close()
    return gone

def ssh_garbage(p, tcp):
    say('--- ssh: who is no client, and damaged input')
    left = ssh_counts(p)[1]['memory'] + 1; ver = b'SSH-2.0-test\r\n'; init = lambda **k: ver + ssh_kexinit(**k); rnd = random.Random(2)
    ecdh = lambda e: ssh_packet(b'\x1e' + struct.pack('>I', len(e)) + e)
    for what, data in (('HTTP', b'GET / HTTP/1.0\r\n\r\n'), ('SSH 1', b'SSH-1.5-old\r\n'), ('a line of 300 characters', b'SSH-2.0-' + b'x' * 300), ('zeros', bytes(500)), ('TLS', b'\x16\x03\x01\x02\x00\x01\x00\x01\xfc\x03\x03' + os.urandom(300)),
                       ('a packet of 4 GB', ver + b'\xff' * 100), ('one of 0 bytes', ver + bytes(100)), ('one of 60,000 bytes', ver + struct.pack('>IB', 60000, 4) + bytes(5000)), ('random bytes after the version', ver + bytes(rnd.randrange(256) for _ in range(2000))),
                       ('a list that is too long', ver + ssh_packet(b'\x14' + bytes(16) + b'\xff\xff\xff\xf0' + bytes(100))), ('no algorithm in common', init(kex=b'diffie-hellman-group1-sha1')), ('cipher none', init(cipher=b'none')), ('mac none', init(mac=b'none')),
                       ('a key of zeros', init() + ecdh(bytes(32))), ('a key of 31 bytes', init() + ecdh(b'\x09' * 31)), ('a key of 3000 bytes', init() + ecdh(b'\x09' * 3000)), ('a second KEXINIT', init() + ssh_kexinit()), ('a login without keys', ver + ssh_packet(b'\x32' + bytes(40))),
                       ('a good key and then plain text', init() + ecdh(b'\x09' + bytes(31)) + ssh_packet(b'\x15') + ssh_packet(b'\x05\0\0\0\x0cssh-userauth'))):
        d, closed = ssh_raw(data, 10); check(closed and d.startswith(b'SSH-2.0-'), f'{what}: closed', f'{d[:60]} {closed}')
    for i in range(40): tcp(port=22).segment(netpeer.SYN); time.sleep(0.002)
    o, n = ssh_counts(p); check(n and n['memory'] <= left, f'nothing of them is left: {n.get("memory")} KB', o)
    time.sleep(25)                              # until the server forgets those 40
    r = Relay(tcp(port=22)); t = Ssh('whole', 'TEST', 'Secret1', *r.args()); t.menu(); t.send('\r'); t.menu(); whole = r.sent; t.close(); wrong = []
    clear = r.data.index(b'\n') + 1                # the version, KEXINIT, our half of the key and NEWKEYS are not enciphered
    for _ in range(3): clear += 4 + struct.unpack('>I', r.data[clear:clear + 4])[0]
    say(f'     a login and one line are {whole} bytes, the first {clear} of them in the clear')
    for i in range(50):
        at = rnd.randrange(whole); r = Relay(tcp(port=22), at); t = Ssh('flip', 'TEST', 'Secret1', *r.args())
        end, o = time.time() + 6, ''
        try:
            while time.time() < end:
                o += t.read(0.1)
                if o.endswith('quit: '): t.send('\r')
        except (Hang, OSError): pass
        # A bit in the clear can be in the padding, which nobody looks at
        if clear <= at < r.sent and time.time() > end: wrong.append(at)
        t.close()
    check(not wrong, '50 logins with one wrong bit: all that were changed after the first keys end', str(wrong))
    t, m = ssh('after'); t.close(); time.sleep(1); o, n = ssh_counts(p); check(n and n['memory'] <= left, f'then a login works, and nothing is left: {n.get("memory")} KB', o)

def ssh_limits(p, tcp):
    say('--- ssh: too many, too slow')
    held = [socket.create_connection(('127.0.0.1', A.ether + 11), timeout=10) for _ in range(4)]; t0 = time.time(); time.sleep(1); d, closed = ssh_raw(); check(d.startswith(b'All connections are in use') and closed, 'four who say nothing: the fifth is refused', repr(d))
    ends = []
    while held and time.time() < t0 + 40:
        for x in select.select(held, [], [], 0.5)[0]:
            try: d = x.recv(4096)
            except OSError: d = b''
            if not d: held.remove(x); x.close(); ends.append(time.time() - t0)
    check(len(ends) == 4 and all(18 < x < 26 for x in ends), f'they are closed after {", ".join(f"{x:.0f}" for x in ends)} s'); t, m = ssh('t'); t.close()
    open(f'{RUN}/slow', 'w').write('#!/bin/sh\nsleep 100\n'); os.chmod(f'{RUN}/slow', 0o700); t0 = time.time()
    q = subprocess.Popen(ssh_args('TEST'), env=dict(ssh_env('x', 'slow'), SSH_ASKPASS=f'{RUN}/slow'), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=open(f'{RUN}/slow.err', 'w'), start_new_session=True); clients.append(q)
    idle = subprocess.Popen(ssh_args('TEST', '-N', tty=None), env=ssh_env('Secret1', 'idle'), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True); clients.append(idle)
    many = []
    for i in range(8): t, m = ssh(f'm{i}', None, 'TEST', 'Secret1'); many.append(t)
    d, closed = ssh_raw(); check(d.startswith(b'All connections are in use'), 'ten connections: no more', repr(d)); o, n = ssh_counts(p); say(f'     memory with 8 in the menu, one without a shell, one that is asked for its password: {n.get("memory")} KB, at most {n.get("most")} KB')
    for t in many: t.close()
    time.sleep(1)
    try: idle.wait(75); took = time.time() - t0
    except subprocess.TimeoutExpired: took = 999
    check(55 < took < 70, f'a login that wants no shell is closed after {took:.0f} s')
    end = time.time() + 20
    while time.time() < end and ssh_counts(p)[1].get('memory', 9) > 2: time.sleep(1)
    n = ssh_counts(p)[1]; check(n.get('memory', 9) <= 2, 'who does not answer the question for the password is closed too', str(n)); os.killpg(q.pid, signal.SIGKILL)
    for i in range(300): tcp(port=22).segment(netpeer.SYN); time.sleep(0.002)
    t0 = time.time(); m = None
    while m is None and time.time() < t0 + 90:
        try: x, m = ssh('flood'); x.close()
        except (Hang, OSError): time.sleep(1)
    check(m, f'300 connections that are never completed: after {time.time() - t0:.0f} s a new one gets the menu')

def ram_count(what):
    with open(f'{RUN}/ram', 'rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as m:
        n, i = 0, m.find(what)
        while i >= 0: n, i = n + 1, m.find(what, i + 1)
        return n

def test_ssh(cons):
    global CLIENTS
    CLIENTS = ssh_clients_here()
    say(f'--- ssh: TCPIPS.386 on AP 1, clients: {", ".join(CLIENTS)}'); a, b = cons[1], cons[2]
    users(('Test,Secret1,0P,A:,DIR', 'JO,PW,5', 'OPEN,,0')); base = f'USERS {NET}:USERS.TXT\r\nHOSTKEY {LOCAL}:{SSHKEY}\r\nSEED {LOCAL}:{SED}\r\n'
    peer.arp_for = '192.168.0.10'; p = Secure(a, ''); mac = peer.who_has(TELNET_IP)[0]; p.q(); ssh_config(a, mac, base)
    def tcp(port=22): return netpeer.TCP(peer, mac, TELNET_IP, port=port)
    on = base + 'SSH 2 3\r\nTELNET 2 3\r\n'; p = Secure(a, on); check(p.until(READY), 'random numbers ready'); p.until('host key 256')
    secret = open(f'{RUN}/sshkey').read().split('\n')[1:-2]; raw = base64.b64decode(''.join(secret)); half = raw[raw.index(raw[62:94], 94) + 36:][:32]
    check(ram_count(half) >= 1, 'the private key is in the memory while SSH is on (so the search below can find it)')
    stop, sent, bad, rtt = threading.Event(), [0], [], []
    def ping_all_the_time():
        while not stop.is_set(): t, x = peer.ping(mac, TELNET_IP, 10, 56, os.urandom); sent[0] += 10; bad.extend(x); rtt.extend(t); time.sleep(0.2)
    pinger = threading.Thread(target=ping_all_the_time, daemon=True); pinger.start()
    ssh_logins(p); ssh_algorithms(); ssh_refusals(p); ssh_editing(b); ssh_sessions(cons, p); gone = ssh_clients(cons, p, tcp); ssh_garbage(p, tcp)
    check(wait_state(2, 'detached', max(1, gone + 150 - time.time())), 'the client that vanished is noticed: detached'); ssh_limits(p, tcp)
    stop.set(); pinger.join(); rtt.sort(); check(not bad, f'{sent[0]} pings during all that, all answered', f'{len(bad)} bad: ' + '; '.join(bad[:5]))
    say(f'     ms: median {rtt[len(rtt) // 2]:.2f} 99 % {rtt[len(rtt) * 99 // 100]:.2f} max {rtt[-1]:.2f}')

    say('--- ssh: the end')
    out = p.out
    while d := a.read(0.5): out += d
    check(re.search(r'SSH: TEST logged on from 192\.168\.0\.\d+\n', out) and re.search(r'SSH: no login from 192\.168\.0\.\d+, 3 wrong\n', out), 'the console shows logins and failed ones', out[-500:])
    check(not re.search(r'[^\n -~]', out) and not re.search('(?i:secret|nobody|anything)', out), 'and nothing that was typed', out[-500:])
    o, n = ssh_counts(p); say('     ' + ' / '.join(l[7:] for l in o.split('\n') if 'SSH' in l)); t = ssh('t', 2); t.flush(); u, m = ssh('u'); p.q()
    x, y = t.ends(20), u.ends(20); check(x is not None and y is not None and 'is ending' in x and 'is ending' in y and t.status() is not None, 'Q: the clients are told, and end', f'{x} {y} {t.error()}'); gets_back(b, 'TCPIPS.386 has ended')
    check(ram_count(half) == 0, 'the private key is nowhere in the memory after the end', str(ram_count(half)))
    p = Secure(a, on); p.until('host key 256'); p.until(READY); b.flush(); t = ssh('t', 2); a.send('\x13\x03'); a.until(PROMPT.search, 120, 'the prompt after ^S ^C'); gets_back(b, 'TCPIPS.386 ended with ^S ^C'); t.close(); say(f'     after ^S ^C the private key is {ram_count(half)} times in the memory')
    p = Secure(a, on, 'TEST REKEY 9000\r\n'); p.until('host key 256'); p.until(READY)
    for client in CLIENTS:
        n0 = ssh_counts(p)[1]['keys']; t = ssh('t', 2, client=client); o = t.cmd(f'TYPE {NET}:TLINES.TXT'); n = ssh_counts(p)[1]['keys'] - n0; check(lines in o and n >= 8, f'{client}: we want new keys every 9,000 bytes: {n} key exchanges, all bytes come', f'{n} {o[-200:]}'); t.close(); wait_state(2, 'detached', 20)
    p.q()

# ---- detach --------------------------------------------------------------------
def test_detach(cons):
    a, b = cons[1], cons[2]; ways = ['telnet'] + ssh_clients_here(); show = f'TYPE {NET}:DLINES.TXT'; one = f'DIR {PROG}CONTAKE.386'
    say(f'--- detach: TCPIPS.386 on AP 1, ^S D with {", ".join(ways)}')
    text = ''.join(f'{i:06d} {"ABCDEFGHIJKLMNOPQRSTUVWXYZ" * 2}\r\n' for i in range(3000)); open(f'{host(NET)}/DLINES.TXT', 'w', newline='').write(text)
    users(('Test,Secret1,0P',)); peer.arp_for = '192.168.0.10'
    p = Secure(a, f'USERS {NET}:USERS.TXT\r\nHOSTKEY {LOCAL}:{SSHKEY}\r\nSEED {LOCAL}:{SED}\r\nSSH 2 3\r\nTELNET 2 3\r\n'); p.until('host key 256'); check(p.until(READY), 'TCPIPS.386 is ready')
    def left(t, what, keys='\x13D'):
        t.send(keys); o = t.ends(20)
        check(o is not None and 'Disconnected. The AP goes on' in o, f'{what}: the server says so and closes the connection', repr(o)[-300:])
        if isinstance(t, Ssh): r = t.status(); check(r == 0, f'{what}: the client ends with status 0', f'{r} {t.error()}')
        t.close(); check(wait_state(2, 'detached', 10), f'{what}: AP 2 is detached')
    for way in ways:
        def new(): return telnet('t', 2) if way == 'telnet' else ssh('t', 2, client=way)
        def works(t, what): o = t.cmd(one, 30); check('1 FILE' in o, f'{way}: {what}', o[-200:])
        left(new(), f'{way}, at the prompt'); t = new(); works(t, 'connected again: the AP does not wait for ^Q')
        t.send('\x13'); t.until(lambda x: '\7' in x, 10, 'the bell of ^S'); time.sleep(1)
        left(t, f'{way}, ^S and a d some time later', 'd'); t = new(); works(t, 'the AP goes on')
        for x in ('', 'x', '\x13'):                            # ^S D in one packet and the program has stopped already
            t.send('\x13'); t.until(lambda x: '\7' in x, 10, 'the bell of ^S'); t.send(x); time.sleep(0.5)
            left(t, f'{way}, ^S {x!r} and then ^S D'); t = new(); works(t, 'the AP goes on')
        t.send('\x13\x11'); works(t, '^S ^Q and then DIR is a command, as before')
        t.send('\x13x'); time.sleep(0.5); t.send('D'); time.sleep(0.5); t.send('\x11'); works(t, '^S X D is not ^S D')
        t.flush(); t.send(show + '\r'); t.read(1); t.send('\x13'); t.until(lambda x: '\7' in x, 30, 'the bell of ^S in TYPE')
        o = ''.join(iter(lambda: t.read(1), '')); check(not o, f'{way}: ^S stops TYPE', o[-100:]); t.send('\x11'); o = t.until(PROMPT.search, 60, 'the end of TYPE')
        check('002999' in o, f'{way}: ^Q and it types to the end', o[-200:])
        t.flush(); t.send(show + '\r'); t.read(1); left(t, f'{way}, while TYPE types'); t = new(); works(t, 'TYPE has gone on to its end')
        t.start(f'{PROG}SPIN86', 'SPINNING'); t0 = time.time(); left(t, f'{way}, while a program computes'); check(time.time() - t0 < 20, f'{way}: that does not wait for the program')
        time.sleep(max(0, t0 + 70 - time.time())); t = new(); works(t, 'the program has ended and the AP goes on'); t.close(); wait_state(2, 'detached', 20)
    p.q(); gets_back(b, 'TCPIPS.386 has ended')

    say('--- detach: the ATTENTION line')
    for bad in ('', ' S', ' ^', ' ^SS', ' ^1', ' ^@', ' ^M', ' ^S ^S', ' ^S Q', ' ^S ^Q ^C', ' OFF ^Q', ' ON'):
        open(f'{host(NET)}/DATT.CFG', 'w', newline='').write(f'ATTENTION{bad}\r\n'); o = a.cmd(f'{PROG}TCPIPS {NET}:DATT.CFG')
        check('line 1: expected ATNCHR' in o, f'"ATTENTION{bad}" is refused', o[-200:])
    def server(line): return Secure(a, f'USERS {NET}:USERS.TXT\r\nHOSTKEY {LOCAL}:{SSHKEY}\r\nSEED {LOCAL}:{SED}\r\nSSH 2 3\r\nTELNET 2 3\r\nATTENTION {line}\r\n')
    def again(way, prompt=True):
        t, _ = telnet('t') if way == 'telnet' else ssh('t', client=way); e = t.join(2)
        if e: raise Hang(f'{way}: AP 2: {e!r}')
        if prompt: t.send('\r'); t.until(PROMPT.search, 30, 'the prompt of AP 2')
        return t
    def greeting(way, want):
        t, _ = telnet('t') if way == 'telnet' else ssh('t', client=way); t.flush(); t.send('2\r'); o = t.until(lambda x: 'detaches it.' in x, 20, 'the message of the server')
        check(want in o, f'{way}: the server says "{want}"', o[-200:]); t.send('\r'); t.until(PROMPT.search, 30, 'the prompt of AP 2'); return t
    def bell(t, key): t.flush(); t.send(key); t.until(lambda x: '\7' in x, 30, f'the bell of {key!r}')
    def works(t, what): o = t.cmd(one, 30); check('1 FILE' in o, what, o[-200:])
    def echo(t): t.flush(); t.send(f'{PROG}CONTAKE E\r'); t.until(lambda x: ']' in x[100:], 30, 'CONTAKE E')
    def gives(t, keys, want, what):
        t.flush(); t.send(keys); o = t.until(lambda x: len(x.split()) >= len(want.split()), 20, 'the keys'); check(o.split() == want.split(), what, repr(o))
    ways = ways[:2]

    p = server('OFF'); check(p.until(READY) and 'no key disconnects' in p.out, 'ATTENTION OFF: TCPIPS.386 says so', p.out[-400:])
    for way in ways:
        t = greeting(way, 'Connected to AP 2. Closing the connection detaches it.')
        bell(t, '\x13'); bell(t, 'D'); t.send('\x11'); works(t, f'{way}: ^S D goes to the AP, which rings its bell, and ^Q ends it'); t.close(); wait_state(2, 'detached', 20)
    p.q(); gets_back(b, 'ATTENTION OFF')

    p = server('^\\'); check(p.until(READY) and 'Ctrl-\\ D disconnects' in p.out, 'ATTENTION ^\\, but the APs have ^S: TCPIPS.386 names the key', p.out[-400:])
    for way in ways:
        t = greeting(way, 'Connected to AP 2. Ctrl-\\ D or closing the connection detaches it.'); echo(t)
        gives(t, '\x1cxD', '1C 78 44', f'{way}: the program gets ^\\ X D')
        left(t, f'{way}, ^\\ D', '\x1cD'); t = again(way, False); gives(t, 'y', '79', f'{way}: the program goes on')
        t.send('Z'); t.until(PROMPT.search, 30, 'the end of CONTAKE'); t.close(); wait_state(2, 'detached', 20)
    p.q(); gets_back(b, 'ATTENTION ^\\')

    good = open(f'{A.build}/OSSLAVES.SYS', 'rb').read(); table = bytes((0x13, 0x11, 3, 0x10, 12, 0)); check(good.count(table) == 1, 'CONTBL is in OSSLAVES.SYS')
    def system(data): b.flush(); new_slaves(cons[0], data); o = cons[0].cmd('PCSRESET 2', 120); check('AP restarted' in o, 'PCSRESET 2', o); b.until(PROMPT.search, 60, 'AP 2 after its reset')
    system(good.replace(table, b'\x1c\x12' + table[2:]))
    p = server('^\\ ^r'); check(p.until(READY), 'AP 2 has ATNCHR ^\\ and RESCHR ^R now, and so has the ATTENTION line')
    for way in ways:
        t = again(way); left(t, f'{way}, at the prompt', '\x1cD'); t = again(way); works(t, f'{way}: connected again, the AP does not wait for ^R')
        bell(t, '\x1c'); left(t, f'{way}, ^\\ and a d later', 'd'); t = again(way); works(t, f'{way}: the AP goes on')
        bell(t, '\x1c'); t.send('\x12'); works(t, f'{way}: ^\\ ^R, as ^S ^Q before')
        t.flush(); t.send(show + '\r'); t.read(1); left(t, f'{way}, while TYPE types', '\x1cD'); t = again(way); works(t, f'{way}: TYPE has gone on to its end')
        echo(t); gives(t, '\x13D\x11', '13 44 11', f'{way}: ^S D ^Q are keys for the program'); t.send('Z'); t.until(PROMPT.search, 30, 'the end of CONTAKE'); t.close(); wait_state(2, 'detached', 20)
    p.q(); gets_back(b, 'ATTENTION ^\\ ^R'); system(good)

# ---- keys ----------------------------------------------------------------------
class Agent(threading.Thread):
    """An ssh-agent that has these public keys (the base64 of each) and signs with rubbish"""
    def __init__(self, keys):
        super().__init__(daemon=True); self.keys, self.path, self.signed = [base64.b64decode(k) for k in keys], f'{RUN}/agent', 0
        if os.path.exists(self.path): os.unlink(self.path)
        self.s = socket.socket(socket.AF_UNIX); self.s.bind(self.path); self.s.listen(); self.start()
    def run(self):
        while True:
            c, _ = self.s.accept(); f = c.makefile('rwb')
            while head := f.read(4):
                what = f.read(struct.unpack('>I', head)[0])[0]; r = b'\5'
                if what == 11: r = b'\x0c' + U(len(self.keys)) + b''.join(S(k) + S(b'x') for k in self.keys)
                if what == 13: self.signed += 1; r = b'\x0e' + S(S(b'ssh-ed25519') + S(os.urandom(63) + b'\0'))
                f.write(S(r)); f.flush()

def test_keys(cons):
    """Logging on to SSH with a key: AUTHKEYS"""
    say('--- keys: TCPIPS.386 on AP 1'); a, b = cons[1], cons[2]
    users(('Test,Secret1,0P,A:,DIR', 'JO,PW,5', 'OPEN,,0')); base = f'USERS {NET}:USERS.TXT\r\nHOSTKEY {LOCAL}:{SSHKEY}\r\nSEED {LOCAL}:{SED}\r\n'
    for bad in ('AUTHKEYS', 'AUTHKEYS KEYS.TXT', f'AUTHKEYS {NET}:K.TXT X', f'AUTHKEYS {NET}:X/K.TXT', f'AUTHKEYS {NET}:K.TXT\r\nAUTHKEYS {NET}:L.TXT'):
        open(f'{host(NET)}/RB.CFG', 'w', newline='').write(SETUP + bad + '\r\n'); o = a.cmd(f'{PROG}TCPIPS {NET}:RB.CFG'); check(re.search(r'line [34]: expected one file like A:AUTHKEYS.TXT', o), f'{bad!r} is refused', o[-200:])
    pub = {}
    for k, kind in (('one', 'ed25519'), ('two', 'ed25519'), ('stranger', 'ed25519'), ('rsa', 'rsa'), ('ecdsa', 'ecdsa')): new_key('-t', kind, '-N', ''); os.rename(f'{RUN}/new', f'{RUN}/id-{k}'); pub[k] = ' '.join(open(f'{RUN}/new.pub').read().split()[:2])
    def ident(*names): return [x for n in names for x in ('-o', f'IdentityFile={RUN}/id-{n}')]
    only = ('-o', 'PreferredAuthentications=publickey')
    def keys(*lines, end='\r\n'): users(lines, 'KEYS.TXT', end)
    all_lines = ('# who may log on without a password', '', f'test {pub["one"]} me@here, a comment', f'; JO {pub["stranger"]}', f'\tJO  {pub["two"]}', f'Jo {pub["one"]}', f'GHOST {pub["one"]}',
                 f'OPEN {pub["rsa"]}', f'OPEN from="1.2.3.4" {pub["stranger"]}', f'OPEN {pub["stranger"][:-3]}', f'OPEN {pub["stranger"]}=', f'NINECHARS {pub["stranger"]}', 'OPEN')
    keys(*all_lines); on = base + 'SSH 2 3\r\nSFTP\r\n'
    p = Secure(a, on + f'AUTHKEYS {NET}:KEYS.TXT\r\n'); p.until(READY); p.until('host key 256')
    check(f'SSH keys in {NET}:KEYS.TXT: 4, and 6 wrong lines' in p.out, 'the console says how many keys there are, and how many wrong lines', p.out[-600:])
    def menu(r): return r[0] == 0 and b'Q = quit: ' in r[1] and b'Bye' in r[1]
    def refused(r): return r[0] == 255 and not r[1] and 'Permission denied (publickey,password)' in r[2]
    for user, k in (('TEST', 'one'), ('test', 'one'), ('JO', 'one'), ('jo', 'two')):
        r = ssh_try(user, 'x', *only, *ident(k), stdin=b'q\r'); check(menu(r) and r[3] == 0, f'{user} with key {k}: the menu, without a password', str(r))
    r = ssh_try('TEST', 'Secret1', stdin=b'q\r'); check(menu(r) and r[3] == 1, 'a user who has a key can still use the password', str(r))
    r = ssh_try('TEST', 'Secret1', *ident('one'), '-o', 'PubkeyAuthentication=no', stdin=b'q\r'); check(menu(r) and r[3] == 1, 'also if the client is told to leave out the key', str(r))
    for user, k, why in (('TEST', 'two', 'the key of another user'), ('TEST', 'stranger', 'a key that is not in the file'), ('JO', 'stranger', 'a key in a comment'), ('GHOST', 'one', 'a user who is not in the file of users'),
                         ('NOBODY', 'one', 'an unknown user'), ('OPEN', 'one', 'a user without password or key'), ('OPEN', 'stranger', 'a key in wrong lines only'), ('OPEN', 'rsa', 'an RSA key'), ('OPEN', 'ecdsa', 'an ECDSA key')):
        t0 = time.time(); r = ssh_try(user, 'x', *only, *ident(k), stdin=b'q\r'); check(refused(r) and time.time() - t0 < 5, f'{user} with key {k}: refused ({why})', f'{r} {time.time() - t0:.1f}')
    r = ssh_try('TEST', 'Secret1', *ident('two', 'rsa', 'stranger', 'ecdsa'), stdin=b'q\r'); check(menu(r) and r[3] == 1, 'four other keys first, and then the password: the menu', str(r))
    r = ssh_try('TEST', 'Secret1', *ident('two', 'stranger', 'one'), *only, stdin=b'q\r'); check(menu(r) and r[3] == 0, 'two other keys and then the right one: the menu', str(r))
    r = ssh_try('TEST', 'wrong', *ident('two', 'rsa', 'stranger'), stdin=b'q\r'); check(r[0] == 255 and not r[1] and r[3] == 3, 'other keys and wrong passwords: three passwords, no more', str(r))
    x = Sftp('TEST', 'x', *only, *ident('one')); check(LOCAL in x.ls('/'), 'SFTP with a key'); x.quit()
    r = ssh_try('TEST', 'x', *only, *ident('one'), '-W', f'{TELNET_IP}:23'); check(r[0] == 255 and 'open failed' in r[2], 'a connection through it: refused as with a password', str(r))

    say('--- keys: who only knows the public one')
    def rubbish(*names, user='TEST', password='x', more=only): g = Agent([pub[n].split()[1] if n in pub else n for n in names]); r = ssh_try(user, password, '-o', f'IdentityAgent={g.path}', *more, stdin=b'q\r'); return r, g.signed
    r, n = rubbish('one'); check(refused(r) and n >= 1, f'a wrong signature for a right key: refused ({n} signed)', str(r))
    r, n = rubbish('one', password='Secret1', more=()); check(menu(r) and n >= 1 and r[3] == 1, 'and then the password: the menu', str(r))
    r, n = rubbish('one', *[base64.b64encode(S(b'ssh-ed25519') + S(os.urandom(32))).decode() for _ in range(20)]); check(r[0] == 255 and not r[1] and n == 1 and 'Permission denied' not in r[2], 'twenty more keys: refused, and disconnected in the end', str(r))
    r = ssh_try('TEST', 'x', *only, *ident('one'), stdin=b'q\r'); check(menu(r), 'the user with the private key gets in after that', str(r))
    if shutil.which('puttygen') and PLINK:
        subprocess.run(['puttygen', f'{RUN}/id-one', '-o', f'{RUN}/id-one.ppk'], check=True)
        r = subprocess.run([PLINK, '-ssh', '-batch', '-P', str(A.ether + 11), '-l', 'TEST', '-i', f'{RUN}/id-one.ppk', '-hostkey', ssh_print, '127.0.0.1'], input=b'q\r', capture_output=True, timeout=60); check(r.returncode == 0 and b'Q = quit: ' in r.stdout, "PuTTY's plink with the key", str(r))
    if shutil.which('dropbearconvert') and DBCLIENT:
        subprocess.run(['dropbearconvert', 'openssh', 'dropbear', f'{RUN}/id-one', f'{RUN}/id-one.db'], check=True, capture_output=True)
        r = subprocess.run([DBCLIENT, '-y', '-y', '-T', '-p', str(A.ether + 11), '-l', 'TEST', '-i', f'{RUN}/id-one.db', '127.0.0.1'], input=b'q\r', capture_output=True, timeout=60, env=dict(os.environ, HOME=RUN)); check(r.returncode == 0 and b'Q = quit: ' in r.stdout, "Dropbear's dbclient with the key", str(r))

    say('--- keys: the file changes')
    def one(user='TEST'): return ssh_try(user, 'x', *only, *ident('one'), stdin=b'q\r')
    keys(f'JO {pub["one"]}'); r = one(); check(refused(r), 'a key that is taken out is refused at once', str(r)); r = one('JO'); check(menu(r), 'the others go on', str(r))
    keys(f'TEST {pub["one"]}', end=''); r = one(); check(menu(r), 'a file without a line end', str(r)); keys(f'TEST {pub["one"]}', end='\n\x1a rubbish'); r = one(); check(menu(r), 'one that ends as in CP/M', str(r))
    keys('# ' + 'x' * 400, 'y' * 400, *[f'JO {pub["two"]}'] * 110, f'TEST {pub["one"]}'); t0 = time.time(); r = one(); check(menu(r), f'a file with long lines and 111 keys ({time.time() - t0:.1f} s)', str(r))
    keys(*[f'JO {pub["two"]}'] * 250, f'TEST {pub["one"]}'); r = one(); check(refused(r), 'a file of over 16 KB does not count', str(r))
    os.unlink(f'{host(NET)}/KEYS.TXT'); r = one(); check(refused(r), 'no file: refused', str(r)); r = ssh_try('TEST', 'Secret1', *ident('one'), stdin=b'q\r'); check(menu(r) and r[3] == 1, 'and the password works', str(r))
    keys(*all_lines); users(('Test,Secret1,0P,A:,DIR',)); r = one('JO'); check(refused(r), 'a user who is taken out is refused, whatever keys there are', str(r)); users(('Test,Secret1,0P,A:,DIR', 'JO,PW,5', 'OPEN,,0'))
    o = p.s(); m = re.search(r'SSH logins with a key (\d+), keys refused (\d+)\n', o); check(m and int(m[1]) > 10 and int(m[2]) > 20, 'S counts them', o[-400:]); say(f'     {m and m[0].strip()}')
    p.q(); p = Secure(a, on + f'AUTHKEYS {NET}:NOKEYS.TXT\r\n'); p.until(READY); p.until('host key 256'); check(f'SSH keys: {NET}:NOKEYS.TXT cannot be read' in p.out, 'a missing file is told', p.out[-500:])
    r = ssh_try('TEST', 'Secret1', *ident('one'), stdin=b'q\r'); check(menu(r), 'and passwords work', str(r)); p.q()
    p = Secure(a, on); p.until(READY); p.until('host key 256'); r = one(); check(r[0] == 255 and not r[1] and 'denied (password)' in r[2] and 'SSH keys' not in p.out, 'without AUTHKEYS nobody gets in with a key', str(r)); p.q()

# ---- exec ----------------------------------------------------------------------
def run(command, *more, user='TEST', password='Secret1', timeout=60, name='run', stdin=b''):
    """ssh host command: (status, output, errors)"""
    return ssh_try(user, password, *more, command=(command,), timeout=timeout, name=name, stdin=stdin)[:3]

def test_exec(cons):
    """Commands over SSH: EXEC"""
    say('--- exec: TCPIPS.386 on AP 1'); a, b, c = cons[1:4]
    users(('Test,Secret1,0P,A:,DIR', 'JO,PW,5')); base = f'USERS {NET}:USERS.TXT\r\nHOSTKEY {LOCAL}:{SSHKEY}\r\nSEED {LOCAL}:{SED}\r\n'
    for bad in ('EXEC', 'EXEC 0', 'EXEC 12', 'EXEC 2 2', 'EXEC 2222 2', 'EXEC X'):
        open(f'{host(NET)}/RB.CFG', 'w', newline='').write(SETUP + bad + '\r\n'); o = a.cmd(f'{PROG}TCPIPS {NET}:RB.CFG'); check('line 3: expected AP numbers like EXEC 3' in o, f'{bad!r} is refused', o[-200:])
    p = Secure(a, base + 'SSH 2 3\r\nSFTP\r\nEXEC 3\r\n'); p.until(READY); p.until('host key 256')
    check(f'commands over SSH on port 22 for the users in {NET}:USERS.TXT, AP 3\n' in p.out, 'the console says so', p.out[-500:])
    r = run(f'DIR {PROG}TYPE.CMD'); check(r[0] == 0 and b'TYPE    .CMD' in r[1] and b'END' not in r[1] and b'}' not in r[1] and not r[2], 'DIR: its output and nothing else, status 0', str(r))
    r = run('NOTTHERE X'); check(r == (127, b'NOTTHERE X <-- \aCommand not found\r\n', ''), 'a command that is not there: what TurboDOS says, status 127', str(r))
    r = run('A?B*'); check(r[0] == 127 and b' <-- \a' in r[1], 'one that cannot be', str(r))
    r = run(f'TYPE {PROG}NOTTHERE.TXT'); check(r[0] == 0 and b'File not found' in r[1], 'a program that finds nothing does not tell: status 0', str(r))
    for i, text in enumerate(('one line\r\n', 'no line end', 'x\r\n0A}', '\r\n0A}\r\n', 'DIR <-- \aCommand not found\r\n', 'TCPIPS-END-00000000 <-- \aInvalid command\r\n0A}', ''.join(f'{k:5d} ' + 'abcdefghij' * 5 + '\r\n' for k in range(1700)))):
        open(f'{host(NET)}/T{i}.TXT', 'w', newline='').write(text); t0 = time.time(); r = run(f'TYPE {NET}:T{i}.TXT'); check(r[0] == 0 and r[1].decode().strip('\r\n') == text.replace('\a', '').strip('\r\n'), f'TYPE of {text[:44]!r}: {len(text)} bytes, {time.time() - t0:.1f} s', f'{r[0]} {r[1][-200:]} {r[2]}')
    r = run(f'{NET}:\\DIR T1.TXT\\TYPE T0.TXT'); check(r[0] == 0 and b'T1      .TXT' in r[1] and b'one line' in r[1], 'three commands in one line, on another drive', str(r))
    r = run('TYPE T0.TXT'); check(b'File not found' in r[1], 'the next one starts on A: again', str(r)); r = run('\\\\ TYPE  E:T0.TXT'.replace('E', NET)); check(r[0] == 0 and r[1].startswith(b'one line'), 'blanks and separators before it', str(r))
    os.makedirs(f'{host(NET)}/EXD'); open(f'{host(NET)}/EXD/IN.TXT', 'w').write('in it'); r = run(f'CD {NET}:\\EXD'); r2 = run(f'TYPE {NET}:IN.TXT'); r3 = run(f'CD {NET}:/ \\TYPE {NET}:T0.TXT'); check(r[0] == 0 and r2[1].startswith(b'in it') and r3[1].startswith(b'one line'), 'CD with a path as the last command, and as the first', f'{r} {r2} {r3}')
    r = run(f'NOTTHERE\\TYPE {NET}:T0.TXT'); check(r[0] == 127 and b'one line' not in r[1], 'a wrong one cancels those after it', str(r))
    long = f'TYPE {NET}:T0.TXT;' + 'X' * (120 - len(f'TYPE {NET}:T0.TXT;')); r = run(long); check(len(long) == 120 and r[0] is not None and b'END-' not in r[1], 'a command of 120 characters', str(r)); r2 = run(long + 'X'); r3 = run('DIR\x07'); r4 = run('  \\ ')
    check(all(x[0] == 255 and not x[1] for x in (r2, r3, r4)) or all(x[0] not in (0, None) and not x[1] for x in (r2, r3, r4)), 'one of 121, one with a control character and an empty one: refused', f'{r2} {r3} {r4}')
    r = run(f'TYPE {NET}:T0.TXT', '-tt'); check(r[0] == 0 and r[1].startswith(b'one line'), 'with a terminal', str(r)); r = run(f'TYPE {NET}:T0.TXT', user='JO', password='PW', stdin=b'DIR\r' * 5000); r2 = run(f'TYPE {NET}:T0.TXT')
    check(r[1] == r2[1] and r2[0] == 0, 'input for it goes nowhere, not to the next command either', f'{r} {r2}')
    c.flush(); c.send('\r'); o = c.until(PROMPT.search, 20, 'the prompt of AP 3'); check(True, 'in between the machine has its console on AP 3'); c.send('DELETE X'); time.sleep(0.5); r = run(f'TYPE {NET}:T0.TXT'); check(r[1].startswith(b'one line'), 'a line half typed there is not executed', str(r))
    s = Sftp(); r = run(f'DIR {PROG}TYPE.CMD'); check(r[0] == 0 and LOCAL in s.ls('/'), 'while a user has SFTP'); s.quit()

    say('--- exec: too much at once')
    def later(command, name): t = threading.Thread(target=lambda: got.__setitem__(name, run(command, name=name, timeout=100)), daemon=True); t.start(); return t
    got = {}; t = later(f'TYPE {NET}:T6.TXT', 'big'); time.sleep(0.8); u, m = ssh('look'); r = run('DATE'); t.join(); check(r[0] == 126 and 'No processor is free' in r[2] and not r[1], 'one more command than APs: status 126', str(r)); check(got['big'][0] == 0 and len(got['big'][1]) > 98000, 'the first goes on', str(got['big'][0]))
    check('runs a command of TEST' in m, 'the menu shows it', m); u.close(); u = ssh('t', 3, 'JO', 'PW'); r = run('DATE'); check(r[0] == 126, 'a user has the AP: 126', str(r)); u.close(); time.sleep(1); r = run('DATE'); check(r[0] == 126, 'or has left it detached: 126', str(r))
    u, m = ssh('t', None, 'JO', 'PW'); u.send('R 3\r'); u.menu(); u.close(); r = run('DATE'); check(r[0] == 0, 'given back: it works again', str(r))

    say('--- exec: the client goes')
    def gone(command, seconds):
        q = subprocess.Popen(ssh_args('TEST', tty=None) + [command], env=ssh_env('Secret1', 'gone'), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True); clients.append(q); time.sleep(seconds); alive = q.poll() is None; q.kill(); q.wait(); return alive
    def again(seconds):
        t0 = time.time()
        while time.time() - t0 < seconds:
            r = run('DATE')
            if r[0] == 0: return time.time() - t0
            time.sleep(0.5)
        return None
    x = gone(f'TYPE {NET}:T6.TXT', 1.5); t = again(30); check(x and t is not None, f'in the middle of output: stopped, the AP is free after {t and round(t, 1)} s')
    open(f'{host(NET)}/D1.TXT', 'w').write('x'); open(f'{host(NET)}/D2.TXT', 'w').write('x'); x = gone(f'DELETE {NET}:D?.TXT', 3); t = again(30); check(x and t is not None and os.path.exists(f'{host(NET)}/D1.TXT') and os.path.exists(f'{host(NET)}/D2.TXT'), f'in a question that nobody answers: nothing is deleted, free after {t and round(t, 1)} s', f'{x} {t}')
    x = gone(f'{PROG}SPIN386', 3); time.sleep(8); r = run('DATE'); check(x and r[0] == 126, 'a program that does not listen keeps the AP', str(r)); o = p.s(); p.out += o; check('AP 3 does not stop the command of TEST' in p.out + a.read(0.5), 'the console says so', o)
    o = b.cmd(f'{PROG}PCSRESET 3'); t = again(60); check(t is not None, f'after PCSRESET it is free, {t and round(t, 1)} s', o)
    got = {}; t = later(f'{PROG}SPIN386', 'spin'); time.sleep(3); b.cmd(f'{PROG}PCSRESET 3'); t.join(30); check('spin' in got and got['spin'][0] == 1 and b'SPINNING' in got['spin'][1], 'PCSRESET under a client that waits: status 1', str(got)); again(60)
    got = {}; t = later(f'{PROG}SPIN386', 'long'); t.join(100); check(got.get('long', (None, b''))[0] == 0 and b'SPIN DONE' in got['long'][1], 'one that says nothing for 50 s ends as it should', str(got))
    o = p.s(); say('     ' + re.search(r'TCPIP: commands .*', o)[0]); t = later(f'TYPE {NET}:T6.TXT', 'end'); time.sleep(1.5); p.q(); t.join(20); check('end' in got and got['end'][0] not in (0, None), 'Q while a command runs: the client is told', str(got.get('end'))[-300:]); gets_back(c, 'TCPIPS.386 has ended')

    say('--- exec: two APs')
    p = Secure(a, base + f'EXEC 2 3\r\nAUTHKEYS {NET}:NOKEYS.TXT\r\n'); p.until(READY); p.until('host key 256'); got = {}; ts = [later(f'TYPE {NET}:T6.TXT', 'x'), later(f'DIR {PROG}TYPE.CMD\\TYPE {NET}:T6.TXT', 'y')]; [t.join() for t in ts]
    check(all(got[k][0] == 0 and len(got[k][1]) > 98000 for k in 'xy') and b'TYPE    .CMD' in got['y'][1] and b'TYPE    .CMD' not in got['x'][1], 'EXEC alone, two commands at once', str([(k, v[0], len(v[1])) for k, v in got.items()]))
    r = ssh_try('TEST', 'Secret1', stdin=b'q\r'); check(r[0] not in (0, None) and not r[1], 'without an SSH line there is no menu', str(r)); r = ssh_try('TEST', 'Secret1', '-s', command=('sftp',)); check(r[0] not in (0, None) and not r[1], 'and without SFTP no files', str(r)); p.q()

# ---- sftp ----------------------------------------------------------------------
# The SFTP server of TCPIPS.386: OpenSSH's sftp and scp, PuTTY's psftp if it is there or PSFTP
# names it, and requests made here, among them those of WinSCP in its order. What WinSCP
# sends was read in its source (SftpFileSystem.cpp); the program itself runs on Windows only.
PSFTP = os.environ.get('PSFTP') or shutil.which('psftp')
SFTP_USERS, SFTP_FILES, SFTP_LISTS = 4, 4, 2
WINSCP_BLOCK = 4064                     # what fits into a channel packet of 4096, a multiple of 16
(INIT, OPEN, CLOSE, READ, WRITE, LSTAT, FSTAT, SETSTAT, FSETSTAT, OPENDIR, READDIR, REMOVE, MKDIR, RMDIR, REALPATH, STAT, RENAME, READLINK, SYMLINK) = (1, *range(3, 21))
OK, EOF, NOFILE, DENIED, FAILURE, BAD, UNSUPPORTED = 0, 1, 2, 3, 4, 5, 8
FR, FW, FA, FC, FT, FX = 1, 2, 4, 8, 16, 32
S = lambda b: struct.pack('>I', len(b)) + b
U = lambda *n: b''.join(struct.pack('>I', x) for x in n)
Q = lambda n: struct.pack('>Q', n)
NOATTR = U(0)

class Sftp:
    """The subsystem over OpenSSH's ssh. send() does not wait, so requests can be sent ahead"""
    def __init__(self, user='TEST', password='Secret1', *more, name='sftp', init=True):
        self.err = f'{RUN}/{name}.err'
        self.p = subprocess.Popen(ssh_args(user, *more, '-s', tty=None) + ['sftp'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=open(self.err, 'w'), env=ssh_env(password, name), start_new_session=True)
        clients.append(self.p); self.n, self.buf, self.got, self.over = 100, b'', {}, False
        if init:
            self.raw(U(5) + bytes([1]) + U(3)); r = self.packet(60)
            if r is None or r[0] != 2: raise Hang(f'no SFTP: {r} {self.error()}')
            self.version = r[1:]
    def error(self): return open(self.err).read()[-300:]
    def raw(self, data):
        """Write, and meanwhile take what comes"""
        fd = self.p.stdin.fileno(); os.set_blocking(fd, False)
        while data:
            r, w, _ = select.select([self.p.stdout], [fd], [], 60)
            if not r and not w: raise Hang('the server takes no more requests')
            if r: self.take()
            if w:
                try: data = data[os.write(fd, data[:65536]):]
                except BlockingIOError: pass
            if self.over: raise Hang(f'the server has ended it: {self.error()}')
    def take(self):
        d = os.read(self.p.stdout.fileno(), 1 << 20); self.buf += d; self.over = not d
    def packet(self, seconds=60):
        end = time.time() + seconds
        while True:
            if len(self.buf) >= 4 and len(self.buf) >= 4 + (n := struct.unpack('>I', self.buf[:4])[0]): r, self.buf = self.buf[4:4 + n], self.buf[4 + n:]; return r
            if self.over or time.time() > end: return None
            if select.select([self.p.stdout], [], [], 0.2)[0]: self.take()
    def send(self, kind, body):
        self.n += 1; self.raw(U(5 + len(body)) + bytes([kind]) + U(self.n) + body); return self.n
    def reply(self, n, seconds=60):
        while n not in self.got:
            r = self.packet(seconds)
            if r is None: raise Hang(f'no answer to {n}: {self.error()}')
            self.got[struct.unpack('>I', r[1:5])[0]] = (r[0], r[5:])
        return self.got.pop(n)
    def ask(self, kind, body, seconds=60): return self.reply(self.send(kind, body), seconds)
    def code(self, kind, body, seconds=60):
        """The status, or -type for another answer"""
        t, d = self.ask(kind, body, seconds); self.said = d[8:8 + struct.unpack('>I', d[4:8])[0]].decode() if t == 101 else ''
        return struct.unpack('>I', d[:4])[0] if t == 101 else -t
    def open(self, path, flags, attrs=NOATTR):
        t, d = self.ask(OPEN, S(path.encode()) + U(flags) + attrs)
        if t == 102: return d
        self.said = d[8:-4].decode(); return struct.unpack('>I', d[:4])[0]
    def write(self, h, at, data): return self.send(WRITE, h + Q(at) + S(data))
    def close(self, h): return self.code(CLOSE, h)
    def attrs(self, path, kind=LSTAT):
        """(length, mode, date) or a status"""
        t, d = self.ask(kind, path if kind == FSTAT else S(path.encode()))
        return parse_attrs(d)[0] if t == 105 else struct.unpack('>I', d[:4])[0]
    def path(self, path):
        t, d = self.ask(REALPATH, S(path.encode())); n = struct.unpack('>II', d[:8])
        return d[8:8 + n[1]].decode() if t == 104 and n[0] == 1 else n[0]
    def ls(self, path):
        t, h = self.ask(OPENDIR, S(path.encode()))
        if t != 102: return struct.unpack('>I', h[:4])[0]
        out = {}
        while True:
            t, d = self.ask(READDIR, h)
            if t != 104:
                if d[:4] != U(1): raise Hang(f'a list ends with {d!r}')
                break
            n, d = struct.unpack('>I', d[:4])[0], d[4:]
            for _ in range(n):
                k = struct.unpack('>I', d[:4])[0]; name, d = d[4:4 + k].decode(), d[4 + k:]; k = struct.unpack('>I', d[:4])[0]; line, d = d[4:4 + k].decode(), d[4 + k:]; a, d = parse_attrs(d); out[name] = (*a, line)
            if d: raise Hang(f'NAME has {len(d)} bytes too many')
        self.close(h); return out
    def get(self, path, block=32768, ahead=16):
        h = self.open(path, FR)
        if isinstance(h, int): return h
        out, at, q = b'', 0, []
        while True:
            while len(q) < ahead: q.append(self.send(READ, h + Q(at) + U(block))); at += block
            t, d = self.reply(q.pop(0))
            if t != 103: break
            if len(d) - 4 < block: out += d[4:]; break
            out += d[4:]
        for n in q: self.reply(n)
        self.close(h); return out
    def put(self, path, data, flags=FW | FC | FT, block=32768):
        h = self.open(path, flags)
        if isinstance(h, int): return h
        r = [self.write(h, i, data[i:i + block]) for i in range(0, len(data), block)]; r = [self.reply(n)[1][:4] for n in r]
        bad = [x for x in r if x != U(0)]; e = self.close(h)
        return struct.unpack('>I', bad[0])[0] if bad else e
    def quit(self): self.p.stdin.close(); r = self.p.wait(20); self.p.stdout.close(); return r
    def kill(self): self.p.kill(); self.p.wait()

def parse_attrs(d):
    f, d = struct.unpack('>I', d[:4])[0], d[4:]; size = mode = date = None
    if f & 1: size, d = struct.unpack('>Q', d[:8])[0], d[8:]
    if f & 2: d = d[8:]
    if f & 4: mode, d = struct.unpack('>I', d[:4])[0], d[4:]
    if f & 8: date, d = struct.unpack('>I', d[4:8])[0], d[8:]
    return (size, mode, date), d

def winscp_put(x, path, data, stop=None, attrs=U(4 | 8, 0o644, 1000000000, 1000000000)):
    """An upload as WinSCP does it with its default settings: 100 KB and more with a name
    that ends in .filepart. stop: 'cancel', 'cut' or 'before rename'. Returns the steps with an error."""
    size, bad, big = U(1) + Q(len(data)), [], len(data) >= 100 * 1024
    def want(what, got, *good):
        if got not in good: bad.append(f'{what}: {got} {x.said if hasattr(x, "said") else ""}')
    real, there, at, h = path, False, 0, None
    if big:
        there = isinstance(x.attrs(path), tuple); real = path + '.filepart'; part = x.attrs(real)
        if isinstance(part, tuple):
            at = part[0]
            if at > len(data): want('REMOVE of the part', x.code(REMOVE, S(real.encode())), OK); at = 0
        else: want('LSTAT of the part', part, NOFILE)
        h = x.open(real, FW | FC | (0 if at else FT), size)
    else:
        h = x.open(path, FW | FC | FX, size)
        if h == FAILURE: there = True; want('LSTAT of what exists', isinstance(x.attrs(path), tuple), True); h = x.open(path, FW | FC | FT, size)      # after asking the user
    if isinstance(h, int): return [f'OPEN: {h} {x.said}']
    end = len(data) if stop in (None, 'before rename') else len(data) // 2; first = at
    q = [x.write(h, i, data[i:min(end, i + WINSCP_BLOCK)]) for i in range(at, end, WINSCP_BLOCK)]
    if stop == 'cut': return bad
    q.append(x.send(CLOSE, h)); late = x.send(SETSTAT, S(path.encode()) + attrs) if not big and stop is None else None
    for n in q: want(f'answer {n - q[0]}', x.reply(n)[1][:4], U(0))
    if bad: return bad                                          # it says so and stops
    if stop == 'cancel':
        if not big: want('REMOVE after a cancel', x.code(REMOVE, S(path.encode())), OK)
        return bad
    if big:
        if there: want('REMOVE of the old file', x.code(REMOVE, S(path.encode())), OK)
        if stop: return bad
        want('RENAME', x.code(RENAME, S(real.encode()) + S(path.encode())), OK); late = x.send(SETSTAT, S(path.encode()) + attrs)
    want('SETSTAT', x.reply(late)[1][:4], U(0)); x.resumed = first
    return bad

def sftp_run(batch, *more, user='TEST', password='Secret1', timeout=300, args=()):
    """OpenSSH's sftp with these commands: (status, output, errors)"""
    a = ssh_args(user, tty=None); a = ['sftp', '-o', 'BatchMode=no', '-b', '-', *args] + [('-P' if x == '-p' else x) for x in a[1:-1] if x not in ('-F', '-l', '-e', 'none', user)]
    a += ['-F', 'none', f'{user}@127.0.0.1']
    p = subprocess.run([x for x in a], input='\n'.join(batch).encode() + b'\n', capture_output=True, env=ssh_env(password, 'sftprun'), timeout=timeout, start_new_session=True)
    return p.returncode, p.stdout.decode(), p.stderr.decode()

def scp_run(*w, user='TEST', timeout=300):
    a = [('-P' if x == '-p' else x) for x in ssh_args(user, tty=None)[1:-1] if x not in ('-F', '-l', '-e', 'none', user)]
    p = subprocess.run(['scp', '-F', 'none', '-o', 'BatchMode=no', *a, *(x.replace('R:', f'{user}@127.0.0.1:') for x in w)], capture_output=True, env=ssh_env('Secret1', 'scp'), timeout=timeout, start_new_session=True)
    return p.returncode, p.stderr.decode()

def sftp_counts(p):
    o = p.s(); p.out += o; m = re.search(r'SFTP users (\d+), since the start (\d+), refused (\d+), files sent (\d+), received (\d+), given up (\d+)\n', o)
    return dict(zip(('users', 'begun', 'refused', 'sent', 'received', 'lost'), map(int, m.groups()))) if m else {}

def sftp_config(a, mac, base):
    say('--- sftp: the config file')
    for bad, why in (('SFTP 0', 'expected SFTP'), ('SFTP X', 'expected SFTP'), ('SFTP 80', 'expected SFTP'), ('SFTP 65535', 'expected SFTP'), ('SFTP 2222 2', 'expected SFTP'), ('SFTP 2222\r\nSSH 2223 2', 'have the same port'), ('SSH 2222 2\r\nSFTP 22', 'have the same port')):
        open(f'{host(NET)}/RB.CFG', 'w', newline='').write(SETUP + bad + '\r\n'); o = a.cmd(f'{PROG}TCPIPS {NET}:RB.CFG'); check(why in o, f'{bad!r} is refused', o[-200:])
    open(f'{host(NET)}/RB.CFG', 'w', newline='').write(SETUP + 'SFTP 50022\r\nFTP\r\n'); o = a.cmd(f'{PROG}TCPIPS {NET}:RB.CFG'); check('has a port of the FTP data' in o, 'a port that FTP has is refused', o[-200:])
    port = lambda n: netpeer.TCP(peer, mac, TELNET_IP, port=n)
    for what, config, why in (('no HOSTKEY line', f'USERS {NET}:USERS.TXT\r\nSFTP\r\n', 'SFTP is OFF: it needs a HOSTKEY'), ('no users', f'USERS {NET}:NOUSERS.TXT\r\nHOSTKEY {LOCAL}:{SSHKEY}\r\nSFTP\r\n', 'SFTP is OFF: ')):
        p = Secure(a, config); p.until(READY); time.sleep(0.5); closed = port(22).connect(); p.q(); check(closed == 'refused' and why in p.out and 'SFTP on port' not in p.out, f'{what}: SFTP is off, port 22 closed', f'{closed} {p.out}')
    for line in ('SFTP 2222\r\nSSH 2 3\r\n', 'SSH 2222 2 3\r\nSFTP\r\n', 'SFTP 2222\r\n'):
        p = Secure(a, base + line); p.until(READY); time.sleep(0.5); e = port(2222).connect(), port(22).connect(); p.q(); check(e == ('', 'refused') and f'SFTP on port 2222 for the users in {NET}:USERS.TXT, {SFTP_USERS} at once\n' in p.out and ('SSH on port 2222' in p.out) == ('SSH' in line), f'{line!r}: one port for both', f'{e} {p.out}')
    p = Secure(a, base + 'SSH 2 3\r\n'); p.until(READY); p.until('host key 256'); r = ssh_try('TEST', 'Secret1', '-s', command=('sftp',)); o = p.s(); p.q(); check(r[0] == 255 or r[0] == 1 and not r[1], 'without an SFTP line there is none', str(r)); check('SFTP' not in p.out + o, 'and nothing speaks of it', p.out + o)
    p = Secure(a, base + 'SFTP\r\n'); p.until(READY); p.until('host key 256')
    x = Sftp(); check(sorted(x.ls('/'))[0] == 'A', 'SFTP alone, without any AP'); r = ssh_try('TEST', 'Secret1', timeout=30); check(r[0] not in (0, None) and b'AP' not in r[1], 'then there is no shell', str(r)); check(x.path('.') == '/', 'and SFTP goes on'); x.quit()
    r, o, e = sftp_run(['ls'], password='wrong'); check(r == 255 and not o.count('A'), 'a wrong password gets nothing', f'{r} {o} {e}')
    r, o, e, n = ssh_try('TEST', 'Secret1', '-s', command=('sftpx',)); check(r not in (0, None) and not o, 'another subsystem is refused', f'{r} {o} {e}'); p.q()

def sftp_zone(a, base):
    say('--- sftp: TIMEZONE, for the dates of SFTP and MDTM')
    paths = f'/{LOCAL}/ZONE.DAT', f'/{NET}/ZONE.DAT'; shown = {}
    for line in ('', '-5', '-5 US', '+5:30', '1 eu'):
        p = Secure(a, base + f'SFTP\r\nFTP {A.ether + 9} 127.0.0.1\r\n' + (f'TIMEZONE {line}\r\n' if line else '')); p.until(READY); p.until('host key 256'); x = Sftp()
        if not line: [x.put(f, b'zone') for f in paths]
        f = Ftp(); shown[line] = [(x.attrs(q)[2], f.says(f'MDTM {q}')) for q in paths]; f.quit()
        if line == '1 eu': [x.code(REMOVE, S(q.encode())) for q in paths]
        x.quit(); p.q(); check(('TCPIP: time zone UTC' in p.out) == bool(line), f'TIMEZONE {line}: ' + next((l for l in p.out.split('\n') if 'time zone' in l), 'nothing is said'), p.out)
    local = [datetime.fromtimestamp(t, timezone.utc).replace(tzinfo=None) for t, _ in shown['']]
    for line, zone in (('', timezone.utc), ('-5', timezone(timedelta(hours=-5))), ('-5 US', ZoneInfo('America/New_York')), ('+5:30', timezone(timedelta(hours=5, minutes=30))), ('1 eu', ZoneInfo('Europe/Berlin'))):
        want = [int(t.replace(tzinfo=zone).timestamp()) for t in local]
        check(shown[line] == [(t, f'213 {datetime.fromtimestamp(t, timezone.utc):%Y%m%d%H%M%S}') for t in want], f'TIMEZONE {line}: SFTP and MDTM give the right time on {LOCAL} and {NET}', f'{shown[line]} {want}')

def sftp_requests():
    say('--- sftp: requests')
    x = Sftp(); L, N, C = f'/{LOCAL}', f'/{NET}', f'/{CPM}'
    check(x.version == U(3), 'version 3, no extensions', repr(x.version))
    for a, b in (('.', '/'), ('', '/'), ('/', '/'), ('a', '/A'), (f'{L.lower()}/x/../y.txt', f'{L}/Y.TXT'), ('/a:', '/A'), (L + '/', L), ('/../../a', '/A'), ('/Z', NOFILE), (f'{L}/toolongname.txt', FAILURE), (f'{L}/big.dat.filepart', f'{L}/BIG.DAT.filepart')): check(x.path(a) == b, f'REALPATH {a!r}: {b}', str(x.path(a)))
    r = x.attrs('/'); d = x.attrs(L); check(r[1] == d[1] == 0o40755, 'the list of drives and a drive are directories', f'{r} {d}'); r = x.ls('/'); check({LOCAL, NET, CPM} <= set(r) and all(v[1] == 0o40755 and v[3][0] == 'd' for v in r.values()), 'OPENDIR /', str(r))
    a = x.attrs(f'{L}/ro.txt'); check(a[:2] == (14, 0o100444) and x.attrs(f'{L}/ro.txt', STAT) == a, 'LSTAT and STAT of a read-only file', str(a))
    for p in (f'{L}/NOFILE.TXT', f'{L}/NODIR/X', '/P/X', '/Z/X', f'{L}/a name that is much too long', f'{L}/X.TXT.filepart', f'{L}/A*.TXT', f'{L}/\xe4.TXT', 'X' * 200, f'{L}/' + 'D/' * 100): check(x.attrs(p) == NOFILE, f'LSTAT {p[:40]!r}: no such file', str(x.attrs(p)))
    for k in (REMOVE, RMDIR): check(x.code(k, S(f'{L}/NOFILE.TXT'.encode())) == NOFILE, 'and it cannot be deleted')
    check(x.ls(f'{L}/NODIR') == NOFILE and x.ls(f'{L}/RO.TXT') == FAILURE, 'OPENDIR of nothing and of a file')
    for p, f, want in ((f'{L}/NOFILE.TXT', FR, NOFILE), (f'{L}/NOFILE.TXT', FW, NOFILE), (f'{L}/NOFILE.TXT', FR | FW | FC, UNSUPPORTED), (f'{L}/NOFILE.TXT', 0, UNSUPPORTED), (f'{L}/RO.TXT', FW | FC | FT, DENIED), (f'{L}/RO.TXT', FW, DENIED), (f'{L}/RO.TXT', FW | FC | FX, FAILURE), (L, FR, FAILURE), (L, FW | FC, FAILURE), ('/', FW | FC, FAILURE),
                       ('/X', FW | FC, NOFILE), (f'{L}/long name.text', FW | FC, FAILURE), (f'{L}/NODIR/X', FW | FC, NOFILE), (f'{L}/RO.TXT.filepart', FW | FC | FT, DENIED), (f'{L}/X.TXT.filepart', FR, NOFILE), (f'{L}/X.TXT.filepart', FW, NOFILE), (f'{L}/.filepart', FW | FC, FAILURE)):
        h = x.open(p, f); check(h == want, f'OPEN {p} with {f}: {want}', f'{h} {x.said}')
    data = os.urandom(5000); check(x.put(f'{L}/T1.DAT', data) == OK and x.get(f'{L}/t1.dat') == data, 'write and read')
    h = x.open(f'{L}/T1.DAT', FR); check(x.attrs(h, FSTAT)[0] == 5000 and x.attrs(h, FSTAT)[2] == x.attrs(f'{L}/T1.DAT')[2], 'FSTAT'); now = x.attrs(f'{L}/T1.DAT')[2]; check(now and abs(now - time.time()) < 86400, f'a new file has the date of now: {time.time() - (now or 0):.0f} s ago by our clock', str(now))
    for at, n in ((0, 1), (127, 2), (128, 128), (4999, 100), (1000, 4000), (0, 100000)): t, d = x.ask(READ, h + Q(at) + U(n)); check(t == 103 and d[4:] == data[at:at + n], f'READ {n} at {at}', f'{t} {len(d)}')
    check([x.code(READ, h + Q(at) + U(10)) for at in (5000, 6000, 1 << 33)] == [EOF] * 3, 'READ behind the end: EOF'); check(x.ask(READ, h + Q(0) + U(0)) == (103, U(0)), 'READ of nothing')
    check(x.code(WRITE, h + Q(0) + S(b'x')) == FAILURE and x.close(h) == OK and x.close(h) == FAILURE and x.code(READ, h + Q(0) + U(10)) == FAILURE, 'WRITE to a file opened to read, and a handle that is closed')
    n = lambda: sorted(k for k in x.ls(L) if k.startswith('$FTP$') or 'filepart' in k)
    h = x.open(f'{L}/T1.DAT', FW | FC | FT); x.reply(x.write(h, 0, b'new')); check(x.get(f'{L}/T1.DAT') == data and len(n()) == 1, 'until CLOSE the old file is there', str(n())); check(x.code(WRITE, h + Q(50) + S(b'x')) == FAILURE and x.code(WRITE, h + Q(3) + S(b'x')) == FAILURE and x.close(h) == FAILURE and x.get(f'{L}/T1.DAT') == data and not n(), 'a gap: refused, and the old file stays', x.said)
    h = x.open(f'{L}/T1.DAT', FW); x.reply(x.write(h, 1000, b'ABC')); check(x.close(h) == OK and x.get(f'{L}/T1.DAT') == data[:1000] + b'ABC' + data[1003:], 'writing in the middle without TRUNC changes only that')
    h = x.open(f'{L}/T1.DAT', FW | FC); x.reply(x.write(h, 0, b'short')); check(x.code(FSETSTAT, h + U(1) + Q(5)) == OK and x.close(h) == OK and x.get(f'{L}/T1.DAT') == b'short', 'FSETSTAT with the length cuts it, as scp does')
    h = x.open(f'{L}/T1.DAT', FW); x.reply(x.write(h, 5, b'er')); check(x.close(h) == OK and x.get(f'{L}/T1.DAT') == b'shorter', 'written on from its end'); h = x.open(f'{L}/T1.DAT', FW | FA); x.reply(x.write(h, 0, b' now')); check(x.close(h) == OK and x.get(f'{L}/T1.DAT') == b'shorter now', 'APPEND')
    h = x.open(f'{L}/T1.DAT', FW); check(x.close(h) == OK and x.get(f'{L}/T1.DAT') == b'shorter now', 'opened and closed: nothing happens'); h = x.open(f'{L}/T1.DAT', FW | FC | FT); check(x.close(h) == OK and x.get(f'{L}/T1.DAT') == b'', 'with TRUNC it is empty')
    d0 = x.attrs(f'{L}/T1.DAT'); check(x.code(SETSTAT, S(f'{L}/T1.DAT'.encode()) + U(4 | 8, 0o600, 1, 1)) == OK and x.attrs(f'{L}/T1.DAT') == d0, 'SETSTAT of permissions and dates: accepted, nothing happens'); check(x.code(SETSTAT, S(f'{L}/T1.DAT'.encode()) + U(1) + Q(9)) == UNSUPPORTED and x.code(SETSTAT, S(f'{L}/NO.DAT'.encode()) + U(4, 0o600)) == NOFILE, 'SETSTAT of a length, and of nothing')
    for k, body, want in ((READLINK, S(f'{L}/T1.DAT'.encode()), UNSUPPORTED), (SYMLINK, S(b'/A/X') + S(b'/A/Y'), UNSUPPORTED), (200, S(b'posix-rename@openssh.com') + S(b'/A/X') + S(b'/A/Y'), UNSUPPORTED), (77, b'', UNSUPPORTED), (OPEN, b'', BAD), (OPEN, S(b'/A/X'), BAD), (CLOSE, b'', BAD), (CLOSE, S(b'abcdefgh'), BAD), (READ, S(b'abcd'), BAD), (WRITE, b'', BAD), (WRITE, S(b'abcd') + Q(0) + U(5) + b'abc', BAD),
                          (WRITE, S(b'abcd') + Q(0) + U(1) + b'abc', BAD), (LSTAT, U(0xFFFFFFFF) + b'x', NOFILE), (MKDIR, b'', FAILURE), (RENAME, S(b'/A/X'), BAD), (READDIR, S(b'abcd'), FAILURE), (REMOVE, S(b'x' * 5000), FAILURE), (WRITE, S(b'abcd') + Q(0) + S(bytes(100000)), FAILURE)):
        r = x.code(k, body); check(r == want, f'request {k} with {len(body)} bytes {body[:20]!r}: status {want}', f'{r} {x.said}')
    hs = [x.open(f'{L}/T1.DAT', FR) for _ in range(SFTP_FILES)]; check(not any(isinstance(h, int) for h in hs) and x.open(f'{L}/T1.DAT', FR) == FAILURE, f'{SFTP_FILES} open files, no more', x.said); [x.close(h) for h in hs]
    hs = [x.ask(OPENDIR, S(L.encode())) for _ in range(SFTP_LISTS + 1)]; check([h[0] for h in hs] == [102] * SFTP_LISTS + [101], f'{SFTP_LISTS} open directories, no more', str(hs)); [x.close(h[1]) for h in hs[:-1]]
    check(x.code(RENAME, S(f'{L}/T1.DAT'.encode()) + S(f'{L}/RO.TXT'.encode())) == FAILURE, 'RENAME over a file: refused', x.said); check(x.code(RENAME, S(f'{L}/T1.DAT'.encode()) + S(f'{L}/t2.dat'.encode())) == OK and x.attrs(f'{L}/T2.DAT')[0] == 0 and x.code(REMOVE, S(f'{L}/T2.DAT'.encode())) == OK, 'RENAME, REMOVE')
    k = [x.code(c, S(f'{L}/{f}'.encode())) for f in (SSHKEY, SED, 'TCPIPS.$$$') for c in (LSTAT, REMOVE)]; o = x.open(f'{L}/{SSHKEY}', FR), x.open(f'{L}/{SED}', FW | FC | FT), x.open(f'{L}/{SSHKEY}.filepart', FW | FC | FT), x.code(RENAME, S(f'{L}/RO.TXT'.encode()) + S(f'{L}/{SSHKEY}'.encode()))
    check(k[:4] == [DENIED] * 4 and o == (DENIED,) * 4 and not {SSHKEY, SED} & set(x.ls(L)), 'the host key and the seed: refused, and not in the list', f'{k} {o}')
    check(x.quit() == 0, 'the client leaves: status 0', x.error())

def sftp_winscp(mac):
    say('--- sftp: uploads as WinSCP does them')
    x = Sftp(); small, big, other = os.urandom(3000), os.urandom(300000), os.urandom(250001)
    temps = lambda y, d: sorted(k for k in y.ls(f'/{d}') if k.startswith('$FTP$') or 'filepart' in k)
    for drive in (LOCAL, NET, CPM):
        p = f'/{drive}/Win.dat'; P = f'/{drive}/WIN.DAT'
        for what, data in (('a small file', small), ('over it', small[::-1]), ('a large one over it', big), ('a large one over that', other), ('a small one again', small), ('nothing', b'')):
            e = winscp_put(x, p, data); g = differs(x.get(P), data); check(not e and not g and not temps(x, drive), f'{drive}: {what}', f'{e} {g} {temps(x, drive)}')
        x.put(P, small)
        h = x.open(f'{p}.filepart', FW | FC | FT, U(1) + Q(len(big))); [x.reply(x.write(h, i, big[i:i + 4000])) for i in range(0, 20000, 4000)]
        l = x.ls(f'/{drive}'); check(l.get('WIN.DAT.filepart', [0])[0] == 20000 and l['WIN.DAT'][0] == 3000 and not [k for k in l if k[0] == '$'] and x.attrs(f'{p}.FILEPART')[0] == 20000, f'{drive}: the part is in the list and in LSTAT under its name', str(l.get('WIN.DAT.filepart')))
        check(x.code(REMOVE, S(f'{p}.filepart'.encode())) == DENIED and x.code(RENAME, S(f'{p}.filepart'.encode()) + S(b'/A/Y')) == DENIED and x.open(f'{p}.filepart', FW) == FAILURE, 'while it is open it stays that')
        x.close(h); check(x.code(RENAME, S(f'{p}.filepart'.encode()) + S(p.encode())) == FAILURE and x.code(REMOVE, S(f'{p}.filepart'.encode())) == OK and not temps(x, drive) and x.get(P) == small, 'it does not replace a file that is there, and can be deleted')
        e = winscp_put(x, p, big, 'cancel'); check(not e and x.get(P) == small and x.attrs(f'{p}.filepart')[0] == 150000, f'{drive}: cancelled in the middle: the old file and the part', str(e))
        e = winscp_put(x, p, big); check(not e and x.resumed == 150000 and x.get(P) == big and not temps(x, drive), 'then resumed', f'{e} {x.resumed}')
        x.put(P, small); winscp_put(x, p, other, 'cancel'); e = winscp_put(x, p, os.urandom(110000)); check(not e and x.attrs(P)[0] == 110000 and not temps(x, drive), 'or, if the part is longer than the file, sent again', str(e)); x.put(P, small)
        x.put(P, small); winscp_put(x, p, big, 'cancel'); check(x.code(REMOVE, S(P.encode())) == OK and x.attrs(P) == NOFILE, 'the user deletes the old file after a cancel'); x.quit(); time.sleep(1); x = Sftp(); check(x.attrs(P) == NOFILE and not temps(x, drive), 'and it does not come back')
        x.put(P, small)
        for stop in ('cut', 'before rename'):
            y = Sftp('JO', 'PW', name='cut'); e = winscp_put(y, p, big, stop); time.sleep(1); gone = x.attrs(P) == NOFILE; y.kill(); time.sleep(1.5)
            check(not e and gone == (stop != 'cut') and x.get(P) == small and not temps(x, drive), f'{drive}: the client is killed {"in the middle" if stop == "cut" else "between REMOVE and RENAME"}: the old file is there', f'{e} {gone} {temps(x, drive)}')
        y = Sftp('JO', 'PW', name='cut'); check(y.attrs(f'{p}.filepart') == NOFILE and not winscp_put(y, p, big) and x.get(P) == big, 'connected again: it starts from the beginning'); y.quit(); time.sleep(0.5)
        for i in range(6): e = winscp_put(x, f'/{drive}/G{i}.DAT', big[:120000], 'cancel'); check(not e, f'given up {i + 1} times', str(e)) if e else None
        check(len(temps(x, drive)) == SFTP_FILES and not winscp_put(x, p, other) and x.get(P) == other, 'many cancelled uploads do not keep the next from working', str(temps(x, drive)))
        x.quit(); time.sleep(0.5); x = Sftp(); check(not temps(x, drive), 'and leave nothing'); x.code(REMOVE, S(P.encode()))
    x.code(MKDIR, S(f'/{NET}/WIN'.encode()) + NOATTR); q = [winscp_put(x, f'/{NET}/WIN/F{i}.TXT', small[:i * 100]) for i in range(20)]; l = x.ls(f'/{NET}/WIN'); check(not any(q) and [l[f'F{i}.TXT'][0] for i in range(20)] == [i * 100 for i in range(20)], 'a directory with 20 files')
    check(x.code(RMDIR, S(f'/{NET}/WIN'.encode())) == FAILURE and all(x.code(REMOVE, S(f'/{NET}/WIN/{k}'.encode())) == OK for k in l) and x.ls(f'/{NET}/WIN') == {} and isinstance(x.attrs(f'/{NET}/WIN/..'), tuple) and x.code(RMDIR, S(f'/{NET}/WIN'.encode())) == OK, 'and is deleted as WinSCP does it')
    x.quit()

def sftp_files(cons, drive, sizes=FTP_SIZES):
    """OpenSSH's sftp and scp, and psftp, on one drive"""
    dirs = drive != CPM; top = f'/{drive}/SFTPDIR' if dirs else f'/{drive}'; here, back = f'{RUN}/up', f'{RUN}/down'
    say(f'--- sftp: files on {drive}: with sftp, scp{" and psftp" if PSFTP else ""}')
    for d in (here, back): shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    data = {f's{i}.dat': os.urandom(n) for i, n in enumerate(sizes)}
    for n, d in data.items(): open(f'{here}/{n}', 'wb').write(d)
    same = lambda: '; '.join(f'{n}: {e}' for n, d in data.items() if (e := differs(open(f'{back}/{n.upper()}', 'rb').read() if os.path.exists(f'{back}/{n.upper()}') else b'missing', d)))
    r, o, e = sftp_run([f'mkdir {top}'] * dirs + [f'cd {top}', f'lcd {here}', 'mput s*.dat', f'lcd {back}', 'mget S*.DAT', 'ls -l']); m = {x[-1]: x for x in map(LISTED.findall, o.split('\n')) for x in x}
    check(r == 0 and not same() and all(int(m[n.upper()][2]) == len(d) for n, d in data.items()), f'sftp: {len(sizes)} files of 0 to {max(sizes)} bytes go there and back, the same bytes; ls -l', f'{r} {same()} {e[-300:]}')
    if drive == NET: check(not [n for n, d in data.items() if differs(on_host(f'SFTPDIR/{n}'), d)], 'and are the same on the host')
    shutil.rmtree(back); os.makedirs(back); f = [f'{here}/{n}' for n in data]
    r, e = scp_run('-p', *f, f'R:{top}/'); q, e2 = scp_run(*(f'R:{top}/{n.upper()}' for n in data), back); check(r == q == 0 and not same(), 'scp -p over them, and back', f'{r} {q} {same()} {e} {e2}')
    open(f'{here}/short', 'wb').write(b'short'); r, e = scp_run(f'{here}/short', f'R:{top}/S9.DAT'); q, e2 = scp_run(f'R:{top}/S9.DAT', f'{back}/x'); check(r == q == 0 and open(f'{back}/x', 'rb').read() == b'short', 'scp of a short file over a long one', f'{e} {e2}')
    r, o, e = sftp_run([f'cd {top}', f'put -p {here}/s5.dat New.One', 'rename New.One TWO.X', 'ls -1', 'rm TWO.X', 'chmod 644 S1.DAT', f'-put {here}/short toolongname.x', f'-get NOFILE {back}/no', f'-rename S1.DAT S2.DAT', 'pwd']); check(r == 0 and 'TWO.X' in o and top in o, 'put -p, rename, rm, chmod, and errors that it survives', f'{r} {o} {e}')
    r, o, e = sftp_run([f'reput {here}/s11.dat {top}/S9.DAT'] ); say(f'     reput: {r} {e.strip()[-100:]}')
    half = data['s11.dat']; x = Sftp(); x.put(f'{top}/S9.DAT', half[:50000]); x.quit(); r, o, e = sftp_run([f'reput {here}/s11.dat {top}/S9.DAT', f'get {top}/S9.DAT {back}/x']); check(r == 0 and open(f'{back}/x', 'rb').read() == half, 'reput goes on with half a file', f'{r} {o} {e}')
    open(f'{back}/x', 'wb').write(half[:30001]); r, o, e = sftp_run([f'reget {top}/S9.DAT {back}/x']); check(r == 0 and open(f'{back}/x', 'rb').read() == half, 'reget too', f'{r} {o} {e}')
    if dirs:
        shutil.rmtree(f'{RUN}/tree2', ignore_errors=True); os.makedirs(f'{RUN}/tree2/one/two'); [open(f'{RUN}/tree2/{p}', 'wb').write(data[n]) for p, n in (('A.X', 's5.dat'), ('one/B.X', 's9.dat'), ('one/two/C.X', 's3.dat'))]
        r, o, e = sftp_run([f'mkdir {top}/tree', f'put -r {RUN}/tree2/. {top}/tree', f'get -r {top}/tree {back}/tree']); got = {p: open(f'{back}/tree/{p}', 'rb').read() if os.path.exists(f'{back}/tree/{p}') else None for p in ('A.X', 'ONE/B.X', 'ONE/TWO/C.X')}
        check(r == 0 and got == {'A.X': data['s5.dat'], 'ONE/B.X': data['s9.dat'], 'ONE/TWO/C.X': data['s3.dat']}, 'put -r and get -r of a tree', f'{r} {e[-300:]} {[k for k, v in got.items() if v is None]}')
        r, o, e = sftp_run([f'rm {top}/tree/ONE/TWO/C.X', f'rmdir {top}/tree/ONE/TWO', f'rm {top}/tree/ONE/B.X', f'rmdir {top}/tree/ONE', f'rm {top}/tree/A.X', f'rmdir {top}/TREE']); check(r == 0, 'and deleting it', e)
    if PSFTP:
        shutil.rmtree(back); os.makedirs(back)
        p = subprocess.run([PSFTP, '-batch', '-b', '/dev/stdin', '-P', str(A.ether + 11), '-l', 'TEST', '-pw', 'Secret1', '-hostkey', ssh_print, '127.0.0.1'], input='\n'.join([f'cd {top}', f'lcd {here}', 'mput s*.dat', f'lcd {back}', 'mget S*.DAT', 'ls', 'quit', '']).encode(), capture_output=True, env=ssh_env('Secret1', 'psftp'), timeout=300, start_new_session=True)
        check(p.returncode == 0 and not same() and b'S12.DAT' in p.stdout, 'psftp: the same files there and back', f'{p.returncode} {same()} {p.stderr[-300:]} {p.stdout[-300:]}')
    x = Sftp(); x.put(f'/{drive}/ONDISK.DAT', half); o = cons[2].cmd(f'COPY {drive}:ONDISK.DAT {OUT}:ONSFTP{drive}.DAT ;N'); got = on_host(f'ONSFTP{drive}.DAT', OUT); x.code(REMOVE, S(f'/{drive}/ONDISK.DAT'.encode())); x.quit()
    check(got[:len(half)] == half and len(got) <= len(half) + 127, 'another AP reads the same file', f'{len(got)} {o[-100:]!r}')
    r, o, e = sftp_run([f'cd {top}', 'rm S*.DAT', 'ls -1'] + [f'rmdir {top}'] * dirs); x = Sftp(); l = x.ls(f'/{drive}'); x.quit(); check(r == 0 and not [k for k in l if k[0] == '$' or 'SFTPDIR' in k], 'all deleted, no temporary files', f'{r} {e} {list(l)[:20]}')

def sftp_broken(cons, p, tcp):
    say('--- sftp: lost, too much ahead, garbage')
    x = Sftp(); old, big = os.urandom(3000), os.urandom(1 << 20); temps = lambda d: sorted(k for k in x.ls(f'/{d}') if k.startswith('$FTP$'))
    for drive in (LOCAL, NET, CPM):
        P = f'/{drive}/KEEP.DAT'; x.put(P, old)
        for how in ('killed', 'channel closed', 'gone without a word')[:2 + (drive == LOCAL)]:
            r = Relay(tcp()) if how[0] == 'g' else None; y = Sftp('JO', 'PW', *(r.args() if r else ()), name='lost'); h = y.open(P, FW | FC | FT); q = [y.write(h, i, big[i:i + 32768]) for i in range(0, 200000, 32768)]
            for n in q[:-1]: y.reply(n)
            if how == 'killed': y.kill()
            elif r: y.reply(q[-1]); r.vanish(); y.kill(); time.sleep(130)
            else: y.p.stdin.close(); y.p.wait(20)
            time.sleep(1.5); check(x.get(P) == old and not temps(drive), f'{drive}: an upload that is not closed, {how}: the old file', str(temps(drive)))
        z = Ftp(); z.quit()
    n = sftp_counts(p); check(n.get('users') == 1, 'their places are free again', str(n)); x.put(f'/{LOCAL}/BIG.DAT', big)
    y = Sftp('JO', 'PW', name='ahead'); P = f'/{LOCAL}/KEEP.DAT'; hs = [(z, z.open(P, FW | FC | FT), d) for z, d in ((x, b'first' * 99), (y, b'second' * 99))]
    for z, h, d in hs: z.reply(z.write(h, 0, d))
    check([z.close(h) for z, h, d in hs] == [OK, OK] and x.get(P) == b'second' * 99 and not temps(LOCAL), 'two write the same file at once: it is that of the last who closes it'); x.put(P, old)
    h = y.open(f'/{LOCAL}/BIG.DAT', FR); q = [y.send(READ, h + Q(i % 32 << 15) + U(32768)) for i in range(64)] + [y.send(LSTAT, S(b'/A/RO.TXT')) for _ in range(1500)]
    bad = sum(y.reply(n)[1][4:] != big[i % 32 << 15:][:32768] for i, n in enumerate(q[:64])) + sum(y.reply(n)[0] != 105 for n in q[64:]); check(not bad, '64 READs of 32 KB and 1,500 LSTATs ahead: every answer comes', str(bad)); y.close(h)
    y.p.send_signal(signal.SIGSTOP); y.kill()
    # it sends for ever and takes no answer: only its own connection stops
    y = Sftp('JO', 'PW', name='deaf'); fd = y.p.stdin.fileno(); os.set_blocking(fd, False); h = y.open(f'/{LOCAL}/BIG.DAT', FR); one = b''.join(U(9 + len(h) + 8) + bytes([READ]) + U(i) + h + Q(i % 32 << 15) + U(32768) for i in range(200)); sent, t0 = 0, time.time()
    while time.time() < t0 + 5:
        try: sent += os.write(fd, one[sent % len(one):])
        except BlockingIOError: time.sleep(0.1)
    m, lost = peer.ping(MAC, TELNET_IP, 50, 56, os.urandom); t0 = time.time(); ok = x.get(f'/{LOCAL}/BIG.DAT') == big; check(ok and not lost, f'a client that sent {sent} bytes of requests and takes no answers: another gets 1 MB in {time.time() - t0:.1f} s', str(lost[:3]))
    end = time.time() + 90
    while time.time() < end and y.p.poll() is None and sftp_counts(p).get('users') != 1: time.sleep(3)
    check(sftp_counts(p).get('users') == 1, f'and it is given up after {time.time() - end + 90:.0f} s'); y.kill()
    y = Sftp('JO', 'PW', name='half'); y.raw(U(1000) + bytes([OPEN])); t0 = time.time(); y.packet(80); check(y.over and 50 < time.time() - t0 < 75, f'half a request and then nothing: closed after {time.time() - t0:.0f} s'); y.kill(); rnd = random.Random(5)
    for what, data in (('a length of 4 GB', b'\xff' * 100), ('a length of 0', bytes(100)), ('a length of 1 MB', U(1 << 20) + b'\x06' * 100), ('no INIT', U(9) + bytes([LSTAT]) + U(1, 0)), ('INIT of version 2', U(5) + b'\x01' + U(2)), ('HTTP', b'GET / HTTP/1.0\r\n\r\n')):
        y = Sftp('JO', 'PW', name='bad', init=False); y.raw(data); r = y.packet(10); check(r is None and y.over, f'{what}: closed', repr(r)); y.kill()
    y = Sftp('JO', 'PW', name='bad'); y.raw(U(5) + b'\x01' + U(3)); r = y.packet(10); check(r is None and y.over, 'a second INIT: closed', repr(r)); y.kill(); ends = 0
    for i in range(60):
        y = Sftp('JO', 'PW', name='bad'); h = y.open(f'/{LOCAL}/BIG.DAT', FR)
        try:
            for _ in range(30):
                k = rnd.choice((*range(3, 21), 200, rnd.randrange(256))); body = rnd.choice((S(rnd.choice((b'/A/RO.TXT', b'/A', b'/', h[4:], b'/A/X.filepart', bytes(rnd.randrange(256) for _ in range(rnd.randrange(300)))))), b'')) + bytes(rnd.randrange(256) for _ in range(rnd.randrange(60)))
                if k in (REMOVE, RENAME, OPEN, WRITE, MKDIR): body = bytes(b ^ 0x80 for b in body)
                y.send(k, body)
            y.ask(LSTAT, S(b'/'), 20)
        except (Hang, OSError, BlockingIOError): ends += 1
        y.kill()
    check(x.get(f'/{LOCAL}/BIG.DAT') == big and x.attrs('/A/RO.TXT')[0] == 14, f'60 connections with 30 random requests each ({ends} were closed): the server goes on')
    procs[0].send_signal(signal.SIGSTOP); q = x.send(LSTAT, S(f'/{NET}/KEEP.DAT'.encode())); time.sleep(4); procs[0].send_signal(signal.SIGCONT); t, d = x.reply(q); say(f'     4 s without tdfsd: answer {t}'); time.sleep(1); check(x.get(f'/{NET}/KEEP.DAT') == old, 'after 4 s without tdfsd it goes on')
    x.code(REMOVE, S(f'/{LOCAL}/BIG.DAT'.encode())); x.quit()

def sftp_full():
    say('--- sftp: full disks'); big = os.urandom(12 << 20)
    for drive in (LOCAL, CPM):
        x = Sftp(); P = f'/{drive}/KEEP.DAT'; old = x.get(P); t0 = time.time(); e = x.put(P, big); check(e == FAILURE, f'{drive}: an error when it is full, after {time.time() - t0:.0f} s', str(e)); check(x.get(P) == old and not [k for k in x.ls(f'/{drive}') if k[0] == '$'], 'the old file is there, the new one is not')
        e = winscp_put(x, P, big); check(e and x.get(P) == old and x.attrs(f'{P}.filepart') == NOFILE and not [k for k in x.ls(f'/{drive}') if k[0] == '$'], 'and as WinSCP does it', str(e)[-200:])
        check(x.put(P, big[:100000]) == OK and x.get(P) == big[:100000], 'and there is room again'); x.put(P, old); x.quit()

def sftp_limits(p, mac):
    say('--- sftp: how many'); xs = [Sftp(name=f'm{i}') for i in range(SFTP_USERS)]
    r = ssh_try('TEST', 'Secret1', '-s', command=('sftp',)); check(r[0] not in (0, None) and not r[1], f'{SFTP_USERS} at once, the next is refused', str(r)); check(all(x.path('.') == '/' for x in xs), 'the others go on')
    t, m = ssh('t'); check(ap_state(m, 2) == 'free' and ap_state(m, 3) == 'free', 'no AP is used by them, and SSH has a menu', m); t.close(); xs[0].quit(); time.sleep(1); x = Sftp(); check(x.path('.') == '/', 'and gets in when one has left'); x.quit(); [x.quit() for x in xs[1:]]
    time.sleep(1); n = sftp_counts(p); check(n.get('users') == 0 and n.get('refused') == 1, 'nobody is left', str(n))

def sftp_together(cons, mac):
    say('--- sftp: two users with FTP, Telnet, SSH and ping at once')
    x, y, f = Sftp(name='one'), Sftp('JO', 'PW', '-o', 'Ciphers=aes128-ctr', '-o', 'RekeyLimit=300K', name='two'), Ftp(); t, s = telnet('t', 2), ssh('s', 3); bad, count = [], {}
    x.code(MKDIR, S(f'/{LOCAL}/ONE'.encode()) + NOATTR); y.code(MKDIR, S(f'/{NET}/TWO'.encode()) + NOATTR); f.mkd(f'/{NET}/THREE'); end = time.time() + 60
    def user(put, get, name):
        n = 0
        while time.time() < end:
            data = os.urandom(random.randrange(300000))
            try:
                if (e := put(data)): bad.append(f'{name}: {e}')
                if (e := differs(get(), data)): bad.append(f'{name}: {e}')
            except (Hang, ftplib.Error, OSError) as e: bad.append(f'{name}: {e!r}'); return
            n += 1
        count[name] = n
    def term(z):
        n = 0
        while time.time() < end:
            t0 = time.time(); o = z.cmd(f'DIR {PROG}CONTAKE.386', 60); n = max(n, time.time() - t0)
            if '1 FILE' not in o: bad.append(f'{z.name}: {o[-100:]}')
        count[f'slowest DIR {z.name}'] = round(n, 1)
    ts = [threading.Thread(target=user, args=j) for j in ((lambda d: winscp_put(x, f'/{LOCAL}/ONE/SAME.DAT', d), lambda: x.get(f'/{LOCAL}/ONE/SAME.DAT'), 'one'), (lambda d: y.put(f'/{NET}/TWO/SAME.DAT', d), lambda: y.get(f'/{NET}/TWO/SAME.DAT'), 'two'), (lambda d: f.put(f'/{NET}/THREE/SAME.DAT', d) and None, lambda: f.get(f'/{NET}/THREE/SAME.DAT'), 'ftp'))]
    ts += [threading.Thread(target=term, args=(z,)) for z in (t, s)]; [z.start() for z in ts]; ms, lost = [], []
    while any(z.is_alive() for z in ts): m, l = peer.ping(mac, TELNET_IP, 20, 56, os.urandom); ms += m; lost += l
    ms.sort(); check(not bad and count.get('one') and count.get('two') and count.get('ftp'), f'files there and back: {count}', '; '.join(bad[:5])); check(ms and not lost, f'{len(ms)} pings, all answered', str(lost[:5])); say(f'     ping ms: median {ms[len(ms) // 2]:.1f} 99 % {ms[len(ms) * 99 // 100]:.1f} max {ms[-1]:.1f}')
    for z, d in ((x, f'/{LOCAL}/ONE'), (y, f'/{NET}/TWO')): z.code(REMOVE, S(f'{d}/SAME.DAT'.encode())); check(z.code(RMDIR, S(d.encode())) == OK, f'{d} is empty then'); z.quit()
    f.delete(f'/{NET}/THREE/SAME.DAT'); f.rmd(f'/{NET}/THREE'); f.quit(); t.close(); s.close(); wait_state(2, 'detached', 20); wait_state(3, 'detached', 20)

def sftp_speed():
    say('--- sftp: speed, 1 MB alone'); data = os.urandom(1 << 20); open(f'{RUN}/speed', 'wb').write(data)
    for drive in (LOCAL, NET):
        P = f'/{drive}/SPEED.DAT'; f = Ftp(); t0 = time.time(); f.put(P, data); t1 = time.time(); f.get(P); t2 = time.time(); f.quit(); row = [f'FTP in {1024 / (t1 - t0):.0f} out {1024 / (t2 - t1):.0f}']
        for name, cipher in (('gcm', 'aes128-gcm@openssh.com'), ('ctr', 'aes128-ctr')):
            x = Sftp('TEST', 'Secret1', '-o', f'Ciphers={cipher}'); t0 = time.time(); e = winscp_put(x, P, data); t1 = time.time(); ok = x.get(P, WINSCP_BLOCK, 32) == data; t2 = time.time(); g = x.get(P); t3 = time.time(); x.put(P, data); t4 = time.time(); row.append(f'{name}: as WinSCP in {1024 / (t1 - t0):.0f} out {1024 / (t2 - t1):.0f}, 32 KB requests in {1024 / (t4 - t3):.0f} out {1024 / (t3 - t2):.0f}'); check(not e and ok and g == data, f'{drive}: 1 MB with {name}', str(e)); x.code(REMOVE, S(P.encode())); x.quit()
        say(f'     KB/s on {drive}: ' + '; '.join(row))

def test_sftp(cons):
    global MAC
    for f in ('ssh', 'sftp', 'scp', 'ssh-keygen'):
        if not shutil.which(f): raise SystemExit(f'the test sftp needs {f}')
    say(f'--- sftp: TCPIPS.386 on AP 1'); a, b = cons[1], cons[2]
    users(('Test,Secret1,0P,A:,DIR', 'JO,PW,5', 'OPEN,,0')); base = f'USERS {NET}:USERS.TXT\r\nHOSTKEY {LOCAL}:{SSHKEY}\r\nSEED {LOCAL}:{SED}\r\n'
    peer.arp_for = '192.168.0.10'; p = Secure(a, ''); MAC = mac = peer.who_has(TELNET_IP)[0]; p.q(); sftp_config(a, mac, base); sftp_zone(a, base)
    def tcp(port=22): return netpeer.TCP(peer, mac, TELNET_IP, port=port)
    on = base + f'SSH 2 3\r\nSFTP\r\nTELNET 2 3\r\nFTP {A.ether + 9} 127.0.0.1\r\n'; p = Secure(a, on); check(p.until(READY), 'random numbers ready'); p.until('host key 256')
    stop, sent, bad = threading.Event(), [0], []
    def ping_all_the_time():
        while not stop.is_set(): t, x = peer.ping(mac, TELNET_IP, 10, 56, os.urandom); sent[0] += 10; bad.extend(x); time.sleep(0.2)
    pinger = threading.Thread(target=ping_all_the_time, daemon=True); pinger.start()
    sftp_requests(); sftp_winscp(mac)
    for drive in (LOCAL, NET, CPM): sftp_files(cons, drive)
    sftp_limits(p, mac); stop.set(); pinger.join(); check(not bad, f'{sent[0]} pings during all that, all answered', '; '.join(bad[:5]))
    sftp_speed(); sftp_together(cons, mac); sftp_broken(cons, p, tcp); sftp_full()

    say('--- sftp: the end'); out = p.out
    while d := a.read(0.5): out += d
    check(not re.search(r'[^\n -~]', out) and not re.search('(?i:secret)', out), 'the console shows nothing that was typed', out[-500:]); n = ssh_counts(p)[1]; c = sftp_counts(p); say(f'     {n} {c}'); check(n.get('memory', 9) <= 2 and c.get('users') == 0, 'nothing is left of them', f'{n} {c}')
    P = f'/{LOCAL}/KEEP.DAT'; x = Sftp(); old = x.get(P); h = x.open(P, FW | FC | FT); x.reply(x.write(h, 0, b'x' * 50000)); p.q(); check(x.p.wait(20) is not None, 'Q in the middle of an upload: the client ends')
    p = Secure(a, on); p.until('host key 256'); p.until(READY); x = Sftp(); check(x.get(P) == old and not [k for k in x.ls(f'/{LOCAL}') if k[0] == '$'], 'the old file is there, no other is left')
    h = x.open(P, FW | FC | FT); x.reply(x.write(h, 0, b'x' * 50000)); a.send('\x13\x03'); a.until(PROMPT.search, 120, 'the prompt after ^S ^C'); x.kill()
    p = Secure(a, on, 'TEST REKEY 100000\r\n'); p.until('host key 256'); p.until(READY); x = Sftp(); check(x.get(P) == old, 'after ^S ^C in the middle of an upload too'); say(f'     left: {[k for k in x.ls(f"/{LOCAL}") if k[0] == "$"]}')
    data = os.urandom(1 << 20); n = ssh_counts(p)[1]['keys']; ok = not winscp_put(x, P, data) and x.get(P) == data; n = ssh_counts(p)[1]['keys'] - n; check(ok and n >= 8 and not [k for k in x.ls(f'/{LOCAL}') if k[0] == '$'], f'1 MB there and back with new keys every 100,000 bytes: {n} key exchanges; and what was left is gone')
    for d in (LOCAL, NET, CPM): x.code(REMOVE, S(f'/{d}/KEEP.DAT'.encode()))
    x.quit(); p.q()

def test_ansible(cons):
    say('--- ansible: tools/ansible with TCPIPS.386 on AP 1'); a = cons[1]; python = os.environ.get('ANSIBLE_PYTHON', sys.executable)
    if subprocess.run([python, '-c', 'import ansible, paramiko'], capture_output=True).returncode: raise SystemExit('the test ansible needs ansible-core and paramiko, see ANSIBLE_PYTHON')
    users(('Test,Secret1,0P,A:,DIR',)); key = f'{RUN}/anskey'
    subprocess.run(['ssh-keygen', '-q', '-t', 'ed25519', '-N', '', '-f', key], check=True); open(f'{host(NET)}/ANSKEYS.TXT', 'w').write('TEST ' + open(key + '.pub').read())
    p = Secure(a, f'USERS {NET}:USERS.TXT\r\nAUTHKEYS {NET}:ANSKEYS.TXT\r\nHOSTKEY {LOCAL}:{SSHKEY}\r\nSEED {LOCAL}:{SED}\r\nSFTP\r\nEXEC 3\r\n'); check(p.until(READY), 'random numbers ready'); p.until('host key 256')
    for drive in (LOCAL, NET):
        r = subprocess.run([python, f'{HERE}/../../tools/ansible/tests/test_collection.py', '--host', '127.0.0.1', '--port', str(A.ether + 11), '--user', 'TEST', '--key', key, '--commands', '--drive', drive], capture_output=True, text=True, env=dict(os.environ, TDOS_PASSWORD='Secret1'), timeout=1800)
        for line in r.stdout.splitlines():
            if line[:5] in ('ok   ', 'FAIL '): check(line[0] == 'o', f'{drive}: {line[5:]}')
            else: say('     ' + line)
        check(r.returncode == 0 and 'RESULT PASS' in r.stdout, f'{drive}: the test ends well', r.stdout[-300:] + r.stderr[-500:])
    c = sftp_counts(p); say(f'     {c}'); check(c.get('users') == 0, 'all have left', str(c)); p.q()

# ---- comm: the comm channels of the master, T-functions 34 to 40 ---------------
def host_connect():
    s = socket.socket(socket.AF_UNIX); s.connect(f'{RUN}/hostport'); return s

def drain(s, quiet=1):
    """Read until nothing comes for some time"""
    got = b''
    while select.select([s], [], [], quiet)[0]:
        d = s.recv(65536)
        if not d: break
        got += d
    return got

def host_echo(s, data, what, seconds=60, quiet=False):
    """Send data and read at the same time; all of it must come back."""
    got, sent, t, end = bytearray(), 0, time.time(), time.time() + seconds
    while len(got) < len(data) and time.time() < end:
        r, w, _ = select.select([s], [s] if sent < len(data) else [], [], 1)
        if r:
            d = s.recv(65536)
            if not d: break
            got += d
        if w: sent += s.send(data[sent:sent + 4096])
    t = time.time() - t
    ok = bytes(got) == data and not select.select([s], [], [], 0.3)[0]
    if ok and quiet: return True
    if ok: say(f'     {len(data)} bytes there and back in {t:.2f} s')
    n = next((i for i, (x, y) in enumerate(zip(got, data)) if x != y), min(len(got), len(data)))
    return check(ok, what, f'sent {sent} of {len(data)}, got {len(got)}, first difference at {n}')

def uart(qmp):
    """Registers of COM2 that the driver sets and reading does not change"""
    def reg(n): return int(qmp('human-monitor-command', **{'command-line': f'i/bx {0x2F8 + n:#x}'}).split('=')[1], 16)
    return {n: reg(i) for n, i in (('IER', 1), ('LCR', 3), ('MCR', 4), ('SCR', 7))}

def comm_ports(con):
    """Rate codes of channels 0 to 3 of the master, 255 = no port"""
    m = re.search(r'PORTS (\d+) (\d+) (\d+) (\d+)', o := con.cmd(f'{PROG}COMTEST P'))
    return [int(x) for x in m.groups()] if m else o[-200:]

def test_comm(cons):
    a, b = cons[1], cons[2]
    say('--- comm: nobody has used COM2 yet')
    qmp = Qmp(); new = uart(qmp); s = host_connect(); s.sendall(b'Hello\r\n')
    parallel_load = parallel([(c, lambda con: stres(con, LOCAL)) for c in cons[1:]]); join(parallel_load)
    check(new == {'IER': 0, 'LCR': 0, 'MCR': 8, 'SCR': 0} and uart(qmp) == new, 'the registers of COM2 are as after a reset', f'{new} {uart(qmp)}')
    check(not drain(s, 2), 'the host gets not one byte')

    say('--- comm: COMTEST on AP 1, channel 1 of the master')
    r = comm_ports(a); check(r == [255, 14, 255, 255], 'COM2 is there with 9600 baud; COM1 is the console, and there are no others', str(r))
    o = a.cmd(f'{PROG}COMTEST B1'); check('ARGS bad=0' in o, 'rates, options, modem lines, wrong channels and functions', o[-300:])
    after = uart(qmp); check(after['IER'] == 1 and after['LCR'] == 3 and after['MCR'] == 0xB, 'COM2 runs with 8N1 and its receive interrupt', str(after))
    data = os.urandom(700); s.sendall(data); time.sleep(1)      # more than the ring holds
    a.start(f'{PROG}COMTEST E1', 'ECHO READY')
    got = drain(s)                              # in front of it what the UART had not taken of 'Hello' when it was opened
    check(got.endswith(data) and b'Hello\r\n'.endswith(got[:-700]), '700 bytes that the host sent before anyone read are there', f'{len(got)} {got[:20]}')
    host_echo(s, bytes(range(256)) * 4, 'all byte values come back')
    ok = all([host_echo(s, os.urandom(n), f'{n} bytes', quiet=True) for n in (1, 2, 7, 8, 9, 15, 16, 17, 100, 255, 256, 257, 700)])
    check(ok, 'blocks of 1 to 700 bytes come back')
    times = []
    s.settimeout(5)
    for i in range(50): t = time.time(); s.sendall(b'x'); s.recv(1); times.append((time.time() - t) * 1000)
    s.settimeout(None); times.sort(); say(f'     one byte there and back: median {times[25]:.1f} ms, longest {times[-1]:.1f} ms')
    host_echo(s, os.urandom(16384), '16 KB come back')

    say(f'--- comm: STRES386 and copies on {len(APS) - 1} other APs meanwhile')
    def load(con):
        for drive in (LOCAL, NET): stres(con, drive)
        copies(con, 'HO')
    ts, n, bad = parallel([(c, load) for c in cons[2:]]), 0, 0
    while any(t.is_alive() for t in ts): n += 1; bad += not host_echo(s, os.urandom(1000), f'1000 bytes under load, round {n}', quiet=True)
    join(ts); check(n and not bad, f'{n} blocks of 1000 bytes came back under load')

    say('--- comm: a host that goes away or does not read')
    s.sendall(os.urandom(3000)); s.close(); time.sleep(3)
    s = host_connect(); drain(s, 2)
    host_echo(s, os.urandom(3000), 'after a connection that was lost in the middle')
    s.setblocking(False); data, sent, end = os.urandom(1 << 20), 0, time.time() + 15
    while time.time() < end:
        try: sent += s.send(data[sent:sent + 4096])
        except BlockingIOError: time.sleep(0.1)
    s.setblocking(True); say(f'     {sent} bytes sent, none read')
    ts = parallel([(c, lambda con: stres(con, LOCAL)) for c in cons[2:]]); join(ts)
    got = b''
    while len(got) < sent and select.select([s], [], [], 10)[0]: got += s.recv(65536)
    check(got == data[:sent], 'then the host reads and nothing is missing', f'{len(got)} of {sent}')
    a.send(' '); o = a.until(PROMPT.search, 60, 'end of COMTEST')
    check('ECHOED' in o, 'COMTEST ends at a key', o[-200:])
    # T36 without asking first: the driver gives up after 10 s and drops the rest
    s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
    t = time.time(); o = a.cmd(f'{PROG}COMTEST W1', 120); t = time.time() - t
    check('WROTE' in o and 8 < t < 40, 'output to a host that reads nothing ends after the time limit', f'{t:.0f} s {o[-200:]}'); say(f'     {t:.1f} s')
    drain(s, 2); a.start(f'{PROG}COMTEST E1', 'ECHO READY'); drain(s); host_echo(s, os.urandom(3000), 'then the channel works again')

    say('--- comm: resets, and input that waits')
    s.sendall(bytes(500)); o = cons[0].cmd('PCSRESET 1', 120)
    check('reset sent' in o, 'PCSRESET 1 while COMTEST runs', o[-200:]); a.until(PROMPT.search, 120, 'prompt after the reset')
    drain(s); b.start(f'{PROG}COMTEST E1', 'ECHO READY'); drain(s)
    host_echo(s, os.urandom(1000), 'AP 2 uses the channel'); b.send(' '); b.until(PROMPT.search, 60, 'end of COMTEST')
    a.start(f'{PROG}COMTEST R1', 'WAITING'); time.sleep(3)
    stres(b, LOCAL); s.sendall(b'Q'); o = a.until(PROMPT.search, 60, 'end of COMTEST R')
    check('GOT 81' in o, 'T35 waits for a character while others work', o[-200:])

    say('--- comm: a 16-bit program')
    for con, ch, where in ((cons[0], '1', 'the master'), (b, 'R1', 'AP 2')):
        data = bytes(x for x in os.urandom(900) if x != 0x1A)
        con.start(f'COMIO {ch}', 'READY'); host_echo(s, data, f'COMIO on {where} returns {len(data)} bytes')
        s.sendall(b'\x1a'); con.until(PROMPT.search, 60, 'end of COMIO')
    s.close()

    for c in cons: c.sock.close()
    procs[1].terminate(); procs[1].wait(20)
    for f in ('qmp', 'hostport'):
        if os.path.exists(f'{RUN}/{f}'): os.unlink(f'{RUN}/{f}')
    say('--- comm: a machine without COM2')
    cons = power_on(f'{RUN}/disk.img', HOSTPORT='')
    r = comm_ports(cons[1]); check(r == [255] * 4, 'no channel has a port', str(r))
    o = cons[1].cmd(f'{PROG}COMTEST W1', 60); check('WROTE' in o, 'output to it goes nowhere', o[-200:])
    return cons

# ---- agent: the QEMU guest agent of TCPIP.386 --------------------------------------
COMMANDS = ['guest-sync-delimited', 'guest-sync', 'guest-ping', 'guest-info', 'guest-get-osinfo', 'guest-network-get-interfaces', 'guest-shutdown']

class Guest:
    """The host side, as Proxmox does it: a connection for each command"""
    def __init__(self): self.s, self.got = host_connect(), b''
    def __enter__(self): return self
    def __exit__(self, *a): self.s.close()
    def line(self, seconds=10):
        """The next line; None: nothing came in that time"""
        end = time.time() + seconds
        while b'\n' not in self.got:
            if not select.select([self.s], [], [], max(0, end - time.time()))[0]: return None
            d = self.s.recv(65536)
            if not d: return None
            self.got += d
        l, self.got = self.got.split(b'\n', 1)
        return l
    def sync(self, name, *arguments):
        n = random.getrandbits(53)
        r = {'execute': name}
        if arguments: r['arguments'] = arguments[0]
        self.s.sendall(json.dumps({'execute': 'guest-sync-delimited', 'arguments': {'id': n}}).encode() + b'\n' + json.dumps(r).encode() + b'\n')
        end = time.time() + 10
        while time.time() < end:                            # as Proxmox: what comes before 0xFF was for another host
            l = self.line()
            if l and b'\xff' in l and json.loads(l.split(b'\xff')[-1]) == {'return': n}: return
        raise OSError(f'sync: {l!r}')

def qga(name, *arguments):
    """The answer to a command, or what went wrong"""
    with Guest() as g:
        try: g.sync(name, *arguments); l = g.line(); return json.loads(l) if l else 'no answer'
        except (OSError, ValueError) as e: return repr(e)

def off(cons, seconds=60):
    """Wait until QEMU ends by itself, and make room for the next one"""
    try: r = procs[1].wait(seconds)
    except subprocess.TimeoutExpired: r = 'it still runs'
    for c in cons: c.sock.close()
    if procs[1].poll() is None: procs[1].terminate(); procs[1].wait(20)
    for f in ('qmp', 'hostport'):
        if os.path.exists(f'{RUN}/{f}'): os.unlink(f'{RUN}/{f}')
    return r

def test_agent(cons):
    a, b, port = cons[1], cons[2], A.ether + 9
    qmp = Qmp(); new = uart(qmp)
    head = f'ADDRESS {TELNET_IP}\r\nMASK 255.255.255.0\r\n'
    def cfg(name, more): open(f'{host(NET)}/{name}', 'w', newline='').write(head + more)
    def end(): a.send('Q'); return a.until(PROMPT.search, 60, 'end of TCPIP.386')
    say('--- agent: the AGENT line')
    for n, bad in enumerate(('AGENT', 'AGENT COM', 'AGENT COM0', 'AGENT COM5', 'AGENT COM22', 'AGENT 2', 'AGENT VIRTIO', 'AGENT COM2 X')):
        cfg(f'QGA{n}.CFG', bad + '\r\n'); o = a.cmd(f'{PROG}TCPIP {NET}:QGA{n}.CFG'); check('line 3: expected one port like AGENT COM1' in o, f'"{bad}" is refused', o[-200:])
    peer.arp_for = '192.168.0.10'
    s = host_connect(); s.sendall(b'{"execute":"guest-ping"}\n')
    o = a.start(f'{PROG}TCPIP', 'ready'); check('agent' not in o.lower(), 'with the TCPIP.CFG as shipped there is no agent', o[-300:])
    check(not drain(s, 3) and uart(qmp) == new, 'the port is as after a reset, and the host gets nothing', str(uart(qmp))); end()
    for p, why in ((1, 'the console'), (3, 'a port that is not there')):
        cfg('QGA.CFG', f'AGENT COM{p}\r\n'); o = a.start(f'{PROG}TCPIP {NET}:QGA.CFG', 'ready')
        check(f'the agent is OFF: there is no COM{p}' in o, f'COM{p}, {why}: the agent is off and the rest works', o[-300:]); end()
    check(uart(qmp) == new, 'COM2 is untouched', str(uart(qmp))); s.close()

    users(('TEST,Secret1,0',))
    cfg('QGA.CFG', f'TELNET 2 3\r\nFTP {port} 127.0.0.1\r\nUSERS {NET}:USERS.TXT\r\nAGENT com2\r\n'); start = f'{PROG}TCPIP {NET}:QGA.CFG'
    o = a.start(start, 'ready'); check('QEMU guest agent on COM2' in o, 'the agent is on COM2', o[-300:])
    say('--- agent: the commands')
    with Guest() as g: g.sync('guest-ping'); g.line()       # what the first host sent long ago is gone now
    o = qga('guest-ping'); check(o == {'return': {}}, 'guest-ping', str(o))
    o = qga('guest-info'); r = o.get('return', {}) if isinstance(o, dict) else {}
    check([c['name'] for c in r.get('supported_commands', [])] == COMMANDS and all(c['enabled'] is True for c in r['supported_commands']), 'guest-info lists what there is', str(o))
    o = qga('guest-network-get-interfaces')
    want = [{'name': 'eth0', 'hardware-address': f'52:54:00:{A.ether >> 8:02x}:{A.ether & 255:02x}:5a', 'ip-addresses': [{'ip-address-type': 'ipv4', 'ip-address': TELNET_IP, 'prefix': 24}]}]
    check(o == {'return': want}, 'guest-network-get-interfaces: the address of the card and of TCPIP.386', str(o))
    o = qga('guest-get-osinfo'); check(isinstance(o, dict) and [o.get('return', {}).get(x) for x in ('id', 'version-id')] == ['turbodos', '1.45'], 'guest-get-osinfo: TurboDOS 1.45', str(o)); say(f'     {o}')
    for name in ('guest-exec', 'guest-file-open', 'guest-fsfreeze-freeze', 'guest-fsfreeze-status', 'guest-set-time'):
        o = qga(name); check(isinstance(o, dict) and o.get('error', {}).get('class') == 'CommandNotFound', f'{name} does not exist', str(o))
    o = qga('guest-shutdown', {'mode': 'sleep'}); check(isinstance(o, dict) and 'mode' in o.get('error', {}).get('desc', ''), 'a wrong mode of guest-shutdown is refused', str(o))
    with Guest() as g:
        for line, want in ((b'{"execute":"guest-sync","arguments":{"id":-9223372036854775808}}', {'return': -2 ** 63}), (b'{"arguments":null , "execute" : "guest-ping"}\r', {'return': {}}),
                           (b'{"execute":"guest-ping"', 'GenericError'), (b'\x00\x00', 'GenericError'), (b'x' * 4095, 'GenericError'), (b'x' * 4096, 'GenericError'), (b'{"execute":"guest-ping"}' * 400, 'GenericError'),
                           (b'garbage \xff{"execute":"guest-ping"}', {'return': {}}), (b'\xff\xff\n\r\n{"execute":"guest-ping"}', {'return': {}})):
            g.s.sendall(line + b'\n'); l = g.line(30)
            try: o = json.loads(l)
            except (TypeError, ValueError): o = l
            check(o == want or (isinstance(o, dict) and o.get('error', {}).get('class') == want), f'{line[:50]!r}{"..." * (len(line) > 50)}, {len(line)} bytes', repr(o))
        check(g.line(1) is None, 'one answer for each line')

    say('--- agent: hosts that go away or do not read')
    def pinged(what):
        t = time.time(); o = qga('guest-ping'); t = time.time() - t
        return check(o == {'return': {}} and t < 3, what, f'{t:.1f} s {o}')
    with Guest() as g: g.s.sendall(b'{"execute":"guest-sync-delimited","argum'); time.sleep(0.5)
    with Guest() as g:                                      # half a line is still there: the first answer is an error
        g.s.sendall(b'{"execute":"guest-sync-delimited","arguments":{"id":5}}\n{"execute":"guest-ping"}\n'); check([b'error' in (g.line() or b''), g.line()] == [True, b'{"return":{}}'], 'half a line, then a new host at once')
    with Guest() as g: g.s.sendall(b'{"execute":"guest-sync-delimited","argum'); time.sleep(3)
    pinged('half a line, and a new host 3 seconds later')
    with Guest() as g: g.s.sendall(b'{"execute":"guest-info"}\n' * 20)
    time.sleep(5); pinged('answers that nobody waited for')
    with Guest() as g:
        g.s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 2304); g.s.setblocking(False); sent, t0 = 0, time.time()
        ask = b'{"execute":"guest-info"}\n' * 100
        while time.time() < t0 + 20:
            try: sent += g.s.send(ask[sent % len(ask):])
            except BlockingIOError: time.sleep(0.1)
        f = Ftp(); f.put(f'/{NET}/QGA.DAT', bytes(50000)); f.quit()
        check(True, f'FTP works while a host reads nothing ({sent} bytes asked)')
    time.sleep(8); pinged('and after it a new host gets its answer')

    say('--- agent: 1000 pings, then FTP and Telnet at once')
    def many(n, more=lambda i: True):
        times, bad = [], []
        for i in range(n):
            if not more(i): break
            t = time.time(); o = qga('guest-ping'); times.append(time.time() - t)
            if o != {'return': {}}: bad.append(str(o))
        times.sort()
        return times, bad
    times, bad = many(1000); say(f'     sync and ping, ms: median {times[500] * 1000:.0f}, longest {times[-1] * 1000:.0f}')
    check(not bad and times[-1] < 3, '1000 pings, all answered in 3 s', f'{len(bad)} bad {bad[:3]} longest {times[-1]:.1f} s')
    data = os.urandom(400000); f = Ftp()
    def speed(): t = time.time(); f.put(f'/{NET}/QGA.DAT', data); ok = f.get(f'/{NET}/QGA.DAT') == data; return ok, 2 * len(data) / (time.time() - t) / 1000
    ok, alone = speed(); on, res = True, []
    def pinging(): res.append(many(100000, lambda i: on))
    t = threading.Thread(target=pinging); t.start()
    x = telnet('T', 3); o = x.cmd('DIR', 60); good, busy = speed()
    ts = parallel([(b, lambda c: (stres(c, LOCAL), stres(c, NET)))]); join(ts)
    on = False; t.join(); times, bad = res[0]
    say(f'     FTP {alone:.0f} KB/s alone, {busy:.0f} KB/s with pings; {len(times)} pings, median {times[len(times) // 2] * 1000:.0f} ms, longest {times[-1] * 1000:.0f} ms')
    check(ok and good, 'the files are the same'); check('TCPIP' in o, 'Telnet works meanwhile', o[-200:])
    check(not bad and times[-1] < 3, f'{len(times)} pings meanwhile, all answered in 3 s', f'{len(bad)} bad {bad[:3]} longest {times[-1]:.1f} s')
    a.send('S'); o = a.until(lambda t: 'answers not read' in t, 30, 'counts'); say('     ' + ' / '.join(l[7:] for l in o.split('\n') if 'agent' in l))

    say('--- agent: the host switches the machine off')
    x.close(); b.cmd(f'{LOCAL}:'); o = b.start(f'{PROG}POWER H', 'HOLDING'); check('HOLDING' in o, 'AP 2 has a file open that it has just written', o[-200:])
    f.put(f'/{LOCAL}/KEEP.DAT', b'old' * 1000); f.put(f'/{CPM}/CPM.DAT', data[:60000])
    s = f.data(f'STOR /{LOCAL}/KEEP.DAT'); s.sendall(b'x' * 50000); time.sleep(0.5)
    x = telnet('T', 3); t = time.time()
    with Guest() as g:
        g.sync('guest-shutdown', {'mode': 'powerdown'}); l = g.line(3)
        check(not l, 'guest-shutdown has no answer', repr(l))
    said = ''
    try:
        while True: said += x.read(5)
    except (OSError, Hang, EOFError): pass
    r = off(cons); check(r == 0, 'the machine is off', str(r)); say(f'     {time.time() - t:.1f} s')
    check('is ending' in said, 'a Telnet user is told', said[-200:]); s.close(); f.close()
    fat_check()
    size = len(disk('mtype', '::/HELD.DAT', ok=False)); check(size == 256000, 'the open file has its full length', str(size))

    say('--- agent: and restarts it')
    cons = power_on(f'{RUN}/disk.img'); a, b = cons[1], cons[2]
    b.cmd(f'{LOCAL}:'); o = b.cmd(f'{PROG}POWER C'); check('records=2000 wrong=0' in o, 'its contents are right', o[-200:])
    o = b.cmd(f'{PROG}POWER Q'); check('CAN 0' in o, 'an AP can ask whether the machine can be switched off', o[-200:])
    a.start(start, 'ready'); f = Ftp()
    check(f.get(f'/{LOCAL}/KEEP.DAT') == b'old' * 1000 and not [n for n in f.names(f'/{LOCAL}') if n[0] == '$'], 'the upload that was not complete has left the old file')
    check(f.get(f'/{CPM}/CPM.DAT') == data[:60000], 'the file on the CP/M drive is there')
    b.start(f'{PROG}POWER H', 'HOLDING')
    def restarted(t):
        """The master signs on, then every console has a prompt. They stay connected."""
        o = cons[0].until(lambda b: 'PC SMP master' in b, 120, 'the sign-on of the master')
        for c in cons:
            while True:
                c.send('\r')
                try: c.until(PROMPT.search, 5, 'prompt'); break
                except Hang:
                    if time.time() > t + 240: raise
        time.sleep(5)
        for c in cons: c.flush(); c.send('\r'); c.until(PROMPT.search, 60, 'prompt')
        return 'PC SMP master' in o
    cons[0].flush()
    with Guest() as g: g.sync('guest-shutdown', {'mode': 'reboot'})
    r = restarted(time.time()); f.close()
    check(r and procs[1].poll() is None, 'the machine has started again')
    b.cmd(f'{LOCAL}:'); o = b.cmd(f'{PROG}POWER C'); check('records=2000 wrong=0' in o, 'the open file is complete', o[-200:]); b.cmd('A:')
    a.start(start, 'ready'); pinged('the agent answers again')
    with Guest() as g: g.sync('guest-shutdown', {'mode': 'halt'})
    r = off(cons); check(r == 0, 'mode halt switches it off too', str(r)); fat_check()

    say('--- agent: a machine that is not QEMU by its ACPI tables, as a real PC')
    cons = power_on(f'{RUN}/disk.img', MACHINE=',x-oem-id=REALPC'); a, b = cons[1], cons[2]; qmp = Qmp()
    s = host_connect(); s.sendall(b'{"execute":"guest-ping"}\n')
    o = a.start(start, 'ready'); check('AGENT is only for virtual machines' in o, 'the agent stays off, the rest works', o[-300:])
    f = Ftp(); f.put(f'/{LOCAL}/KEEP.DAT', b'new'); f.quit()
    check(not drain(s, 3) and uart(qmp) == new, 'the port is as after a reset, and the host gets nothing', str(uart(qmp))); s.close()
    o = b.cmd(f'{PROG}POWER Q'); check('CAN 255' in o, 'the machine cannot be switched off', o[-200:])
    o = b.cmd(f'{PROG}POWER O'); check('RETURNED 255' in o, 'and says so', o[-200:])
    stres(b, LOCAL); end()
    cons[0].flush(); b.send(f'{PROG}POWER R\r'); r = restarted(time.time())
    stres(b, LOCAL); check(r, 'a restart works')
    return cons

def main():
    t0 = time.time()
    try:
        cons = boot()
        for t in ('comm', 'stress', 'copy', 'reset', 'dirs', 'special', 'serialno', 'print', 'bootid', 'many', 'pause', 'frames', 'share', 'ping', 'telnet', 'load', 'watch', 'ftp', 'random', 'ssh', 'detach', 'keys', 'exec', 'sftp', 'ansible', 'agent'):
            if t in TESTS: cons = globals()['test_' + t](cons) or cons
        if NETTEST: check(peer.lost() == 0, 'this script has read every frame in time', str(peer.lost()))
    except SystemExit as e:
        if e.code: check(False, str(e.code))
    except (Hang, OSError) as e: check(False, 'every console answers', str(e))
    except BaseException: check(False, 'test script', traceback.format_exc())
    finally:
        for p in clients:
            if p.poll() is None: p.kill()
        stop()
    if KEEPS: fat_check()
    ok = nfail == 0 and npass > 0
    say(f'RESULT {"PASS" if ok else "FAIL"} boot={A.boot} cpus={A.cpus} tests={A.tests} '
        f'passed={npass} failed={nfail} seconds={time.time() - t0:.0f}')
    if ok and not A.keep: shutil.rmtree(RUN)
    else:
        for f in ('disk.img', 'tftp', 'ram'):          # large, and can be made again
            p = f'{RUN}/{f}'
            if os.path.isdir(p): shutil.rmtree(p)
            elif os.path.exists(p) and not A.keep: os.unlink(p)
        say(f'logs kept in {RUN}')
    return 0 if ok else 1

signal.signal(signal.SIGTERM, lambda *a: sys.exit('stopped by a signal'))
sys.exit(main())
