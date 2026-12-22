#!/usr/bin/env python3
"""smptest.py - boot PC SMP with serial consoles in QEMU and test all its CPUs.

    pcsmp/tests/smptest.py [--boot fat|pxe] [--cpus 4] [--tests stress,copy,reset,many]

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

Before: pcsmp/build.sh, make -C tools/tlink86, pcsmp/tests/build.sh and
CONSOLE=serial pcsmp/mkfatimg.sh work/pcsmp-serial.img.
"""
import argparse, os, random, re, select, shutil, signal, socket, struct, subprocess
import sys, tempfile, threading, time, traceback

HERE = os.path.dirname(os.path.realpath(__file__))
REPO = os.path.realpath(f'{HERE}/../..')
HOME = os.path.expanduser('~')

ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument('--boot', choices=('fat', 'pxe'), default='fat')
ap.add_argument('--cpus', type=int, default=4, help='3 to 12 (default 4)')
ap.add_argument('--tests', default='stress,copy,reset')
ap.add_argument('--base', type=int, default=4350, help='console port base: master base+1, AP k base+1+k')
ap.add_argument('--ether', type=int, default=7811, help='tdfsd UDP port; +1 (QEMU) and +2 (tdfsd TCP) are used too')
ap.add_argument('--image', default=f'{REPO}/work/pcsmp-serial.img')
ap.add_argument('--build', default=f'{REPO}/work/pcsmpbuild', help='output directory of pcsmp/build.sh')
ap.add_argument('--programs', default=f'{REPO}/work/tpc3test', help='output directory of pcsmp/tests/build.sh')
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
if not 3 <= A.cpus <= 12 or set(TESTS) - {'stress', 'copy', 'reset', 'many'}:
    ap.error('--cpus must be 3 to 12, --tests a list of stress, copy, reset, many')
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
    for p in (A.ether, A.ether + 1):
        if not port_free(socket.SOCK_DGRAM, p): raise SystemExit(f'UDP port {p} is in use')
    drives = {d: f'{RUN}/drives/{d}' for d in 'ABCDEFGHIJ'}
    for d in list(drives.values()) + [f'{RUN}/drives/spool']: os.makedirs(d)
    for f in ('COPY', 'DIR', 'DELETE'): shutil.copyfile(f'{A.dist86}/{f}.CMD', f'{drives["A"]}/{f}.CMD')
    for f in ('PCSLIST.CMD', 'PCSRESET.CMD', 'OSSLAVEC.SYS'): shutil.copyfile(f'{A.build}/{f}', f'{drives["A"]}/{f}')
    big = os.urandom(300 * 128)
    open(f'{RUN}/BIGFILE.DAT', 'wb').write(big)
    progs = [f'{A.programs}/{f}' for f in ('STRES386.386', 'HOLD386.386', 'RINGFUL.CMD')] + [f'{RUN}/BIGFILE.DAT']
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

def main():
    t0 = time.time()
    try:
        cons = boot()
        for t in ('stress', 'copy', 'reset', 'many'):
            if t in TESTS: globals()['test_' + t](cons)
    except SystemExit as e:
        if e.code: check(False, str(e.code))
    except Hang as e: check(False, 'every console answers', str(e))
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
