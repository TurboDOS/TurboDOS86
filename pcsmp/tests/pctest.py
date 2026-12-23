#!/usr/bin/env python3
"""pctest.py - the PC-screen build (CONVC) in QEMU: a program on AP 1 takes the
console of AP 2 and gives it back (functions 245-247 of MON32).

usage: pctest.py [IMAGE [CONTAKE.386]]
Keys go in through QEMU's monitor, the text comes out of the video memory.
Defaults: work/pcsmp-pc.img (pcsmp/mkfatimg.sh work/pcsmp-pc.img) and
work/tpc3test/CONTAKE.386 (tests/build.sh). Uses no network port.
"""
import os, re, shutil, socket, subprocess, sys, tempfile, time

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
IMAGE = sys.argv[1] if len(sys.argv) > 1 else f'{REPO}/work/pcsmp-pc.img'
PROG = sys.argv[2] if len(sys.argv) > 2 else f'{REPO}/work/tpc3test/CONTAKE.386'
RUN = tempfile.mkdtemp(prefix='pctest-', dir=f'{REPO}/work')
KEYS = {' ': 'spc', '\r': 'ret', '.': 'dot', ':': 'shift-semicolon', '\x1d': 'ctrl-bracket_right',
        '\x13': 'ctrl-s', '\x03': 'ctrl-c'}
failed = 0

def monitor(line):
    mon.sendall(line.encode() + b'\n'); out = b''
    while not out.endswith(b'(qemu) '): out += mon.recv(4096)

def key(name): monitor(f'sendkey {name} 20'); time.sleep(0.05)

def typed(text):
    for c in text: key(KEYS.get(c) or (f'shift-{c.lower()}' if c.isupper() else c))

def screen():
    monitor(f'pmemsave 0xb8000 4000 "{RUN}/screen.bin"')
    d = open(f'{RUN}/screen.bin', 'rb').read()[::2].decode('cp437')
    return [d[i:i + 80].rstrip() for i in range(0, 2000, 80)]

def show(k): key(f'alt-f{k}'); time.sleep(0.3)

def wait(done, what, seconds=30):
    global failed
    end = time.time() + seconds
    while True:
        s = screen()
        if done([x for x in s[:24] if x.strip()]): print('PASS', what, flush=True); return True
        if time.time() > end:
            failed += 1; print('FAIL', what, '\n     ' + '\n     '.join(x for x in s if x), flush=True); return False
        time.sleep(0.3)

def prompt(s): return s and re.search(r'(^|\s)0?A(\\\S*)?}$', s[-1])
def says(text): return lambda s: any(text in x for x in s)

disk = f'{RUN}/disk.img'; shutil.copyfile(IMAGE, disk)
subprocess.run(['mcopy', '-o', '-i', f'{disk}@@1048576', PROG, '::/'], check=True)
qemu = subprocess.Popen(['qemu-system-i386', '-machine', 'pc', '-m', '64', '-smp', '4', '-display', 'none', '-boot', 'c',
                         '-drive', f'file={disk},format=raw,if=ide', '-netdev', 'hubport,id=n0,hubid=0',
                         '-device', 'virtio-net-pci,netdev=n0,disable-modern=on', '-monitor', f'unix:{RUN}/mon,server=on,wait=off'],
                        stdin=subprocess.DEVNULL)
try:
    mon = socket.socket(socket.AF_UNIX)
    for i in range(50):
        try: mon.connect(f'{RUN}/mon'); break
        except OSError: time.sleep(0.2)
    while not mon.recv(4096).endswith(b'(qemu) '): pass
    wait(prompt, 'the master boots', 120)
    show(1); wait(prompt, 'AP 1 has a prompt', 60)
    show(2); wait(prompt, 'AP 2 has a prompt', 60)
    for n, end in enumerate(('\x1d', '\x13\x03', '\x1d')):
        show(1); typed(f'CONTAKE {"H " if n == 1 else ""}2\r')
        wait(says('WAITING' if n == 1 else 'TAKEN 2'), f'{n + 1}: a program on AP 1 takes the console of AP 2')
        show(2); wait(lambda s: s[-1] == '[This console is in use by Telnet]', f'{n + 1}: AP 2 shows that')
        typed('lost\r'); time.sleep(0.5); wait(lambda s: s[-1] == '[This console is in use by Telnet]', f'{n + 1}: keys on AP 2 do nothing')
        show(1)
        if n != 1:
            typed('DIR CONTAKE.386\r'); wait(lambda s: says('1 FILE')(s) and prompt(s), f'{n + 1}: a command from AP 1 runs on AP 2')
        typed(end); wait(says('RELEASED') if n != 1 else prompt, f'{n + 1}: the program on AP 1 ends')
        show(2); wait(says('[Telnet has released this console]'), f'{n + 1}: AP 2 shows that')
        typed('DIR CONTAKE.386\r'); wait(lambda s: s and says('1 FILE')(s) and prompt(s), f'{n + 1}: AP 2 has its console back')
        wait(lambda s: not any('lost' in x for x in s), f'{n + 1}: the keys typed meanwhile are gone')
finally:
    qemu.terminate(); qemu.wait()
    os.unlink(disk)
print('RESULT', 'FAIL' if failed else 'PASS', f'failed={failed}', RUN if failed else '')
if not failed: shutil.rmtree(RUN)
sys.exit(1 if failed else 0)
