#!/usr/bin/env python3
"""smptest.py - boot PC SMP with serial consoles in QEMU and test all its CPUs.

    pcsmp/tests/smptest.py [--boot fat|pxe] [--cpus 4] [--tests stress,copy,frames]

It starts its own tdfsd and QEMU on 127.0.0.1, drives every console, prints
one PASS or FAIL line per check and a RESULT line, and exits with status 0 only
if every check passed. It stops what it started and deletes its work directory;
after a failure (or with --keep) the directory with all logs stays.

  stress  STRES386 on all APs at once: local FAT disk, then a tdfsd drive
  copy    every AP copies files between the drives; the host compares them
  frames  INT 0x30 functions 242-244 (FAT boot only): NETECHO on AP 1 returns
          Ethernet frames to a host in this script (netpeer.py), alone and
          while the other APs run STRES386 and copies over the same card. Then
          the ways in which a program can end: the interface must be free again

Before: pcsmp/build.sh, make -C tools/tlink86, pcsmp/tests/build.sh and
CONSOLE=serial pcsmp/mkfatimg.sh work/pcsmp-serial.img.
"""
import argparse, os, re, select, shutil, signal, socket, subprocess
import sys, tempfile, threading, time, traceback
import netpeer
from netpeer import ARP, BCAST, IPV4

HERE = os.path.dirname(os.path.realpath(__file__))
REPO = os.path.realpath(f'{HERE}/../..')
HOME = os.path.expanduser('~')

ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument('--boot', choices=('fat', 'pxe'), default='fat')
ap.add_argument('--cpus', type=int, default=4, help='3 to 12 (default 4)')
ap.add_argument('--tests', default='stress,copy')
ap.add_argument('--base', type=int, default=4350, help='console port base: master base+1, AP k base+1+k')
ap.add_argument('--ether', type=int, default=7811, help='tdfsd UDP port; +1 (QEMU), +2 (tdfsd TCP) and for frames +3 and +4 are used too')
ap.add_argument('--image', default=f'{REPO}/work/pcsmp-serial.img')
ap.add_argument('--build', default=f'{REPO}/work/pcsmpbuild', help='output directory of pcsmp/build.sh')
ap.add_argument('--programs', default=f'{REPO}/work/tpc3test', help='output directory of pcsmp/tests/build.sh')
ap.add_argument('--tdfsd', default=os.environ.get('TDFSD', f'{REPO}/../tdfsd/tdfsd'))
ap.add_argument('--dist86', default=os.environ.get('DIST86', f'{HOME}/src/turbodos86'), help='TurboDOS 86 .CMD files')
ap.add_argument('--rounds', type=int, default=2, help='copy rounds for each AP')
ap.add_argument('--work', default=f'{REPO}/work', help='where the run directory is made')
ap.add_argument('--keep', action='store_true')
A = ap.parse_args()
TESTS = A.tests.split(',')
if not 3 <= A.cpus <= 12 or set(TESTS) - {'stress', 'copy', 'frames'}:
    ap.error('--cpus must be 3 to 12, --tests a list of stress, copy, frames')
if 'frames' in TESTS and A.boot != 'fat': ap.error('frames needs --boot fat (virtio-net)')
NETTEST = 'frames' in TESTS
APS = list(range(1, A.cpus))
IDS = '0123456789AB'
FAT = A.boot == 'fat'
# drives as the consoles see them, and the host directory behind the tdfsd ones
LOCAL = 'A' if FAT else 'O'             # FAT partition of the disk image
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

def boot():
    for p in [A.ether + 2] + [A.base + 1 + k for k in range(A.cpus)]:
        if not port_free(socket.SOCK_STREAM, p): raise SystemExit(f'TCP port {p} is in use')
    for p in (A.ether, A.ether + 1) + ((A.ether + 3, A.ether + 4) if NETTEST else ()):
        if not port_free(socket.SOCK_DGRAM, p): raise SystemExit(f'UDP port {p} is in use')
    drives = {d: f'{RUN}/drives/{d}' for d in 'ABCDEFGHIJ'}
    for d in list(drives.values()) + [f'{RUN}/drives/spool']: os.makedirs(d)
    for f in ('COPY', 'DIR', 'DELETE'): shutil.copyfile(f'{A.dist86}/{f}.CMD', f'{drives["A"]}/{f}.CMD')
    for f in ('PCSLIST.CMD', 'PCSRESET.CMD', 'OSSLAVEC.SYS'): shutil.copyfile(f'{A.build}/{f}', f'{drives["A"]}/{f}')
    progs = [f'{A.programs}/STRES386.386'] + [f'{A.programs}/NETECHO.386'] * NETTEST
    image = f'{RUN}/disk.img'
    shutil.copyfile(A.image, image)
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
        peer = netpeer.Peer(A.ether + 4)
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

def copies(con, tag):
    """tdfsd -> local FAT disk -> tdfsd, then compare on the host."""
    k, bad = IDS[con.k], []
    for i, size in enumerate(SIZES):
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
    return check(not bad, f'{con.name} copy and compare {tag} ({len(SIZES)} files)', '; '.join(bad))

def test_copy(cons):
    say(f'--- copy and compare on all {len(APS)} APs at once')
    def job(con):
        for r in range(A.rounds): copies(con, f'C{r}')
    join(parallel([(c, job) for c in cons[1:]]))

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
    """More frames at once than the two buffers hold: some may be lost, but
    those that come back must be whole, in order and not repeated."""
    peer.drain()
    sent = [i.to_bytes(4, 'big') + os.urandom(size - 18) for i in range(count)]
    for d in sent: peer.send(card, IPV4, d)
    got = [f[14:] for f in peer.frames(3)]
    order = [int.from_bytes(g[:4], 'big') for g in got]
    ok = len(got) >= 2 and all(i < count and sent[i] == g for i, g in zip(order, got)) and order == sorted(set(order))
    check(ok, f'burst of {count} frames of {size} bytes: {len(got)} came back whole and in order', str(order))
    return len(got)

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
    for size in (60, 1514): burst(card, 64, size)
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

def main():
    t0 = time.time()
    try:
        cons = boot()
        for t in ('stress', 'copy', 'frames'):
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
