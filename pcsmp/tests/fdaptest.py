#!/usr/bin/env python3
"""fdaptest.py - test CKTRDR with FreeDOS on two APs, in QEMU against a private tdfsd.

usage: fdaptest.py --image IMG --tdfsd PROGRAM --tpcnet CLONE [--tpcfiles DIR] [-k] [TEST ...]
TEST = drives, net, restart, prompt, locks, functions, print (default: all; print needs --tpcfiles)

IMG is the live demo (live-demo/mkdemo.sh) with FreeDOS on CPU 3. A copy of it
is used: AP 2 gets FreeDOS too, and FREEDOS.IMG the CKTRDR.COM assembled from
../freedos-ap and CLONE/src. DIR has the TurboDOS/PC programs TURBOPRN.COM,
PRINT.COM, PRINTER.COM and DATETIME.COM. The test programs are in CLONE/run/dos.
Needs qemu-system-i386, nasm and mtools. -k keeps the work directory.
"""
import argparse, os, re, shutil, socket, subprocess, sys, tempfile, time

HERE = os.path.dirname(os.path.abspath(__file__))
FDAP = os.path.join(os.path.dirname(HERE), 'freedos-ap')
ap = argparse.ArgumentParser(usage=__doc__)
ap.add_argument('--image', required=True)
ap.add_argument('--tdfsd', required=True)
ap.add_argument('--tpcnet', required=True)
ap.add_argument('--tpcfiles')
ap.add_argument('-k', action='store_true')
ap.add_argument('tests', nargs='*')
opt = ap.parse_args()
sys.path.insert(0, os.path.join(opt.tpcnet, 'tools'))
from dosctl import KEYS

PORT = 7300 + os.getpid() % 500 * 4
PART = '@@1048576'
fails = []


def check(what, ok, show=''):
    print(('ok    ' if ok else 'FAIL  ') + what, flush=True)
    if not ok:
        fails.append(what)
        if show:
            print('      | ' + str(show).replace('\n', '\n      | '), flush=True)


def assemble(src, out, *inc):
    subprocess.check_call(['nasm', '-f', 'bin', *(x for i in inc for x in ('-i', i + '/')), '-o', out, src])


class Rig:
    """One PC: AP 1 with TurboDOS, AP 2 and 3 with FreeDOS (C: = A: of the
    master, F: and G: = A: and B: of tdfsd)."""

    def __init__(self, d, files=(), load=()):
        self.d, self.n, self.cur = d, 0, 0
        for x in ('A', 'B', 'sys', 'spool'):
            os.mkdir(f'{d}/{x}')
        with open(d + '/tdfsd.conf', 'w') as f:
            f.write(f'listen = none\nnode = 0x0101\nsysdir = {d}/sys\ndrive A = {d}/A\ndrive B = {d}/B\n'
                    f'spooldir = {d}/spool\nether = udp:127.0.0.1:{PORT}\n')
        hd, fd = d + '/hd.img', d + '/FREEDOS.IMG'
        shutil.copyfile(opt.image, hd)
        subprocess.check_call(['mcopy', '-i', hd + PART, '::/FREEDOS.IMG', '::/OSSLAVDF.SYS', d])
        with open(d + '/OSSLAVDF.SYS', 'r+b') as f:
            b = f.read()
            at = b.index(b'SSDSSSSSSSS')        # SSTCSB of the master
            f.seek(at)
            f.write(b'SDDSSSSSSSS')
        assemble(FDAP + '/freedos_bios.asm', d + '/OSSLAVED.SYS')
        assemble(FDAP + '/cktrdr.asm', d + '/CKTRDR.COM', opt.tpcnet + '/src', FDAP)
        with open(d + '/AUTOEXEC.BAT', 'w', newline='') as f:
            f.write('\r\n'.join(['@ECHO OFF', 'PROMPT $P$G', 'CKTRDR C:=A F:=0101:A G:=0101:B', *load, 'ECHO READY', '']))
        subprocess.check_call(['mcopy', '-o', '-i', fd, d + '/AUTOEXEC.BAT', d + '/CKTRDR.COM', *files, '::'])
        subprocess.check_call(['mcopy', '-o', '-i', hd + PART, fd, d + '/OSSLAVDF.SYS', d + '/OSSLAVED.SYS', '::'])
        self.start()
        self.q = subprocess.Popen(
            ['qemu-system-i386', '-machine', 'pc', '-smp', '4', '-m', '64', '-display', 'none',
             '-drive', f'file={hd},format=raw,if=ide', '-boot', 'c',
             '-netdev', f'dgram,id=n0,local.type=inet,local.host=127.0.0.1,local.port={PORT + 1},'
                        f'remote.type=inet,remote.host=127.0.0.1,remote.port={PORT}',
             '-device', 'virtio-net-pci,netdev=n0,disable-modern=on,mac=52:54:00:12:34:60',
             '-monitor', f'unix:{d}/mon,server=on,wait=off'],
            stdout=open(d + '/qemu.log', 'w'), stderr=subprocess.STDOUT)
        while not os.path.exists(d + '/mon'):
            time.sleep(0.1)
        self.wait('Live Demo')
        self.type('4\n')
        self.wait('virtio-net active', 90)
        for k in (2, 3):
            s = self.wait('READY', 90, k)
            if 'READY' not in s:
                check(f'AP {k}: FreeDOS starts', False, s)
                raise SystemExit(1)

    def start(self):
        self.n += 1
        self.t = subprocess.Popen([opt.tdfsd, '-c', self.d + '/tdfsd.conf', '-v', '-t', f'{self.d}/trace{self.n}.txt'],
                                  stdout=open(f'{self.d}/tdfsd{self.n}.log', 'w'), stderr=subprocess.STDOUT)

    def stop(self):
        self.t.terminate()
        self.t.wait()

    def close(self):
        for p in (self.q, self.t):
            p.kill()
            p.wait()

    def hmp(self, cmd):
        with socket.socket(socket.AF_UNIX) as s:
            s.settimeout(10)
            s.connect(self.d + '/mon')
            for c in (None, cmd):
                if c:
                    s.sendall(c.encode() + b'\n')
                b = b''
                while not b.endswith(b'(qemu) '):
                    b += s.recv(65536)

    def show(self, k):
        if k and k != self.cur:
            self.hmp(f'sendkey alt-f{k}')
            time.sleep(0.5)
            self.cur = k

    def screen(self):
        self.hmp(f'pmemsave 0xb8000 3840 "{self.d}/scr"')
        b = open(self.d + '/scr', 'rb').read()
        return '\n'.join(b[i:i + 160:2].decode('cp437').rstrip() for i in range(0, 3840, 160)).rstrip()

    def type(self, text):
        for c in text:
            self.hmp('sendkey ' + KEYS.get(c, 'shift-' + c.lower() if c.isupper() else c) + ' 20')
            time.sleep(0.05)

    def wait(self, text, secs=60, k=0):
        self.show(k)
        end = time.time() + secs
        while time.time() < end:
            s = self.screen()
            if text(s) if callable(text) else text in s:
                return s
            time.sleep(0.2)
        return s + '\n[timeout]'

    def begin(self, k, cmd):
        self.show(k)
        self.type('cls\n')
        self.wait(lambda s: re.fullmatch(r'\s*[A-Z]:\\[^\n]*>', s), 20)
        self.type(cmd + '\n')

    def end(self, k, secs=60):
        return self.wait(lambda s: re.search(r'\n[A-Z]:\\[^\n]*>$', s), secs, k)

    def run(self, k, cmd, secs=60):
        self.begin(k, cmd)
        return self.end(k, secs)


def put(path, data):
    with open(path, 'wb') as f:
        f.write(data)


def get(path):
    return open(path, 'rb').read() if os.path.exists(path) else None


def records(n):
    return b''.join(b'%07d\n' % i * 16 for i in range(n))


def test_drives(d):
    """Files on the master and on tdfsd, both APs."""
    r = Rig(d)
    try:
        big = records(5000)
        put(d + '/A/BIG.DAT', big)
        for k in (2, 3):
            r.run(k, f'copy f:big.dat c:\\big{k}.dat', 120)
            r.run(k, f'copy c:\\big{k}.dat g:big{k}.dat', 120)
            check(f'AP {k}: COPY tdfsd to master to tdfsd', get(f'{d}/B/BIG{k}.DAT') == big)
            s = r.run(k, f'dir c:\\big{k}.dat')
            check(f'AP {k}: DIR C:', '640,000' in s, s)
            r.run(k, f'md f:\\d{k}')
            r.run(k, f'copy f:\\big.dat f:\\d{k}\\x.dat', 120)
            check(f'AP {k}: MD and COPY into it', get(f'{d}/A/D{k}/X.DAT') == big)
            r.run(k, f'ren f:\\d{k}\\x.dat y.dat')
            check(f'AP {k}: REN', os.path.exists(f'{d}/A/D{k}/Y.DAT'))
            r.run(k, f'del f:\\d{k}\\y.dat')
            r.run(k, f'rd f:\\d{k}')
            check(f'AP {k}: DEL and RD', not os.path.exists(f'{d}/A/D{k}'))
            r.run(k, f'del c:\\big{k}.dat')
    finally:
        r.close()


def test_net(d):
    """NET of tpcnet changes the drives of CKTRDR."""
    assemble(opt.tpcnet + '/src/net.asm', d + '/NET.COM', opt.tpcnet + '/src')
    r = Rig(d, [d + '/NET.COM'])
    try:
        for x in 'AB':
            os.mkdir(f'{d}/{x}/SUB')
            put(f'{d}/{x}/SUB/X.TXT', b'on drive %s\r\n' % x.encode())

        def net(k, cmd, *want):
            s = r.run(k, 'a:' + cmd)
            check(f'AP {k}: {cmd}', all(w in s for w in want) and 'timeout' not in s, s)

        for k in (2, 3):
            net(k, 'net', 'Server 0200 answers', f'This PC is node 020{k}', 'C: = A\n', 'F: = 0101:A\n', 'G: = 0101:B\n', 'LPT1: = local')
            net(k, 'net use h: 0101:b', 'H: = 0101:B\n')
            s = r.run(k, 'type h:\\sub\\x.txt')
            check(f'AP {k}: H: is drive B of tdfsd', 'on drive B' in s, s)
            net(k, 'net use h: 0101:a', 'H: = 0101:A\n')
            s = r.run(k, 'type h:\\sub\\x.txt')
            check(f'AP {k}: H: is drive A of tdfsd', 'on drive A' in s, s)
            net(k, 'net use h: a', 'H: = A\n')
            s = r.run(k, 'dir h:\\inc')
            check(f'AP {k}: H: is drive A of the master', 'TDOS386' in s, s)
            net(k, 'net use h: /d', 'H: is disconnected')
            net(k, 'net time', time.strftime('set to %Y-'))
            net(k, 'net stop', 'CKTRDR cannot be removed')
            s = r.run(k, 'dir c:\\inc')
            check(f'AP {k}: C: still works', 'TDOS386' in s, s)
    finally:
        r.close()


def test_restart(d):
    """tdfsd restarts, idle and in the middle of COPY."""
    r = Rig(d)
    try:
        big = records(7000)
        put(d + '/A/BIG.DAT', big)
        put(d + '/A/ONE.TXT', b'first file\r\n')
        os.mkdir(d + '/A/SUB')
        put(d + '/A/SUB/ONE.TXT', b'in the directory\r\n')
        r.run(2, 'type f:\\sub\\one.txt')
        r.stop()
        r.start()
        s = r.run(2, 'type f:\\sub\\one.txt')
        check('idle restart: the file in the directory, not its namesake', 'in the directory' in s, s)
        s = r.run(2, 'type f:\\one.txt')
        check('idle restart: the file in the root', 'first file' in s, s)
        for i in range(10):
            r.run(2, 'del g:big.dat')
            r.begin(2, 'copy f:big.dat g:big.dat')
            time.sleep(0.7 + 0.17 * i)
            r.stop()
            time.sleep((0.05, 0.5, 1)[i % 3])
            r.start()
            s = r.end(2, 40)
            check(f'restart during COPY ({i + 1}): the copy is whole', get(d + '/B/BIG.DAT') == big, s)
    finally:
        r.close()


def test_prompt(d):
    """No tdfsd: DOS asks Abort, Retry, Fail, and each answer works."""
    r = Rig(d)
    try:
        put(d + '/A/ONE.TXT', b'first file\r\n')

        def ask(what):
            r.begin(2, 'type f:one.txt')
            s = r.wait(lambda s: s.endswith('?') and 'bort' in s, 60, 2)
            check(f'{what}: DOS asks', 'bort' in s and 'ot ready' in s, s)

        def answer(key, good, what):
            r.type(key)
            s = r.end(2, 60)
            check(what, 'timeout' not in s and good == ('first file' in s), s)

        r.run(2, 'type f:one.txt')
        r.stop()
        ask('first')
        r.start()
        answer('r', True, 'Retry carries on when tdfsd is back')
        r.stop()
        ask('second')
        answer('f', False, 'Fail ends the command')
        ask('third')
        answer('a', False, 'Abort ends the command')
        s = r.run(2, 'dir c:\\inc')
        check('the drive of the master still works', 'TDOS386' in s, s)
        r.start()
        time.sleep(3)
        s = r.run(2, 'type f:one.txt')
        check('and F: when tdfsd is back', 'first file' in s, s)
    finally:
        r.close()


def test_locks(d):
    """The two APs lock regions of one file."""
    assemble(opt.tpcnet + '/run/dos/locks.asm', d + '/LOCKS.COM')
    r = Rig(d, [d + '/LOCKS.COM'])
    try:
        put(d + '/A/LOCK.DAT', bytes(1000))
        lines = {}
        for k in (2, 3):
            r.begin(k, 'locks')
            s = r.wait('= ok', 20, k)
            check(f'AP {k}: LOCK.DAT is open', '= ok' in s, s)
            lines[k] = 1

        def key(k, c, want, what):
            r.show(k)
            r.type(c)
            lines[k] += 1
            s = r.wait(lambda s: s.count('\n') >= lines[k] and re.search('(ok|[0-9A-F]{4})$', s), 20)
            check(what, s.endswith(f'{c} {want}'), s)

        key(2, 'a', 'ok', 'the first locks record 0')
        key(3, 'b', '0021', 'the second is refused in record 0')
        key(3, 'c', 'ok', 'the second locks record 1')
        key(2, 'd', '0021', 'the first is refused over records 0 and 1')
        key(2, 'e', 'ok', 'a lock past the end of the file')
        key(3, 'e', '0021', 'the second is refused there')
        key(2, 'F', '0021', 'unlock of a region that is not locked')
        key(2, 'A', 'ok', 'the first unlocks record 0')
        key(3, 'b', 'ok', 'the second gets it')
        r.type('q')
        r.end(3, 20)
        key(2, 'd', 'ok', 'locks go when the program ends')
        r.type('q')
        r.end(2, 20)
    finally:
        r.close()


def test_functions(d):
    """TurboDOS functions of a program (run/dos/tfn.asm): files, search, spool."""
    assemble(opt.tpcnet + '/run/dos/tfn.asm', d + '/TFN.COM')
    r = Rig(d, [d + '/TFN.COM'])
    try:
        out = []
        for k in (2, 3):
            for n in os.listdir(d + '/A'):
                os.remove(f'{d}/A/{n}')
            put(d + '/A/ONE.TXT', b'1' * 128 + b'2' * 128)
            put(d + '/B/TWO.TXT', b'3' * 128)
            r.run(k, f'a:tfn > g:out{k}.txt')
            out.append((get(f'{d}/B/OUT{k}.TXT') or b'').decode('cp437').splitlines())
        check('both APs get the same answers', len(out[0]) == 43 and out[0] == out[1], out)
        ax = {}     # AX by function, C = C-function, T = T-function, number in hex
        for l in out[0]:
            ax.setdefault(l[:3], []).append(l[4:8])
        for f, want in dict(C0F='0000 00FF 00FF 0000', C14='0000 0000', C21='0000', C23='0000',
                            C10='0000 0000 0000', C11='0000', C12='00FF 00FF', C16='0000', C15='0000', C1E='0000',
                            C17='0000', C13='0000 00FF', C19='0000 0006', C63='00FF', T13='0084 00FF').items():
            check(f'{f} returns {want}', ' '.join(ax.get(f, [])) == want, ax.get(f))
        if opt.k:
            print('\n'.join(out[0]))
    finally:
        r.close()


def test_print(d):
    """TurboDOS/PC's TURBOPRN, PRINT, PRINTER and DATETIME."""
    files = []
    for n in ('turboprn.com', 'print.com', 'printer.com', 'datetime.com'):
        files.append(f'{d}/{n.upper()}')
        shutil.copyfile(f'{opt.tpcfiles}/{n}', files[-1])
    r = Rig(d, files, ['A:TURBOPRN'])
    try:
        put(d + '/A/ONE.TXT', b'first file\r\n')

        def jobs():
            fs = [f'{d}/spool/{n}' for n in os.listdir(d + '/spool') if n.endswith('.prn')]
            return [get(f).rstrip(b'\0') for f in sorted(fs, key=os.path.getmtime)]

        for k in (2, 3):
            s = r.run(k, 'a:print')
            check(f'AP {k}: PRINT shows LOCAL at first', 'LOCAL' in s, s)
            old = len(jobs())
            s = r.run(k, 'a:print d=f q=a')
            check(f'AP {k}: PRINT D=F Q=A', 'DRIVE F' in s and 'QUEUE A' in s, s)
            r.run(k, 'copy f:one.txt prn')
            spool = os.listdir(d + '/A')
            s = r.run(k, 'a:print')
            time.sleep(1)
            new = jobs()[old:]
            check(f'AP {k}: spooled to a file on tdfsd, printed, file deleted', any(n.startswith('-PRINT-A') for n in spool) and
                  len(new) == 1 and b'first file' in new[0] and not [n for n in os.listdir(d + '/A') if n.startswith('-')],
                  f'{spool} {new} {s}')
            s = r.run(k, 'a:print p=a')
            check(f'AP {k}: PRINT P=A', 'PRINTER A' in s, s)
            old = len(jobs())
            for i in range(5):
                r.run(k, 'copy f:one.txt prn')
            s = r.run(k, 'a:print')
            time.sleep(1)
            new = jobs()[old:]
            check(f'AP {k}: five copies in one job of the printer', len(new) == 1 and new[0].count(b'first file') == 5, new)
            s = r.run(k, 'dir a:')
            check(f'AP {k}: A: is read while TURBOPRN is active', 'CKTRDR' in s, s)
            r.run(k, 'a:print l')
            s = r.run(k, 'a:datetime')
            r.begin(k, 'date')
            s = r.wait('nter new date', 20, k)
            check(f'AP {k}: DATETIME sets the date of the server', re.search(time.strftime('%m-%d-(20)?%y'), s) is not None, s)
            r.type('\n')
            r.end(k)
    finally:
        r.close()


names = opt.tests or [n for n in 'drives net restart prompt locks functions print'.split() if n != 'print' or opt.tpcfiles]
if any('test_' + n not in globals() for n in names):
    raise SystemExit(__doc__)
for name in names:
    work = tempfile.mkdtemp(prefix='fdaptest-')
    print(f'== {name} ({work})', flush=True)
    before = len(fails)
    try:
        globals()['test_' + name](work)
    finally:
        if opt.k or len(fails) > before:
            print('kept ' + work)
        else:
            shutil.rmtree(work)
print(f'{len(fails)} failed' if fails else 'all passed')
sys.exit(bool(fails))
