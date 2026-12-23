#!/usr/bin/env python3
"""clocktest.py - the battery clock at cold start (RTCPC) and DATE, in QEMU
with the PC-screen build: one VM per date, on the master and on AP 1.

usage: clocktest.py IMAGE
IMAGE   made by pcsmp/mkfatimg.sh (it is not changed)
Keys go in through QEMU's monitor, the text comes out of the video memory.
The VMs run two at a time, without a network.
"""
import os, re, socket, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime, timedelta

if len(sys.argv) != 2: sys.exit(__doc__)
IMAGE = os.path.abspath(sys.argv[1])
RUN = tempfile.TemporaryDirectory(prefix='clocktest-')
KEYS = {' ': 'spc', '\r': 'ret', ':': 'shift-semicolon'}
# What the battery clock says at power on. The last two pass midnight.
DATES = ('2026-12-23T21:15:00', '2000-02-29T12:00:00', '1999-12-31T23:59:40', '2028-12-31T23:59:40')

class VM:
    def __init__(self, n, base):
        self.base, self.lines, self.failed = datetime.fromisoformat(base), [], 0
        self.dump, mon = f'{RUN.name}/screen{n}', f'{RUN.name}/mon{n}'
        self.start = time.time()
        self.qemu = subprocess.Popen(['qemu-system-i386', '-machine', 'pc', '-m', '64', '-smp', '2', '-display', 'none',
                                      '-boot', 'c', '-drive', f'file={IMAGE},format=raw,if=ide,snapshot=on', '-nic', 'none',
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
        print('\n'.join(self.lines), flush=True)
        return self.failed

with ThreadPoolExecutor(2) as pool:
    failed = sum(pool.map(lambda a: VM(*a).run(), enumerate(DATES)))
print('RESULT', 'FAIL' if failed else 'PASS', f'failed={failed}')
sys.exit(1 if failed else 0)
