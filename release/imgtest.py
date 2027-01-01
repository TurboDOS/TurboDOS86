#!/usr/bin/env python3
"""Rebuild both TurboDOS versions inside the PC release image and start again.

usage: imgtest.py IMAGE               ROMWBW: clone of RomWBW, for release/hd1k.py

Works on a copy, in QEMU. AP 1 rebuilds the 8086 version (K:) while AP 2
rebuilds the Z80 version under TZ80 (L:), after their objects, systems and
programs are deleted. Then DO INSTALL, a restart, and every file is compared
with the image as it was. Takes about 4 minutes without KVM.
"""
import os, re, shutil, socket, subprocess, sys, tempfile, time

image = os.path.abspath(sys.argv[1])
hd1k = os.path.expanduser(os.environ.get('ROMWBW', '~/src/RomWBW')) + '/release/hd1k.py'
tmp = tempfile.mkdtemp(prefix='pcimg-')
copy = shutil.copyfile(image, f'{tmp}/disk.img')
KEYS = {' ': 'spc', '\r': 'ret', '.': 'dot', ':': 'shift-semicolon', ';': 'semicolon', '*': 'shift-8',
        '=': 'equal', '-': 'minus', '/': 'slash'}


class PC:
    def __init__(self, name):
        self.path = f'{tmp}/{name}'
        self.qemu = subprocess.Popen(
            ['qemu-system-i386', '-machine', 'pc', '-smp', '4', '-m', '64', '-net', 'none', '-display', 'none',
             '-drive', f'file={copy},format=raw,if=ide', '-monitor', f'unix:{self.path},server=on,wait=off'],
            stdin=subprocess.DEVNULL)
        self.sock = socket.socket(socket.AF_UNIX)
        for i in range(50):
            try:
                self.sock.connect(self.path)
                break
            except OSError:
                time.sleep(0.2)
        self.answer()
        self.wait(120)

    def answer(self):
        out = b''
        while not out.endswith(b'(qemu) '):
            out += self.sock.recv(4096)

    def monitor(self, line):
        self.sock.sendall(line.encode() + b'\n')
        self.answer()

    def screen(self):
        self.monitor(f'pmemsave 0xb8000 4000 "{self.path}.scr"')
        d = open(f'{self.path}.scr', 'rb').read()[::2].decode('cp437')
        return [x for x in (d[i:i + 80].rstrip() for i in range(0, 1920, 80)) if x]

    def idle(self, last=''):
        s = self.screen()
        return bool(s) and re.search(r'(^|\s)\d*[A-P]}$', s[-1]) and any(last in x for x in s[-14:])

    def wait(self, seconds=60, last=''):
        end = time.time() + seconds
        while not self.idle(last):
            if time.time() > end:
                sys.exit('FAIL: no prompt\n' + '\n'.join(self.screen()))
            time.sleep(0.5)

    def console(self, ap):
        self.monitor(f'sendkey alt-f{ap}')
        time.sleep(0.5)

    def type(self, line):
        for c in line + '\r':
            self.monitor('sendkey ' + (KEYS.get(c) or (f'shift-{c.lower()}' if c.isupper() else c)) + ' 20')
            time.sleep(0.05)
        time.sleep(0.5)

    def cmd(self, line, seconds=60, last=''):
        self.type(line)
        self.wait(seconds, last)

    def quit(self):
        time.sleep(4)               # the system writes its buffers
        self.sock.sendall(b'quit\n')
        self.qemu.wait()


def files(img, number, user, name):
    subprocess.run([sys.executable, hd1k, 'extract', img, number, user, f'{tmp}/{name}'], check=True)
    return {f: open(f'{tmp}/{name}/{f}', 'rb').read() for f in os.listdir(f'{tmp}/{name}')}


pc = PC('first')
pc.console(1)
pc.wait()
for line in ('K:', '2:', 'DELETE *.O ;N', 'DELETE *.SYS ;N', 'DELETE *.CMD ;N', 'COPY 0A:DIR.CMD DIR.CMD ;N', '1:',
             'DELETE *.O ;N'):                  # DIR is C: made on Linux, not here
    pc.cmd(line)
pc.console(2)
pc.wait()
for line in ('L:', '4:', 'DELETE *.REL ;N', 'DELETE *.SYS ;N', 'DELETE *.COM ;N', '3:', 'DELETE *.REL ;N'):
    pc.cmd(line)
t = time.time()
pc.type('DO REBUILD')
pc.console(1)
pc.type('DO REBUILD')
pc.wait(1200, 'OSMASTFC.SYS OSSLAVFC.SYS')
print(f'8086: {time.time() - t:.0f} s')
pc.console(2)
pc.wait(1200, 'W55BNKM.SYS')
print(f'Z80: ready after {time.time() - t:.0f} s')
pc.console(1)
pc.cmd('DO INSTALL', 120, 'SYSJOIN.CMD 0A:')
pc.quit()

pc = PC('second')
for ap in (1, 2, 3):
    pc.console(ap)
    pc.wait()
pc.cmd('DIR *.SYS')
print('\n'.join(pc.screen()[-8:]))
pc.quit()

bad = 0
for number, user in (('0', '1'), ('0', '2'), ('1', '3'), ('1', '4')):
    a, b = files(image, number, user, f'old{user}'), files(copy, number, user, f'new{user}')
    diff = []
    for f in a:
        # TASM leaves what was in its buffer behind the end of an object
        whole = len(a[f]) - 128 if f.endswith('.O') else len(a[f])
        if len(a[f]) != len(b.get(f, '')) or a[f][:whole] != b[f][:whole]:
            diff.append(f)
    bad += len(diff)
    print(f'user {user}: {len(a)} files, different: {" ".join(diff) or "none"}')
for f, made in (('OSSLAVEF.SYS',) * 2, ('OSSLAVFC.SYS',) * 2, ('OSSLAVES.SYS', 'OSSLAVSF.SYS')):
    data = subprocess.run(['mtype', '-i', f'{copy}@@1M', f'::/{f}'], check=True, stdout=subprocess.PIPE).stdout
    same = data == open(f'{tmp}/old2/{made}', 'rb').read()
    bad += not same
    print(f'A:{f}:', 'same' if same else 'DIFFERENT')
print('PASS' if not bad else 'FAIL', tmp)
sys.exit(bad > 0)
