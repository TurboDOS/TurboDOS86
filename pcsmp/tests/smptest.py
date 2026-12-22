#!/usr/bin/env python3
"""smptest.py - boot PC SMP with serial consoles in QEMU and test all its CPUs.

    pcsmp/tests/smptest.py [--boot fat|pxe] [--cpus 4] [--tests stress,copy,reset,many,frames,share,ping]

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
  many    --many resets of random APs that hold files, are in the middle of
          file I/O or hang with a full receive ring, asked for on the master
          and on other APs in turn. After each one the files must be free and
          the AP must still be able to open them.
  frames  INT 0x30 functions 242-244 (FAT boot only): NETECHO on AP 1 returns
          Ethernet frames to a host in this script (netpeer.py), alone and
          while the other APs run STRES386 and copies over the same card. Then
          the ways in which a program can end: the interface must be free again
  ping    TCPIP.386 on AP 1 (FAT boot only; build it in tools/tcpip386): ARP
          and pings, wrong ones, pings while the other APs run STRES386 and
          copies on a tdfsd drive over the same card, and the full load with
          TCPIP.386 idle

Before: pcsmp/build.sh, make -C tools/tlink86, pcsmp/tests/build.sh and
CONSOLE=serial pcsmp/mkfatimg.sh work/pcsmp-serial.img.
"""
import argparse, os, random, re, select, shutil, signal, socket, struct, subprocess
import sys, tempfile, threading, time, traceback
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
ap.add_argument('--ether', type=int, default=7811, help='tdfsd UDP port; +1 (QEMU), +2 (tdfsd TCP) and for frames and ping +3 and +4 are used too')
ap.add_argument('--image', default=f'{REPO}/work/pcsmp-serial.img')
ap.add_argument('--build', default=f'{REPO}/work/pcsmpbuild', help='output directory of pcsmp/build.sh')
ap.add_argument('--programs', default=f'{REPO}/work/tpc3test', help='output directory of pcsmp/tests/build.sh')
ap.add_argument('--tcpip', default=f'{REPO}/tools/tcpip386', help='directory with TCPIP.386 and TCPIP.CFG')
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
NETTEST = bool({'frames', 'share', 'ping'} & set(TESTS))
if not 3 <= A.cpus <= 12 or set(TESTS) - {'stress', 'copy', 'reset', 'many', 'frames', 'share', 'ping'}:
    ap.error('--cpus must be 3 to 12, --tests a list of stress, copy, reset, many, frames, share, ping')
if NETTEST and A.boot != 'fat': ap.error('frames, share and ping need --boot fat (virtio-net)')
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

PROMPT = re.compile(r'\n\d{1,2}[A-P]\}\s*\Z')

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
        """Does DIR count this file? (Its header repeats the name in any case.)"""
        o = self.cmd(f'DIR {drive}:{name}')
        m = re.search(r'(\d+) FILES? ', o)
        if not m: raise Hang(f'{self.name}: DIR {drive}:{name} gave {o[-200:]!r}')
        return m[1] != '0'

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

def boot():
    for p in [A.ether + 2] + [A.base + 1 + k for k in range(A.cpus)]:
        if not port_free(socket.SOCK_STREAM, p): raise SystemExit(f'TCP port {p} is in use')
    for p in (A.ether, A.ether + 1) + ((A.ether + 3, A.ether + 4) if NETTEST else ()):
        if not port_free(socket.SOCK_DGRAM, p): raise SystemExit(f'UDP port {p} is in use')
    drives = {d: f'{RUN}/drives/{d}' for d in 'ABCDEFGHIJ'}
    for d in list(drives.values()) + [f'{RUN}/drives/spool']: os.makedirs(d)
    for f in ('COPY', 'DIR', 'DELETE', 'TYPE'): shutil.copyfile(f'{A.dist86}/{f}.CMD', f'{drives["A"]}/{f}.CMD')
    for f in ('PCSLIST.CMD', 'PCSRESET.CMD', 'OSSLAVEC.SYS'): shutil.copyfile(f'{A.build}/{f}', f'{drives["A"]}/{f}')
    big = os.urandom(300 * 128)
    open(f'{RUN}/BIGFILE.DAT', 'wb').write(big)
    progs = [f'{A.programs}/{f}' for f in ('STRES386.386', 'HOLD386.386', 'RINGFUL.CMD')] + [f'{RUN}/BIGFILE.DAT']
    progs += [f'{A.programs}/{f}.386' for f in ('NETECHO', 'CONTAKE') if NETTEST]
    if 'ping' in TESTS: progs += [f'{A.tcpip}/TCPIP.386', f'{A.tcpip}/TCPIP.CFG']
    image = f'{RUN}/disk.img'
    shutil.copyfile(A.image, image); add_cpm(image)
    for f in progs:
        shutil.copyfile(f, f'{drives["A"]}/{os.path.basename(f)}')
        subprocess.run(['mcopy', '-o', '-i', f'{image}@@1048576', f, '::/'], check=True)
    with open(f'{RUN}/tdfsd.conf', 'w') as f:
        f.write(f'node = 0x0101\nlisten = 127.0.0.1:{A.ether + 2}\nether = udp:127.0.0.1:{A.ether}\n'
                f'sysdir = {drives["A"]}\nsysdrive = A\nspooldir = {RUN}/drives/spool\nnodefile = {RUN}/nodes\n')
        for d, p in drives.items(): f.write(f'drive {d} = {p}\n')
    procs.append(subprocess.Popen([A.tdfsd, '-c', f'{RUN}/tdfsd.conf', '-v'], stdin=subprocess.DEVNULL,
                                  stdout=open(f'{RUN}/tdfsd.log', 'w'), stderr=subprocess.STDOUT))
    time.sleep(0.5)
    if procs[0].poll() is not None: raise SystemExit(f'tdfsd did not start, see {RUN}/tdfsd.log')
    env = dict(os.environ, CPUS=str(A.cpus), BIND='127.0.0.1', BASE=str(A.base), TDFSD_ETHER=str(A.ether),
               NET_PORT=str(A.ether + 1), NBP=f'{A.build}/bootsmc.0', TFTP=f'{RUN}/tftp',
               MAC=f'52:54:00:{A.ether >> 8:02x}:{A.ether & 255:02x}:{0x5a if FAT else 0x5b:02x}')
    if NETTEST:
        global peer
        peer = netpeer.IPPeer(A.ether + 4, '192.168.0.10')
        env['PEER'] = str(A.ether + 4)
    procs.append(subprocess.Popen([f'{REPO}/pcsmp/run-serial.sh', A.boot, image], env=env, stdin=subprocess.DEVNULL,
                                  stdout=open(f'{RUN}/qemu.log', 'w'), stderr=subprocess.STDOUT))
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
    if nfail: raise SystemExit
    try: o = cons[1].cmd('NOSUCHCM'); seen = False
    except Hang as e: o, seen = str(e), UNKNOWN in str(e)
    check(seen, 'the script notices an unknown command', o)
    return cons

def stop():
    for p in reversed(procs):
        if p.poll() is None:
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
        con.start(f'{PROG}RINGFUL {drive}', 'HUNG'); time.sleep(3)
        reset(cons, k)
        join(parallel([(other, lambda c: copies(c, 'RF', SIZES[:4])), (con, lambda c: copies(c, 'RF', SIZES[:4]))]))
        for i in (1, 2, 3): con.cmd(f'{drive}:'); con.cmd(f'{PROG}HOLD386 D {i}')
        con.cmd('A:')
        if drive != CPM: stres(con, drive)

def test_reset(cons):
    targets = [1] if len(APS) < 3 else [1, APS[-1]]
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
    while time.time() < end and not PROMPT.search(own) and not (parts and PROMPT.search(parts[-1])):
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

def main():
    t0 = time.time()
    try:
        cons = boot()
        for t in ('stress', 'copy', 'reset', 'many', 'frames', 'share', 'ping'):
            if t in TESTS: globals()['test_' + t](cons)
        if NETTEST: check(peer.lost() == 0, 'this script has read every frame in time', str(peer.lost()))
    except SystemExit as e:
        if e.code: check(False, str(e.code))
    except (Hang, OSError) as e: check(False, 'every console answers', str(e))
    except BaseException: check(False, 'test script', traceback.format_exc())
    finally: stop()
    ok = nfail == 0 and npass > 0
    say(f'RESULT {"PASS" if ok else "FAIL"} boot={A.boot} cpus={A.cpus} tests={A.tests} '
        f'passed={npass} failed={nfail} seconds={time.time() - t0:.0f}')
    if ok and not A.keep: shutil.rmtree(RUN)
    else:
        for f in ('disk.img', 'tftp'):          # large, and can be made again
            p = f'{RUN}/{f}'
            if os.path.isdir(p): shutil.rmtree(p)
            elif os.path.exists(p) and not A.keep: os.unlink(p)
        say(f'logs kept in {RUN}')
    return 0 if ok else 1

signal.signal(signal.SIGTERM, lambda *a: sys.exit('stopped by a signal'))
sys.exit(main())
