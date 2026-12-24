#!/usr/bin/env python3
"""clocktest.py - the battery clock at cold start (RTCPC), DATE and the dates of
files on FAT, in QEMU with the PC-screen build, on the master and on AP 1: one
VM per date, and one more that changes files.

usage: clocktest.py IMAGE
IMAGE   made by pcsmp/mkfatimg.sh (it is not changed)
It needs REWRITE.CMD and STAMPS.CMD in work/tpc3test (tests/build.sh) and mtools.
Keys go in through QEMU's monitor, the text comes out of the video memory.
The VMs run three at a time, without a network.
"""
import os, re, shutil, socket, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime, timedelta, timezone

if len(sys.argv) != 2: sys.exit(__doc__)
IMAGE = os.path.abspath(sys.argv[1])
TOOLS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../work/tpc3test')
RUN = tempfile.TemporaryDirectory(prefix='clocktest-')
KEYS = {' ': 'spc', '\r': 'ret', ':': 'shift-semicolon', '.': 'dot', '?': 'shift-slash', ';': 'semicolon'}
# What the battery clock says at power on. The last two pass midnight.
DATES = ('2026-12-23T21:15:00', '2000-02-29T12:00:00', '1999-12-31T23:59:40', '2028-12-31T23:59:40')

class VM:
    def __init__(self, n, base, disk=None):
        self.base, self.lines, self.failed = datetime.fromisoformat(base), [], 0
        self.dump, mon = f'{RUN.name}/screen{n}', f'{RUN.name}/mon{n}'
        self.start = time.time()
        self.qemu = subprocess.Popen(['qemu-system-i386', '-machine', 'pc', '-m', '64', '-smp', '2', '-display', 'none',
                                      '-boot', 'c', '-drive', f'file={disk or IMAGE},format=raw,if=ide,snapshot={"off" if disk else "on"}', '-nic', 'none',
                                      '-rtc', f'base={base},clock=vm', '-monitor', f'unix:{mon},server=on,wait=off'],
                                     stdin=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.mon = socket.socket(socket.AF_UNIX)
        for i in range(50):
            try: self.mon.connect(mon); break
            except OSError: time.sleep(0.2)
        self.answer()

    def answer(self):
        out = b''
        while not out.endswith(b'(qemu) '): out += self.mon.recv(4096)

    def monitor(self, line):
        self.mon.sendall(line.encode() + b'\n'); self.answer()

    def screen(self):
        self.monitor(f'pmemsave 0xb8000 4000 "{self.dump}"')
        d = open(self.dump, 'rb').read()[::2].decode('cp437')
        return [x for x in (d[i:i + 80].rstrip() for i in range(0, 1920, 80)) if x]

    def wait(self, end, seconds=30):
        """The screen once its last line matches and it stands still."""
        stop, last = time.time() + seconds, None
        while time.time() < stop:
            s = self.screen()
            if s and s == last and re.search(end, s[-1].strip()): return s
            last = s; time.sleep(0.2)
        raise TimeoutError('\n     '.join([f'no {end!r} on the screen'] + last[-8:]))

    def type(self, text, end=r'}$'):
        for c in text + '\r':
            self.monitor('sendkey ' + (KEYS.get(c) or (f'shift-{c.lower()}' if c.isupper() else c)) + ' 20'); time.sleep(0.04)
        time.sleep(0.5)
        return self.wait(end)

    def check(self, ok, what, detail=()):
        self.failed += not ok
        self.lines.append(' '.join(['PASS' if ok else 'FAIL', what, *(f'\n     {x}' for x in ([] if ok else detail))]))

    def shows(self, what, base, since):
        """DATE must show base plus the time that has passed at most."""
        s = self.type('DATE')
        m = re.fullmatch(r'Date: (.{9})', s[-3]), re.fullmatch(r'Time: (.{8})', s[-2])
        try: t = datetime.strptime(f'{m[0][1]} {m[1][1]}', '%d %b %y %H:%M:%S')
        except (TypeError, ValueError): t = datetime.min
        self.check(base <= t <= base + timedelta(seconds=time.time() - since + 5), f'{what}: {" ".join(s[-3:-1])}', s[-6:])
        return t

    def run(self):
        try:
            for key, who in (('alt-f12', 'the master'), ('alt-f1', 'AP 1')):
                time.sleep(1); self.monitor(f'sendkey {key}'); time.sleep(0.5); self.wait('}$', 90)
                if self.base.second: time.sleep(max(0, self.start + 25 - time.time()))      # until midnight has passed
                t = self.shows(f'{self.base}, {who}', self.base, self.start)
                if self.base.second:
                    self.check(t.date() > self.base.date(), f'{self.base}, {who} is past midnight')
            if self.base.year == 2026:          # set it on the AP, see it on the master
                self.type('DATE SET', r'^Date: 23 Dec 26$')
                self.type('29 FEB 27', r'^Date: 23 Dec 26$')        # no such day: asked again
                self.type('29 FEB 28', r'^Time: ')
                self.type('23:59:58'); since = time.time()
                self.monitor('sendkey alt-f12'); time.sleep(3)
                self.shows('set on AP 1 to 29 Feb 28 23:59:58, the master', datetime(2028, 3, 1), since)
        except TimeoutError as e:
            self.check(False, f'{self.base}: {e}')
        finally:
            self.qemu.terminate(); self.qemu.wait()
        return self.report()

    def report(self):
        print('\n'.join(self.lines), flush=True)
        return self.failed

def fat_dates():
    """Change files on a copy of the disk, then look at its directory with mtools."""
    disk, old, base = f'{RUN.name}/disk.img', datetime(1994, 5, 6, 7, 8, 10), datetime(2026, 12, 23, 21, 15)
    shutil.copyfile(IMAGE, disk)
    env = dict(os.environ, TZ='UTC', MTOOLSRC='/dev/null')
    def mtool(*args): return subprocess.run(args, check=True, env=env, capture_output=True, text=True).stdout
    def date(name):
        name, _, ext = name.partition('.')
        m = re.search(rf'^{name} +{ext} +(\S+) +(\S+) +(\S+)', mtool('mdir', '-i', f'{disk}@@1048576', '::/'), re.M)
        return (m[1], datetime.strptime(f'{m[2]} {m[3]}', '%Y-%m-%d %H:%M')) if m else (None, datetime.min)
    f = f'{RUN.name}/f'
    open(f, 'wb').write(b'x' * 1000); os.utime(f, (old.replace(tzinfo=timezone.utc).timestamp(),) * 2)
    names = [k + n for n in '01' for k in ('SRC', 'SAME', 'REN', 'READ', 'DEL')]
    for n in names: mtool('mcopy', '-m', '-i', f'{disk}@@1048576', f, f'::/{n}.TXT')
    for u in 'REWRITE', 'STAMPS': mtool('mcopy', '-i', f'{disk}@@1048576', f'{TOOLS}/{u}.CMD', '::/')
    vm = VM('fat', base.isoformat(), disk)
    try:
        for n, key in (('0', 'alt-f12'), ('1', 'alt-f1')):
            time.sleep(1); vm.monitor(f'sendkey {key}'); time.sleep(0.5); vm.wait('}$', 90)
            for line in (f'COPY SRC{n}.TXT NEW{n}.TXT', f'REWRITE SAME{n}.TXT', f'RENAME REN{n}.TXT REND{n}.TXT',
                         f'TYPE READ{n}.TXT', f'COPY SRC{n}.TXT DEL{n}.TXT ;N', f'MKDIR SUB{n}'):
                s = vm.type(line)
                if line.startswith('REWRITE'): vm.check('rewritten' in s, line, s[-6:])
            # C-function 102: AL, create stamp (none), day from 1 Jan 1978 = 1, hour, minute
            now = [f'00 0000 0000 {(base - datetime(1977, 12, 31)).days:04X} 21{m}' for m in ('15', '16')]
            for name, want in ((f'NEW{n}.TXT', now), (f'SAME{n}.TXT', now),
                               (f'READ{n}.TXT', [f'00 0000 0000 {(old - datetime(1977, 12, 31)).days:04X} 0708']),
                               ('NOFILE.TXT', ['FF']), (f'SUB{n}', ['FF']), ('READ?.TXT', ['FF'])):
                s = vm.type(f'STAMPS {name}')
                vm.check(s[-2] in want, f'STAMPS {name}: {s[-2]}', want)
        time.sleep(12)                                      # the buffer flusher
        end = base + timedelta(seconds=time.time() - vm.start + 5)
    finally:
        vm.qemu.terminate(); vm.qemu.wait()
    for n, who in (('0', 'the master'), ('1', 'AP 1')):
        for name, size, new in ((f'NEW{n}.TXT', '1024', True), (f'SAME{n}.TXT', '1000', True), (f'DEL{n}.TXT', '1024', True),
                                (f'SUB{n}', '<DIR>', True), (f'REND{n}.TXT', '1000', False), (f'READ{n}.TXT', '1000', False),
                                (f'SRC{n}.TXT', '1000', False)):
            got, d = date(name)
            vm.check(got == size and (base <= d <= end if new else d == old.replace(second=0)),
                     f'{who}: {name} {got} {d}, ' + ('changed' if new else 'date kept'))
    # "." and ".." of a new directory, and fsck
    out = mtool('mdir', '-i', f'{disk}@@1048576', '::/SUB0')
    vm.check(len(re.findall(r'^\.\.? .*2026-12-23', out, re.M)) == 2, 'dates of . and ..', out.split('\n'))
    return vm.report()

with ThreadPoolExecutor(3) as pool:
    fat = pool.submit(fat_dates)
    failed = sum(pool.map(lambda a: VM(*a).run(), enumerate(DATES))) + fat.result()
print('RESULT', 'FAIL' if failed else 'PASS', f'failed={failed}')
sys.exit(1 if failed else 0)
