#!/usr/bin/env python3
"""prompttest.py - the command prompt, CD, DIR and user areas on the three kinds of
drives, in QEMU with the PC-screen build (CONVC): A: FAT, B: FAT, K: CP/M,
E: tdfsd.

usage: prompttest.py IMAGE TDFSD
IMAGE   made by pcsmp/mkfatimg.sh or live-demo/mkdemo.sh (a copy is used)
TDFSD   path of the tdfsd program
It needs TPC3CHLD.EXE and STAMPS.CMD in work/tpc3test (tests/build.sh).
Keys go in through QEMU's monitor, the text comes out of the video memory.
Ports: TCP 7960, UDP 7961 and 8111 of 127.0.0.1.
"""
import os, re, shutil, socket, struct, subprocess, sys, tempfile, time

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
if len(sys.argv) != 3: sys.exit(__doc__)
IMAGE, TDFSD = map(os.path.abspath, sys.argv[1:])
RUN = tempfile.mkdtemp(prefix='prompttest-', dir=f'{REPO}/work')
CHILD = f'{REPO}/work/tpc3test/TPC3CHLD.EXE'
KEYS = {' ': 'spc', '\r': 'ret', '.': 'dot', ':': 'shift-semicolon', '/': 'slash', '\\': 'backslash', ';': 'semicolon', '*': 'shift-8'}
PROMPT = re.compile(r'\d{0,2}[A-P](\\\S*)?}$')
failed = 0
pages = []                              # full screens of DIR

def monitor(line):
    mon.sendall(line.encode() + b'\n'); out = b''
    while not out.endswith(b'(qemu) '): out += mon.recv(4096)

def screen():
    monitor(f'pmemsave 0xb8000 4000 "{RUN}/screen.bin"')
    d = open(f'{RUN}/screen.bin', 'rb').read()[::2].decode('cp437')
    return [x for x in (d[i:i + 80].rstrip() for i in range(0, 1920, 80)) if x]

def settle(seconds):
    """The screen once it ends in a prompt and stands still."""
    end = time.time() + seconds; last = None
    while time.time() < end:
        s = screen()
        if s and s == last and PROMPT.match(s[-1].strip()): return s
        if s and s == last and s[-1].endswith('<CR> to Continue'): pages.append(s); monitor('sendkey ret'); time.sleep(0.3)
        last = s; time.sleep(0.2)
    return last

def check(ok, what, detail=()):
    global failed
    failed += not ok
    print('PASS' if ok else 'FAIL', what, *(f'\n     {x}' for x in ([] if ok else detail)), flush=True)

def run(line, prompt, *want, no=None):
    """Type a command: the next prompt, and texts its output must have."""
    before = screen()[-1].strip()
    for c in line + '\r':
        monitor('sendkey ' + (KEYS.get(c) or (f'shift-{c.lower()}' if c.isupper() else c)) + ' 20'); time.sleep(0.04)
    pages.clear(); time.sleep(0.4); s = settle(30)
    at = max((i for i, x in enumerate(s) if x.strip() == before + line), default=0)
    out = '\n'.join([x for p in pages for x in p] + s[at + 1:-1])  # a long DIR has several screens
    if not s or s[-1].strip() != prompt:         # the next steps build on this one
        check(False, f'{before}{line}  ->  {prompt}', s[-12:]); raise SystemExit(f'RESULT FAIL {RUN}')
    check(all(w in out for w in want) and not (no and no in out), f'{before}{line}  ->  {prompt}', s[-12:])

disk = f'{RUN}/disk.img'; shutil.copyfile(IMAGE, disk)
for name in ('ONFAT.TXT', 'INSUB.TXT'):
    open(f'{RUN}/{name}', 'w').write(name + '\r\n')
fat = f'{disk}@@1048576'
subprocess.run(['mmd', '-i', fat, '::/TSUB', '::/TSUB/DEEP'], check=True)
subprocess.run(['mcopy', '-o', '-i', fat, f'{RUN}/ONFAT.TXT', '::/'], check=True)
os.utime(f'{RUN}/INSUB.TXT', (time.mktime((2031, 7, 8, 9, 5, 0, 0, 0, -1)),) * 2)
subprocess.run(['mcopy', '-o', '-m', '-i', fat, f'{RUN}/INSUB.TXT', '::/TSUB/'], check=True)
subprocess.run(['mcopy', '-o', '-i', fat, CHILD, '::/CHILD.EXE'], check=True)
subprocess.run(['mcopy', '-o', '-i', fat, f'{os.path.dirname(CHILD)}/STAMPS.CMD', '::/'], check=True)
with open(disk, 'r+b') as f:            # an empty 8 MB CP/M slice (type 2Eh) after the FAT partition
    start = (f.seek(0, 2) // 512 + 2047) // 2048 * 2048
    f.seek(start * 512); f.write(b'\xE5' * (16384 * 512))
    f.seek(446 + 16); f.write(struct.pack('<8BII', 0, 0xFE, 0xFF, 0xFF, 0x2E, 0xFE, 0xFF, 0xFF, start, 16384))
    start += 16384                      # and a FAT drive of 16 MB, B:
    f.truncate((start + 32768) * 512)
    f.seek(446 + 32); f.write(struct.pack('<8BII', 0, 0xFE, 0xFF, 0xFF, 0x06, 0xFE, 0xFF, 0xFF, start, 32768))
fat = f'{disk}@@{start * 512}'
subprocess.run(['mformat', '-i', fat, '-T', '32768', '-h', '255', '-s', '63', '::'], check=True)
subprocess.run(['mmd', '-i', fat, '::/BSUB', '::/BSUB/DEEP'], check=True)
subprocess.run(['mcopy', '-i', fat, f'{RUN}/INSUB.TXT', '::/BSUB/DEEP/'], check=True)
for d in ('A/SUB/DEEP', 'A/5', 'spool'): os.makedirs(f'{RUN}/{d}')
for d, name in (('.', 'ROOT0'), ('SUB', 'NETSUB'), ('5', 'USER5')):
    open(f'{RUN}/A/{d}/{name}.TXT', 'w').write(name + '\r\n')
os.utime(f'{RUN}/A/ROOT0.TXT', (time.mktime((2024, 2, 29, 23, 58, 0, 0, 0, -1)),) * 2)
open(f'{RUN}/tdfsd.conf', 'w').write('node = 0x0101\nlisten = 127.0.0.1:7960\nether = udp:127.0.0.1:7961\nsysdir = A\n'
                                     'sysdrive = A\ndrive A = A\nspooldir = spool\n')

def server():
    return subprocess.Popen([TDFSD, '-c', 'tdfsd.conf'], cwd=RUN, stdout=open(f'{RUN}/tdfsd.log', 'a'), stderr=subprocess.STDOUT)

tdfsd = server()
qemu = subprocess.Popen(['qemu-system-i386', '-machine', 'pc', '-m', '64', '-smp', '3', '-display', 'none', '-boot', 'c',
                         '-drive', f'file={disk},format=raw,if=ide', '-netdev',
                         'dgram,id=n0,local.type=inet,local.host=127.0.0.1,local.port=8111,remote.type=inet,remote.host=127.0.0.1,remote.port=7961',
                         '-device', 'virtio-net-pci,netdev=n0,disable-modern=on', '-monitor', f'unix:{RUN}/mon,server=on,wait=off'],
                        stdin=subprocess.DEVNULL)
try:
    mon = socket.socket(socket.AF_UNIX)
    for i in range(50):
        try: mon.connect(f'{RUN}/mon'); break
        except OSError: time.sleep(0.2)
    while not mon.recv(4096).endswith(b'(qemu) '): pass
    for key, who in (('alt-f12', 'the master'), ('alt-f1', 'AP 1')):
        time.sleep(1); monitor(f'sendkey {key}'); time.sleep(0.5); s = settle(90)
        check(s and s[-1].strip() == 'A}' and not any('ROOT0' in x for x in s), f'{who} boots and shows A}}', s)
        # FAT: no user number, the path, "\" in a path
        run('CD TSUB', r'A\TSUB}')
        run('DIR INSUB.TXT', r'A\TSUB}', '1 FILE')
        run('CD \\', 'A}')
        run('CD \\TSUB\\DEEP', r'A\TSUB\DEEP}')
        run('CD ..', r'A\TSUB}')
        run('CD\\', 'A}')
        run('CD TSUB \\DIR INSUB.TXT', r'A\TSUB}', '1 FILE')
        run('MKDIR \\TSUB\\NEW', r'A\TSUB}')
        run('CD NEW', r'A\TSUB\NEW}')
        run('0:', r'A\TSUB\NEW}')
        # RMDIR leaves a current directory alone
        run('RMDIR \\TSUB\\NEW', r'A\TSUB\NEW}', 'Unable to remove directory (not empty, in use')
        run('RMDIR ../NEW', r'A\TSUB\NEW}', 'Unable to remove directory (not empty, in use')
        run('MKDIR IN', r'A\TSUB\NEW}')
        run('CD \\', 'A}')
        run('RMDIR \\TSUB\\NEW', 'A}', 'Unable to remove')   # not empty
        run('RMDIR \\TSUB\\NEW\\IN', 'A}', no='Unable')
        run('RMDIR \\TSUB\\NEW', 'A}', no='Unable')
        run('CD \\TSUB\\NEW', 'A}', 'Invalid directory')
        run('DIR ONFAT.TXT\\DIR K:', 'A}', '1 FILE', 'No file')
        # DIR: directories, dates, other directories (the current one stays)
        run('DIR TSUB', 'A}', '1 SUBDIRECTORY, 1 FILE 2K, ', 'Directory of A:/TSUB      FAT', '\nDEEP     <DIR>      INSUB   .TXT    2K', no='<CR>')
        run('DIR /TSUB/*.TXT ;D', 'A}', '2031-07-08 09:05  INSUB.TXT', 'Directory of A:/TSUB/*.TXT ', no='DEEP')
        run('DIR TSUB/DEEP', 'A}', 'No file', 'Directory of A:/TSUB/DEEP ')
        run('DIR TSUB/NOFILE.TXT', 'A}', 'No file', 'Directory of A:/TSUB/NOFILE.TXT ')
        run('DIR NODIR/X.TXT', 'A}', 'Directory not found')
        run('CD TSUB', r'A\TSUB}')
        run('DIR', r'A\TSUB}', '1 FILE ', 'Directory of A:/TSUB ')
        # other drives: with a path of more than 8 characters, the FCB of the system has no drive
        run('DIR B:/BSUB/DEEP/INSUB.TXT', r'A\TSUB}', '1 FILE ', 'Directory of B:/BSUB/DEEP/INSUB.TXT ')
        run('DIR B:BSUB/DEEP', r'A\TSUB}', '1 FILE ', 'Directory of B:/BSUB/DEEP ')
        run('DIR 0E:/SUB/DEEP ;D', r'A\TSUB}', 'No file', 'Directory of E:/SUB/DEEP  TDFSD')
        run('DIR 5E:/SUB/DEEP', r'A\TSUB}', 'No directories on this drive')
        run('DIR 40B:/BSUB/DEEP', r'A\TSUB}', 'Invalid user number')
        run('DIR 256B:/BSUB/DEEP', r'A\TSUB}', 'Invalid user number')
        run('DIR DEEP', r'A\TSUB}', 'No file', 'Directory of A:/TSUB/DEEP ')
        run('DIR ../ONFAT.TXT', r'A\TSUB}', '1 FILE ')
        run('DIR ..', r'A\TSUB}', 'Directory of A:/ ', 'TSUB     <DIR>', 'ONFAT')
        run('CD \\', 'A}')
        run('DIR ;D', 'A}', ' SUBDIRECTOR')
        check(len(pages) and all(len(p) <= 24 for p in pages), f'DIR ;D stops at a full screen: {len(pages)}', [x for p in pages for x in p])
        # the user number is kept for the drives that have user areas
        run('5:', 'A}')
        run('DIR ONFAT.TXT', 'A}', '1 FILE')
        run('COPY 5A:ONFAT.TXT 0A:ONFAT.TXT ;N', 'A}', 'not found')
        run('DIR ONFAT.TXT', 'A}', '1 FILE')
        run('K:', '5K}')
        run('DIR', '5K}', 'No file', 'Directory of K: user 5    CP/M')                 # DIR comes from A:
        run('COPY 0A:ONFAT.TXT ONCPM.TXT', '5K}', 'copied')
        run('DIR', '5K}', '1 FILE')
        run('A:DIR', '5K}', '1 FILE')
        run('DIR ;D', '5K}', '  ONCPM.TXT', 'Directory of K: user 5 ')
        run('DIR SUB/X', '5K}', 'No directories on this drive')
        run('DIR A:TSUB', '5K}', '1 FILE ', 'Directory of A:/TSUB ')    # FAT has no user areas
        run('DIR 0A:TSUB', '5K}', '1 FILE ', 'Directory of A:/TSUB ')
        run('A:STAMPS ONCPM.TXT', '5K}', '00 0000 0000 0000 0000')  # C-function 102: a file, but no dates
        run('A:STAMPS NOFILE.TXT', '5K}', 'FF')
        run('CHILD', '5K}', 'CHILD_EXE:OK')                 # an .EXE from A:
        run('5:DIR', '5K}', 'not found')
        run('CD', '5K}', 'Not a FAT drive')
        run('0:', '0K}')
        run('DIR', '0K}', 'No file')
        run('5:', '5K}'); run('DELETE ONCPM.TXT', '5K}')
        run('12:', '12K}')
        # tdfsd: both
        run('0E:', '0E}')
        run('CD \\SUB\\DEEP', r'0E\SUB\DEEP}')
        run('CD ..', r'0E\SUB}')
        run('DIR', r'0E\SUB}', 'NETSUB')
        run('DIR ../ROOT0.TXT ;D', r'0E\SUB}', '2024-02-29 23:58  ROOT0.TXT')
        run('DIR DEEP', r'0E\SUB}', 'No file', 'Directory of E:/SUB/DEEP ')
        run('DIR 5:', r'0E\SUB}', 'USER5', 'Directory of E: user 5 ', no='SUB')
        run('5:', '5E}')
        run('DIR', '5E}', 'USER5')
        run('A:STAMPS USER5.TXT', '5E}', '00 0000 0000 0000 0000')
        run('A:STAMPS ROOT0.TXT', '5E}', 'FF')
        run('CD', '5E}', 'belong to user 0')
        run('CD \\', '5E}', 'belong to user 0')
        run('0:', r'0E\SUB}')
        run('CD \\', '0E}')
        run('CD 5', '0E}', 'Invalid directory')
        run('DIR', '0E}', 'ROOT0', no='USER5')
        run('DIR', '0E}', 'Directory of E:/ ', '1 SUBDIRECTORY', 'SUB      <DIR>', no='5        <DIR>')   # user areas are not listed
        run('A:STAMPS ROOT0.TXT', '0E}', '00 0000 0000 41DD 2358')  # 29 Feb 2024
        run('A:STAMPS SUB', '0E}', 'FF')
        run('A:', 'A}')
        if who == 'AP 1':               # the current directory of another processor
            run('CD \\TSUB\\DEEP', r'A\TSUB\DEEP}')
            monitor('sendkey alt-f12'); time.sleep(0.5); settle(10)
            run('RMDIR \\TSUB\\DEEP', 'A}', 'Unable to remove')
            monitor('sendkey alt-f1'); time.sleep(0.5); settle(10)
            run('CD \\', 'A}')
            monitor('sendkey alt-f12'); time.sleep(0.5); settle(10)
            run('RMDIR \\TSUB\\DEEP', 'A}', no='Unable')
            run('CD \\TSUB\\DEEP', 'A}', 'Invalid directory')
        check(open(f'{RUN}/tdfsd.log').read().count('error') == 0, 'no errors in the log of tdfsd')
finally:
    qemu.terminate(); qemu.wait()
    tdfsd.terminate(); tdfsd.wait()
    os.unlink(disk)
print('RESULT', 'FAIL' if failed else 'PASS', f'failed={failed}', RUN if failed else '')
if not failed: shutil.rmtree(RUN)
sys.exit(1 if failed else 0)
