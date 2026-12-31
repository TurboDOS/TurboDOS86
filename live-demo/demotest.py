#!/usr/bin/env python3
"""demotest.py - boot the live demo in QEMU and go through its walkthrough.

usage: demotest.py [img|iso] [--tdfsd PATH]
Runs run-qemu.sh on work/turbodos86-demo.img (a copy) or .iso, types on the PC
keyboard through QEMU's monitor and reads the text from the video memory.
img also links the system in A:\\BUILD and compares it with pcsmp/build.sh, and
starts the other entries of the boot menu for the PC screen: FreeDOS, and FreeDOS
on CPU 3. SSH and SFTP need ssh, sftp and sshpass on this machine.
With --tdfsd it starts that tdfsd and uses drive E: too.
Ports: TCP 2399, 2398 and 7980, UDP 7981, 8131 and 8132 of 127.0.0.1 (iso: 100 more).
"""
import argparse, os, re, shutil, socket, subprocess, sys, tempfile, time

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ap = argparse.ArgumentParser()
ap.add_argument('mode', nargs='?', choices=('img', 'iso'), default='img')
ap.add_argument('--tdfsd', help='path of the tdfsd program')
opt = ap.parse_args()
OFF = 100 if opt.mode == 'iso' else 0
TELNET, SSH, SERVE, ETHER = 2399 + OFF, 2398 + OFF, 7980 + OFF, 7981 + OFF
RUN = tempfile.mkdtemp(prefix='demotest-', dir=f'{REPO}/work')
KEYS = {' ': 'spc', '\r': 'ret', '.': 'dot', ':': 'shift-semicolon', '/': 'slash', '-': 'minus',
        '_': 'shift-minus', ';': 'semicolon', ',': 'comma', '>': 'shift-dot', '\\': 'backslash', '\x13': 'ctrl-s', '\x03': 'ctrl-c', '\x12': 'ctrl-r',
        '=': 'equal'}
failed = 0


def monitor(line):
    mon.sendall(line.encode() + b'\n')
    out = b''
    while not out.endswith(b'(qemu) '):
        out += mon.recv(4096)


def typed(text):
    for c in text:
        monitor('sendkey ' + (KEYS.get(c) or (f'shift-{c.lower()}' if c.isupper() else c)) + ' 20')
        time.sleep(0.05)


def screen():
    monitor(f'pmemsave 0xb8000 4000 "{RUN}/screen.bin"')
    d = open(f'{RUN}/screen.bin', 'rb').read()[::2].decode('cp437')
    return [x for x in (d[i:i + 80].rstrip() for i in range(0, 1920, 80)) if x]


def show(k):
    monitor(f'sendkey alt-f{k}')
    time.sleep(0.4)


def check(ok, what, detail=()):
    global failed
    failed += not ok
    print('PASS' if ok else 'FAIL', what, *(f'\n     {x}' for x in ([] if ok else detail)), flush=True)
    if not ok:
        raise SystemExit(f'RESULT FAIL {RUN}')      # the next steps build on this one


def wait(done, what, seconds=30):
    end = time.time() + seconds
    while not done(s := screen()):
        if time.time() > end:
            return check(False, what, s)
        time.sleep(0.3)
    return check(True, what)


def prompt(s):
    return bool(s) and bool(re.search(r'(^|\s)A(\\\S*)?}$', s[-1]))


def run(line, *want, seconds=30, what=None):
    """Type a command; its output must show every text in want, then a prompt."""
    typed(line + '\r')

    def done(s):
        at = max((i for i, x in enumerate(s) if x.strip().upper().endswith('}' + line.upper())), default=0)
        out = '\n'.join(s[at + 1:])
        return prompt(s) and len(s) > at + 1 and all(w in out for w in want)
    return wait(done, what or line, seconds)


os.makedirs(f'{RUN}/live-demo')
os.makedirs(f'{RUN}/work')
shutil.copy(f'{REPO}/live-demo/run-qemu.sh', f'{RUN}/live-demo/')
name = f'work/turbodos86-demo.{opt.mode}'
shutil.copyfile(f'{REPO}/{name}', f'{RUN}/{name}')
if opt.mode == 'img':       # an .EXE in the root
    disk = f'{RUN}/{name}@@1048576'
    subprocess.run(['mcopy', '-i', disk, '::/DEMO/TPC3CHLD.EXE', RUN], check=True)
    subprocess.run(['mcopy', '-i', disk, f'{RUN}/TPC3CHLD.EXE', '::/ROOTCHLD.EXE'], check=True)
args = [f'{RUN}/live-demo/run-qemu.sh', opt.mode, '--telnet', str(TELNET), '--ssh', str(SSH)]
server = None
if opt.tdfsd:
    conf = open(f'{REPO}/live-demo/tdfsd.conf.example').read()
    conf = conf.replace('127.0.0.1:7010', f'127.0.0.1:{SERVE}').replace('udp:0.0.0.0:7011', f'udp:127.0.0.1:{ETHER}')
    open(f'{RUN}/tdfsd.conf', 'w').write(conf)
    for d in 'ABCDEFGH':
        os.makedirs(f'{RUN}/drives/{d}')
    os.makedirs(f'{RUN}/drives/spool')
    open(f'{RUN}/drives/A/ONLINUX.TXT', 'w').write('hello from tdfsd\r\n')
    server = subprocess.Popen([os.path.abspath(opt.tdfsd), '-c', 'tdfsd.conf'], cwd=RUN,
                              stdout=open(f'{RUN}/tdfsd.log', 'w'), stderr=subprocess.STDOUT)
    args += ['--tdfsd', str(ETHER)]


def start(args):
    global qemu, mon
    qemu = subprocess.Popen(args, stdin=subprocess.DEVNULL,
                            env={**os.environ, 'QEMU_ARGS': f'-display none -monitor unix:{RUN}/mon,server=on,wait=off'})
    mon = socket.socket(socket.AF_UNIX)
    for i in range(50):
        try:
            mon.connect(f'{RUN}/mon')
            break
        except OSError:
            time.sleep(0.2)
    while not mon.recv(4096).endswith(b'(qemu) '):
        pass


def stop():
    qemu.terminate()
    qemu.wait()


def choose(entry):
    """Start the image again, without a network, with that entry of the boot menu."""
    if os.path.exists(f'{RUN}/mon'):
        os.remove(f'{RUN}/mon')
    start([f'{RUN}/live-demo/run-qemu.sh', opt.mode])
    wait(lambda s: any('Live Demo' in x for x in s), 'the boot menu')
    typed(entry + '\r')


qemu = None
try:
    start(args)
    wait(lambda s: prompt(s) and any('virtio-net active' in x for x in s), 'the master boots, virtio-net active', 120)
    check(any('TurboDOS 1.45' in x for x in screen()), 'its version is 1.45', screen())
    show(2)
    wait(prompt, 'AP 2 has a prompt', 60)
    show(1)
    wait(prompt, 'AP 1 has a prompt', 60)
    run('PCSLIST', 'NODE')
    run('TPA', 'TPA')
    typed('\x12')
    wait(lambda s: s[-1].endswith('}TPA'), 'Ctrl-R calls back the last command')
    typed('\r')
    wait(lambda s: prompt(s) and sum(x.endswith('}TPA') for x in s) == 2, 'and Return runs it')
    run('DIR TCPIP.CFG ;D', time.strftime('%b %y'), what='DIR ;D shows the date of a file')
    run('VER', 'TurboDOS 1.45 (80386, BDOS=0x0031, node=0x0')
    run('MKDIR TEST')
    run('CD TEST')
    run('CD', 'TEST')
    run('CD ..')
    run('RMDIR TEST')
    run('CD TEST', 'Invalid directory', what='CD TEST: it is gone')
    run('CD DEMO')
    run('FASM HELLO386.ASM HELLO386.386', 'passes', seconds=60, what='FASM.386 in the root runs from DEMO')
    run('HELLO386', 'FASM386_HELLO:OK')
    if opt.mode == 'img':
        run('ROOTCHLD', 'CHILD_EXE:OK', what='an .EXE in the root runs from DEMO')
    run('TYPE TCPIP.CFG', 'File not found', what='a file in the root that is no program is not found from DEMO')
    run('NOSUCH', 'Command not found')
    run('CD /LIB')
    run('TLINK86 -M 512 -O TSTLIBC.386 CRT0_386.O TSTLIBC.O LIBC386.A', 'TSTLIBC.386 (', seconds=60)
    run('TSTLIBC', 'LIBC386_TEST:PASS', seconds=60)
    run('CD /DEMO')
    run('TYPE README.TXT', 'FREEDOS')
    run('TSTLIBC', 'LIBC386_TEST:PASS', seconds=60)
    run('ZIGHELLO', 'ZIG386_DEMO:PASS')
    run('TASM HELLO.A -X', 'No errors', seconds=60)
    run('TLINK HELLO.CMD', 'Writing', seconds=60)
    run('HELLO', 'Hello from native')
    run('TPC3CHLD', 'CHILD_EXE:OK')
    run('STRES386 0 FAT', 'PASS=12 FAIL=0', seconds=180)
    run('CD /')
    if opt.tdfsd:
        run('TYPE E:ONLINUX.TXT', 'hello from tdfsd')
        run('COPY A:TCPIP.CFG E:', 'TCPIP', seconds=60)
        check(os.path.exists(f'{RUN}/drives/A/TCPIP.CFG'), 'the copy is on the tdfsd drive')
    if opt.mode == 'img':
        run('CD /BUILD')
        run('PACKAGE STDMASTR', seconds=120)
        for system in ('OSMASTFT', 'OSSLAVSF'):
            run(f'TLINK {system}.SYS', 'Writing', seconds=180)
        typed('DO BLDUTIL\r')
        wait(lambda s: prompt(s) and any('TLINK SYSJOIN.CMD' in x for x in s) and any('Writing' in x for x in s[-4:]),
             'DO BLDUTIL', 300)
        run('TASM SMPMAIN.A -X', 'No errors', seconds=120)
        run('TLINK SMPMAIN.SYS', 'Writing', seconds=60)
        run('SYSJOIN SMPMAIN.SYS OSMASTFT.SYS OSSLAVEF.SYS', 'joined', seconds=60)
        typed('TPC3\r')
        wait(lambda s: s[-1].strip().endswith('BUILD>'), 'the DOS shell in A:\\BUILD')
        for system, made in (('OSSLAVEF', 'OSSLAVEF'), ('OSSLAVES', 'OSSLAVSF')):
            for line in (f'COPY \\{system}.SYS \\{system}.BAK', f'COPY {made}.SYS \\{system}.SYS'):
                typed(line + '\r')
                wait(lambda s: s[-1].strip().endswith('BUILD>') and s[-3].endswith(line) and 'copied' in s[-2], line)
        typed('EXIT\r')
        wait(prompt, 'EXIT')
        run('CD /')
    typed('TCPIP\r')
    wait(lambda s: any('TCPIP: ready' in x for x in s), 'TCPIP starts')
    check(not any('elnet' in x for x in screen()), 'TCPIP alone does not start Telnet', screen())
    typed('Q')
    wait(prompt, 'Q ends TCPIP')
    typed('TCPIP TELNET.CFG\r')
    wait(lambda s: any('Telnet is OFF: A:USERID.SYS' in x for x in s), 'without A:USERID.SYS Telnet stays off, and it says why')
    typed('Q')
    wait(prompt, 'Q ends TCPIP')
    typed('TPC3\r')
    wait(lambda s: bool(s) and s[-1].strip().endswith('A:\\>'), 'the DOS shell')
    typed('ECHO demotest,only4tst,0 > \\USERID.SYS\r')
    time.sleep(1)
    typed('EXIT\r')
    wait(prompt, 'EXIT ends the DOS shell')
    run('TYPE USERID.SYS', 'demotest,only4tst,0', what='it has written USERID.SYS')
    typed('TCPIP TELNET.CFG\r')
    wait(lambda s: any('TCPIP: Telnet on port 23' in x for x in s), 'with a user in it Telnet starts')
    con = socket.create_connection(('127.0.0.1', TELNET), 10)
    con.settimeout(10)

    def until(text):
        got = b''
        try:
            while text not in got:
                more = con.recv(4096)
                if not more:
                    break
                got += more
        except OSError:
            pass
        return check(text in got, f'Telnet: {text.decode()!r}', [got])
    until(b'Enter user id: ')
    con.sendall(b'demotest\r')
    until(b'Enter password: ')
    con.sendall(b'only4tst\r')
    until(b'quit: ')
    con.sendall(b'2\r')
    until(b'Connected to AP 2')
    con.sendall(b'\rDIR TCPIP.CFG\r')
    until(b'1 FILE')
    con.close()
    typed('Q')
    wait(prompt, 'Q ends TCPIP')
    typed('TCPIPS\r')
    wait(lambda s: any('TCPIP: ready' in x for x in s), 'TCPIPS starts')
    check(not any('SSH on' in x or 'SFTP on' in x for x in screen()), 'TCPIPS alone does not start SSH', screen())
    typed('Q')
    wait(prompt, 'Q ends TCPIPS')
    typed('TCPIPS SSH.CFG\r')
    wait(lambda s: any('made a new host key' in x or 'host key 256' in x for x in s), 'TCPIPS SSH.CFG makes a host key', 60)
    if all(map(shutil.which, ('ssh', 'sftp', 'sshpass'))):
        secure = ['-o', 'StrictHostKeyChecking=no', '-o', f'UserKnownHostsFile={RUN}/known', '-o', 'PubkeyAuthentication=no']

        def client(what, want, command, text):
            p = subprocess.run(['sshpass', '-p', 'only4tst', *command], input=text.encode(), cwd=RUN, timeout=60,
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            check(want in p.stdout, what, [p.stdout])
        client('SSH: the login and the menu', b'AP 2', ['ssh', *secure, '-p', str(SSH), '-tt', 'demotest@127.0.0.1'], 'Q')
        client('SFTP: a file from the demo', b'', ['sftp', *secure, '-P', str(SSH), 'demotest@127.0.0.1:/A/DEMO/HELLO.A', 'got'], '')
        check(open(f'{RUN}/got', 'rb').read() == open(f'{REPO}/live-demo/HELLO.A', 'rb').read().replace(b'\n', b'\r\n'),
              'it is the right one')
    else:
        print('SKIP SSH and SFTP logins: no ssh, sftp or sshpass here', flush=True)
    typed('Q')
    wait(prompt, 'Q ends TCPIPS')
    if opt.mode == 'img':
        time.sleep(3)
        stop()
        built = [f'{x}.SYS' for x in ('OSMASTFT', 'OSSLAVSF', 'SMPMAIN', 'OSSLAVEF')]
        built += [f'{x}.CMD' for x in ('CD', 'MKDIR', 'RMDIR', 'DATE', 'DIR', 'VER')]
        for x in built:
            subprocess.run(['mcopy', '-i', f'{RUN}/{name}@@1048576', f'::/BUILD/{x}', RUN], check=True)
            check(open(f'{RUN}/{x}', 'rb').read() == open(f'{REPO}/work/pcsmpbuild/{x}', 'rb').read(),
                  f'{x} made on the demo is the one of pcsmp/build.sh')
        choose('4')
        wait(prompt, 'entry 4: the master boots', 120)
        show(1)
        wait(prompt, 'AP 1 has a prompt', 60)
        show(3)
        wait(lambda s: s and s[-1] == 'A:\\>', 'FreeDOS runs on AP 3', 120)
        typed('CKTRDR C:=A\r')
        wait(lambda s: s[-1] == 'A:\\>' and any('C: = A' in x for x in s), 'CKTRDR gives it the disk of TurboDOS')
        typed('DIR C:\\TCPIP.CFG\r')
        wait(lambda s: s[-1] == 'A:\\>' and any('1 file' in x for x in s), 'and it finds a file there')
        show(1)
        run('PCSLIST', 'NODE', what='AP 1 still runs TurboDOS')
        stop()
        choose('2')
        wait(lambda s: any('FreeDOS 1.4 ready' in x for x in s), 'entry 2: FreeDOS boots', 60)
        typed('CLS\r')         # the prompt is on line 25, which screen() leaves to TurboDOS
        wait(lambda s: s and s[-1] == 'C:\\>', 'its prompt')
finally:
    if qemu:
        stop()
    if server:
        server.terminate()
        server.wait()
print('RESULT', 'FAIL' if failed else 'PASS', f'failed={failed}', RUN if failed else '')
if not failed:
    shutil.rmtree(RUN)
sys.exit(1 if failed else 0)
