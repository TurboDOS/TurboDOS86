#!/usr/bin/env python3
"""fanledtest.py - the line editor FANLED on the PC screen (CONVC) in QEMU,
on the master and on AP 1: at the command prompt and in C-function 10.

usage: fanledtest.py [master|ap] [IMAGE [READBUF.CMD]]
master, ap   test only that one (two runs at the same time are fine)
Keys go in through QEMU's monitor, the text comes out of the video memory.
Defaults: work/pcsmp-pc.img (pcsmp/mkfatimg.sh work/pcsmp-pc.img) and
work/tpc3test/READBUF.CMD (tests/build.sh). Uses no network port.
"""
import os, re, shutil, socket, subprocess, sys, tempfile, time

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ONLY = sys.argv.pop(1) if sys.argv[1:2] in (['master'], ['ap']) else ''
IMAGE = sys.argv[1] if len(sys.argv) > 1 else f'{REPO}/work/pcsmp-pc.img'
PROG = sys.argv[2] if len(sys.argv) > 2 else f'{REPO}/work/tpc3test/READBUF.CMD'
RUN = tempfile.mkdtemp(prefix='fanledtest-', dir=f'{REPO}/work')
KEYS = {' ': 'spc', '.': 'dot', '*': 'shift-8', ':': 'shift-semicolon'}
failed = 0

def monitor(line):
    mon.sendall(line.encode() + b'\n'); out = b''
    while not out.endswith(b'(qemu) '): out += mon.recv(4096)

def typed(text):
    """Text, with other keys as {left}, {ctrl-k}: names of QEMU's sendkey."""
    for name, c in re.findall(r'\{([^}]+)\}|(.)', text):
        monitor('sendkey ' + (name or KEYS.get(c) or (f'shift-{c.lower()}' if c.isupper() else c)) + ' 15'); time.sleep(0.03)

def screen():
    monitor(f'pmemsave 0xb8000 4000 "{RUN}/screen.bin"')
    d = open(f'{RUN}/screen.bin', 'rb').read()[::2].decode('cp437')
    return [x for x in (d[i:i + 80].rstrip() for i in range(0, 1920, 80)) if x]

def wait(done, what, seconds=20):
    global failed
    end = time.time() + seconds
    while True:
        s = screen()
        if s and done(s): print('PASS', what, flush=True); return True
        if time.time() > end:
            failed += 1; print('FAIL', what, '\n     ' + '\n     '.join(s[-10:]), flush=True); return False
        time.sleep(0.15)

def shows(text): return lambda s: s[-1] == text

def line(keys, want, what, room=80, look=None):
    """Edit a line for READBUF. look: how the line has to look before Return."""
    typed(f'READBUF {room}{{ret}}')
    if not wait(shows('line:'), f'{what}: READBUF {room} asks'): return
    typed(keys)
    if look is not False: wait(shows(('line: ' + (want if look is None else look)).rstrip()), f'{what}: on the screen')
    typed('{ret}')
    out = f'[{want}] {len(re.sub(r"[\^]", "", want)):03d} guard ok'
    wait(lambda s: s[-1] == 'A}' and out in ''.join(x.ljust(80) for x in s[-6:]), f'{what}: {out[-70:]}')

disk = f'{RUN}/disk.img'; shutil.copyfile(IMAGE, disk)
subprocess.run(['mcopy', '-o', '-i', f'{disk}@@1048576', PROG, '::/'], check=True)
open(f'{RUN}/X.TXT', 'w').write('x\r\n')
subprocess.run(['mcopy', '-o', '-i', f'{disk}@@1048576', f'{RUN}/X.TXT', '::/ONE.TXT'], check=True)
subprocess.run(['mcopy', '-o', '-i', f'{disk}@@1048576', f'{RUN}/X.TXT', '::/TWO.TXT'], check=True)
qemu = subprocess.Popen(['qemu-system-i386', '-machine', 'pc', '-m', '64', '-smp', '3', '-display', 'none', '-boot', 'c',
                         '-drive', f'file={disk},format=raw,if=ide', '-net', 'none', '-monitor', f'unix:{RUN}/mon,server=on,wait=off'],
                        stdin=subprocess.DEVNULL)
try:
    mon = socket.socket(socket.AF_UNIX)
    for i in range(50):
        try: mon.connect(f'{RUN}/mon'); break
        except OSError: time.sleep(0.2)
    while not mon.recv(4096).endswith(b'(qemu) '): pass
    wait(shows('A}'), 'the master is up and takes Alt keys', 90)
    for key, who in (('alt-f12', 'the master'), ('alt-f1', 'AP 1')):
        if ONLY and ONLY != ('ap' if who == 'AP 1' else 'master'): continue
        time.sleep(1); typed(f'{{{key}}}')
        master = who == 'the master'       # its sign-on tells the two consoles apart
        if not wait(lambda s: s[-1] == 'A}' and master == any('PC SMP master' in x for x in s), f'--- {who} boots', 90): break
        # recall
        typed('{ctrl-r}{up}'); wait(shows('A}'), 'nothing to recall yet')
        typed('DIR ONE.TXT{ret}'); wait(lambda s: s[-1] == 'A}' and any('1 FILE' in x for x in s), 'a command')
        typed('{up}'); wait(shows('A}DIR ONE.TXT'), 'up: the last command')
        typed('{left}{left}{left}{left}{backspace}{backspace}{backspace}TWO'); wait(shows('A}DIR TWO.TXT'), 'and it can be changed')
        typed('{ret}'); wait(lambda s: s[-1] == 'A}' and any(x.endswith('A}DIR TWO.TXT') for x in s) and '1 FILE' in ' '.join(s[-4:]), 'Return in the middle of the line runs all of it')
        typed('{ret}{ctrl-r}'); wait(shows('A}DIR TWO.TXT'), 'Ctrl-R, after an empty line')
        typed('{ctrl-u}X{up}'); wait(shows('A}X'), 'no recall into a line that has text')
        typed('{backspace}DELETE *.TXT{ret}'); wait(lambda s: '(y/n)?' in s[-1], 'DELETE asks')
        typed('y{ret}'); wait(lambda s: s[-1].count('(y/n)?') and 'delete' in s[-1].lower(), 'and again')
        for i in range(2):
            typed('n{ret}'); time.sleep(1)
        wait(shows('A}'), 'DELETE is done')
        typed('{up}'); wait(shows('A}DELETE *.TXT'), 'the answers to DELETE are not what is recalled')
        typed('{ctrl-u}'); wait(shows('A}'), 'Ctrl-U')
        # editing, in a program
        line('ABCDEF{left}{left}X{right}Y', 'ABCDXEYF', 'arrows and inserting')
        line('ABCDEF{ctrl-b}{ctrl-b}X{ctrl-f}Y', 'ABCDXEYF', 'Ctrl-B, Ctrl-F')
        line('BCD{home}A{end}E{left}{home}{home}{left}1{ctrl-e}2{ctrl-a}3', '31ABCDE2', 'Home, End, Ctrl-A, Ctrl-E')
        line('ABCDEF{home}{delete}{right}{ctrl-d}{end}{delete}{backspace}', 'BDE', 'Del, Ctrl-D, Backspace')
        line('ABC DEF{left}{left}{left}{ctrl-k}{home}{ctrl-y}{ctrl-y}', 'DEFDEFABC ', 'Ctrl-K, Ctrl-Y')
        line('ABC DEF{left}{left}{left}{ctrl-x}{end}{ctrl-y}G', 'DEFABC G', 'Ctrl-X')
        line('ABCDEF{left}{left}{ctrl-u}GH', 'GH', 'Ctrl-U kills the line and goes on')
        line('AB{ctrl-q}{ctrl-a}{ctrl-t}CD{left}{left}{left}{left}{delete}{right}{backspace}E', 'ABECD', 'control characters')
        line('A{ctrl-q}{ctrl-k}B{home}X{right}{right}{right}Y', 'XA^KBY', 'one that stays')
        line('AB{f1}{f5}{pgup}{down}{insert}C', 'ABC', 'other keys do nothing')
        line('AB{esc}CD{left}E', 'AB^[CED', 'Esc is a character of its own')
        line('ABCDEFGHIJ', 'ABCDEFGH', 'no more than 8', 8)
        line('ABCDEFG{home}XYZ', 'XABCDEFG', 'the same when inserting', 8)
        line('{ctrl-u}ABCD{ctrl-u}{ctrl-y}{ctrl-y}{ctrl-y}', 'ABCDABCD', 'and with Ctrl-Y', 8)
        line('0123456789' * 4 + '{ctrl-u}' + '{ctrl-y}' * 7 + '{home}A', 'A' + '0123456789' * 24, 'a buffer of 241', 241, False)
        line('0123456789' * 5 + '{ctrl-u}' + '{ctrl-y}' * 5 + 'ABCDEFG{home}{ctrl-k}{ctrl-y}', '0123456789' * 25 + 'ABCDE', 'a buffer of 255', 255, False)
        typed('DIR TWO.TXT{ret}'); wait(lambda s: s[-1] == 'A}' and '1 FILE' in ' '.join(s[-4:]), 'the prompt still works')
finally:
    qemu.terminate(); qemu.wait()
    os.unlink(disk)
print('RESULT', 'FAIL' if failed else 'PASS', f'failed={failed}', RUN if failed else '')
if not failed: shutil.rmtree(RUN)
sys.exit(1 if failed else 0)
