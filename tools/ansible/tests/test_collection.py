#!/usr/bin/env python3
"""Tests the collection turbodos.tdos with ansible-playbook.

Without --host against a small SFTP server in this script, which behaves like the one of
TCPIPS.386 where that matters: drives, 8.3 names, no rename over a file, and an upload that
counts only when it is closed. With --host against a real TurboDOS machine; pcsmp/tests/
smptest.py --tests ansible does that in QEMU. It needs a FAT or tdfsd drive to write to
(--drive) and works in the directory ANSTEST there, which it deletes at the end.

  python3 test_collection.py [--host H --port P --user U --drive B --key FILE --commands]   password: TDOS_PASSWORD
"""
import argparse, errno, hashlib, json, os, random, re, shutil, socket, subprocess, sys, tempfile, threading, time
import paramiko

HERE = os.path.dirname(os.path.abspath(__file__))
CALLBACK = '''
import json, os
from ansible.plugins.callback import CallbackBase
class CallbackModule(CallbackBase):
    CALLBACK_VERSION, CALLBACK_TYPE, CALLBACK_NAME = 2.0, 'aggregate', 'record'
    def note(self, kind, r):
        with open(os.environ['RECORD'], 'a') as f: f.write(json.dumps([r.task_name, kind, r.result if hasattr(r, 'result') else r._result], default=str) + '\\n')
    def v2_runner_on_ok(self, r): self.note('ok', r)
    def v2_runner_on_failed(self, r, ignore_errors=False): self.note('failed', r)
    def v2_runner_on_skipped(self, r): self.note('skipped', r)
    def v2_runner_on_unreachable(self, r): self.note('unreachable', r)
    def v2_on_file_diff(self, r):
        d = (r.result if hasattr(r, 'result') else r._result).get('diff')
        if d: self.note('diff', r)
'''
npass = nfail = 0


def check(ok, what, why=''):
    global npass, nfail
    if ok: npass += 1; print(f'ok   {what}', flush=True)
    else: nfail += 1; print(f'FAIL {what}: {why}', flush=True)


def fake_server(root, password, public):
    """Its port. LOCKED.TXT can be sent, but the CLOSE fails, as when another AP has it open"""
    from paramiko import SFTPAttributes, SFTPHandle, SFTPServer, SFTPServerInterface
    NAME = re.compile(r'^[^*?:/\\.,;<>=\[\]|"+ ]{1,8}(\.[^*?:/\\.,;<>=\[\]|"+ ]{1,3})?$')

    class Read(SFTPHandle):
        def stat(self): return SFTPAttributes.from_stat(os.fstat(self.readfile.fileno()))

    class Upload(SFTPHandle):
        def close(self):
            self.writefile.close()
            if self.path.endswith('/LOCKED.TXT'): os.unlink(self.path + '~'); return
            os.replace(self.path + '~', self.path)

    class Files(SFTPServerInterface):
        def real(self, path):
            parts = [p for p in path.upper().split('/') if p]
            if parts and parts[0] not in ('A', 'B') or not all(NAME.match(p) for p in parts[1:]): raise OSError(errno.ENOENT, 'name')
            return '/'.join([root] + parts)
        def lstat(self, path):
            try: return SFTPAttributes.from_stat(os.stat(self.real(path)))
            except OSError as e: return SFTPServer.convert_errno(e.errno)
        stat = lstat
        def list_folder(self, path): return [SFTPAttributes.from_stat(os.stat(f'{self.real(path)}/{n}'), n) for n in os.listdir(self.real(path))]
        def open(self, path, flags, attr):
            try:
                p = self.real(path); h = Upload(flags) if flags & os.O_WRONLY else Read(flags)
                if flags & os.O_WRONLY: h.path = p; h.writefile = open(p + '~', 'wb')
                else: h.readfile = open(p, 'rb')
                return h
            except OSError as e: return SFTPServer.convert_errno(e.errno)
        def act(self, f, *a):
            try: f(*a); return paramiko.SFTP_OK
            except OSError as e: return SFTPServer.convert_errno(e.errno)
        def remove(self, path): return self.act(os.unlink, self.real(path))
        def mkdir(self, path, attr): return self.act(os.mkdir, self.real(path))
        def rmdir(self, path): return self.act(os.rmdir, self.real(path))
        def rename(self, a, b): return paramiko.SFTP_FAILURE if b.upper().endswith('/STUCK.TXT') and not a.upper().endswith('.OLD') or os.path.exists(self.real(b)) else self.act(os.rename, self.real(a), self.real(b))

    class Login(paramiko.ServerInterface):
        def check_auth_password(self, user, pw): return paramiko.AUTH_SUCCESSFUL if (user.upper(), pw.upper()) == ('TEST', password.upper()) else paramiko.AUTH_FAILED
        def check_auth_publickey(self, user, key): return paramiko.AUTH_SUCCESSFUL if (user.upper(), key.get_base64()) == ('TEST', public) else paramiko.AUTH_FAILED
        def get_allowed_auths(self, user): return 'password,publickey'
        used = False
        def check_channel_request(self, kind, n):           # one for each connection, as TCPIPS does it
            if self.used: return paramiko.OPEN_FAILED_ADMINISTRATIVELY_PROHIBITED
            self.used = True
            return paramiko.OPEN_SUCCEEDED
        def check_channel_exec_request(self, channel, command):
            threading.Thread(target=self.command, args=(channel, command.decode()), daemon=True).start()
            return True
        def command(self, channel, line):
            where, _, rest = line.rpartition(' \\') if ' \\' in line else ('', '', line); word, _, rest = rest.split('\\')[0].partition(' '); time.sleep(0.1)
            try:
                if word == 'TYPE': channel.sendall(open(f'{root}/{where[3:].replace(":", "")}/{rest[2:]}', 'rb').read())
                elif word in ('DATE', 'CD'): channel.sendall(b'Thursday, December 24, 2026\r\n')
                elif word == 'DELETE': channel.sendall(b'Ok to delete (y/n)? '); time.sleep(30)
                else: channel.sendall(f'{word} <-- \aCommand not found\r\n'.encode())
                channel.send_exit_status(0 if word in ('TYPE', 'DATE', 'CD') else 127); channel.close()
            except OSError: pass                            # the client has gone

    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
    from cryptography.hazmat.primitives import serialization as s
    key = f'{root}/../hostkey'
    with open(key, 'wb') as f: f.write(Ed25519PrivateKey.generate().private_bytes(s.Encoding.PEM, s.PrivateFormat.OpenSSH, s.NoEncryption()))
    key = paramiko.Ed25519Key.from_private_key_file(key)
    listener = socket.create_server(('127.0.0.1', 0))

    def one(c):
        try: t = paramiko.Transport(c); t.add_server_key(key); t.set_subsystem_handler('sftp', SFTPServer, Files); t.start_server(server=Login())
        except (paramiko.SSHException, EOFError, OSError): pass        # a client that left before the login

    def serve():
        while True: threading.Thread(target=one, args=(listener.accept()[0],), daemon=True).start()
    threading.Thread(target=serve, daemon=True).start()
    return listener.getsockname()[1]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--host'); p.add_argument('--port', type=int, default=22); p.add_argument('--user', default='TEST'); p.add_argument('--drive', default='B'); p.add_argument('--commands', action='store_true', help='there is an EXEC line'); p.add_argument('--key', help='a private key with which that user can log on too')
    a = p.parse_args(); password = os.environ.get('TDOS_PASSWORD', 'Secret1'); D = f'/{a.drive}/ANSTEST'
    tmp = tempfile.mkdtemp(prefix='anstest'); play = f'{tmp}/play'
    for d in ('play/files', 'play/templates', 'play/callback', 'home', 'drives/A', 'drives/B'): os.makedirs(f'{tmp}/{d}')
    fake = not a.host
    if fake:
        a.commands, a.key = True, f'{tmp}/key'; subprocess.run(['ssh-keygen', '-q', '-t', 'ed25519', '-N', '', '-f', a.key], check=True)
        a.host, a.port = '127.0.0.1', fake_server(f'{tmp}/drives', password, open(f'{a.key}.pub').read().split()[1])
    open(f'{play}/callback/record.py', 'w').write(CALLBACK)
    big = random.Random(1).randbytes(300001); open(f'{play}/files/big.386', 'wb').write(big)
    open(f'{play}/files/empty.txt', 'wb').close(); open(f'{play}/files/TWO.TXT', 'wb').write(b'one\ntwo\r\nthree')
    open(f'{play}/templates/net.j2', 'w').write('ADDRESS {{ addr }}\n{% if telnet %}\nTELNET 2 3\n{% endif %}\n; \u00e4\n{% include "more.j2" %}\n')
    open(f'{play}/templates/more.j2', 'w').write('FTP')
    NET = b'ADDRESS 10.0.0.1\r\nTELNET 2 3\r\n; \x84\r\nFTP\r\n'
    env = dict(os.environ, PATH=f'{os.path.dirname(sys.executable)}:{os.environ["PATH"]}', HOME=f'{tmp}/home', ANSIBLE_COLLECTIONS_PATH=f'{HERE}/..', ANSIBLE_CALLBACK_PLUGINS=f'{play}/callback', ANSIBLE_CALLBACKS_ENABLED='record', ANSIBLE_LOCAL_TEMP=f'{tmp}/home/t', ANSIBLE_NOCOLOR='1', ANSIBLE_HOST_KEY_CHECKING='False', RECORD=f'{tmp}/record')
    logs = []

    def run(tasks, *args, **more):
        """{name: (kind, result)}, and the diffs"""
        hv = dict(ansible_host=a.host, ansible_port=a.port, ansible_user=a.user, ansible_password='{{ lookup("env", "PW") }}', addr='10.0.0.1', telnet=True, ansible_python_interpreter='/no/python'); hv.update(more.pop('hostvars', {}))
        json.dump({'all': {'hosts': {'tdos': hv}}}, open(f'{play}/hosts.json', 'w'))
        for n, t in enumerate(tasks): t.setdefault('ignore_errors', True)
        json.dump([{'hosts': 'all', 'gather_facts': False, 'tasks': tasks}], open(f'{play}/play.json', 'w'))
        if os.path.exists(env['RECORD']): os.unlink(env['RECORD'])
        r = subprocess.run(['ansible-playbook', '-vvv', '-i', f'{play}/hosts.json', f'{play}/play.json', *args], cwd=play, env=dict(env, PW=password, **more), capture_output=True, text=True, timeout=900)
        logs.append(r.stdout + r.stderr); got, diffs = {}, {}
        for line in open(env['RECORD']) if os.path.exists(env['RECORD']) else []:
            name, kind, res = json.loads(line)
            if kind == 'diff': diffs[name] = res['diff']
            else: got[name] = (kind, res)
        if len(got) != len(tasks): print(r.stdout[-3000:], r.stderr[-3000:])
        return got, diffs

    def T(task, module, /, **args): return {'name': task, f'turbodos.tdos.{module}': args}
    def changed(got, name): return got[name][1].get('changed') if got.get(name, ('missing', {}))[0] == 'ok' else None
    def fails(got, name, *words): return got.get(name, ('missing', {}))[0] == 'failed' and all(w in str(got[name][1].get('msg')) for w in words)
    def why(got, name): return str(got.get(name))[:400]
    def there(n): return open(f'{back}/{n}', 'rb').read() if os.path.exists(f'{back}/{n}') else None
    W = D.replace('/', '\\')[2:]                                  # \ANSTEST
    users = f'{D}/USERS.TXT'
    site = [
        T('dir', 'file', path=f'{a.drive}:{W}\\sub\\deep', state='directory'),
        T('big', 'copy', src='big.386', dest=f'{D}/big.386'),
        T('empty', 'copy', src='empty.txt', dest=f'{a.drive}:{W}\\'),
        T('crlf', 'copy', src='TWO.TXT', dest=f'{D}/SUB/', newline='crlf'),
        T('content', 'copy', content='hello\n', dest=f'{D}/SUB/DEEP/HELLO.TXT'),
        T('template', 'template', src='net.j2', dest=f'{D}/NET.CFG'),
        T('user', 'user', name='Barbara', password='shazam', path=users),
        T('user2', 'user', name='ADMIN', password='xyzzy', privileged=True, number=3, drive='b', command='DIR A:,B:', path=users),
    ]
    # Something from a run that was broken off must not count
    first = T('gone', 'file', path=f'{D}/NOFILE.TXT', state='absent')
    print('--- check mode, before anything is there'); got, diffs = run([first] + site, '--check', '--diff')
    check(all(changed(got, t['name']) for t in site) and changed(got, 'gone') is False, 'everything would change', str({n: r[1].get('changed', r[1].get('msg')) for n, r in got.items()}))
    check('+ADDRESS 10.0.0.1' in logs[-1] or 'ADDRESS 10.0.0.1' in str(diffs.get('template')), '--diff shows the template', str(diffs))
    got, _ = run([T('dir', 'stat', path=D)]); check(got['dir'][1].get('stat', {}).get('exists') is False, 'and nothing was changed', why(got, 'dir'))

    print('--- the first run and the second'); got, _ = run(site)
    for t in site: check(changed(got, t['name']), f'{t["name"]}: changed', why(got, t['name']))
    check(got['dir'][1].get('made') == [D, f'{D}/SUB', f'{D}/SUB/DEEP'], 'the directories above are made too', why(got, 'dir'))
    got, diffs = run(site, '--diff'); check(len(got) == len(site) and all(changed(got, t['name']) is False for t in site) and not diffs, 'the second run changes nothing', str({n: r[1].get('changed', r[1].get('msg')) for n, r in got.items()}))

    print('--- what is there'); back = f'{tmp}/back'
    files = {'BIG.386': big, 'EMPTY.TXT': b'', 'SUB/TWO.TXT': b'one\r\ntwo\r\nthree', 'SUB/DEEP/HELLO.TXT': b'hello\n', 'NET.CFG': NET, 'USERS.TXT': b'Barbara,shazam,0\r\nADMIN,xyzzy,3P,B:,DIR A:,B:\r\n'}
    got, _ = run([T(n, 'fetch', src=f'{D}/{n}', dest=f'{back}/{n}') for n in files] + [T('stat', 'stat', path=f'{D}/BIG.386'), T('statdir', 'stat', path=D), T('drive', 'stat', path=f'{a.drive}:')])
    for n, want in files.items():
        is_ = there(n); check(is_ == want and changed(got, n), f'{n}: right, {len(want)} bytes', f'{(is_ or b"")[:80]!r} {why(got, n)}')
    s = got['stat'][1].get('stat', {}); check((s.get('size'), s.get('checksum'), s.get('isreg'), s.get('readonly')) == (len(big), hashlib.sha256(big).hexdigest(), True, False), 'stat of a file', str(s))
    check(got['statdir'][1].get('stat', {}).get('isdir') and got['drive'][1].get('stat', {}).get('isdir'), 'stat of a directory and a drive', why(got, 'statdir'))

    print('--- changes')
    got, diffs = run([
        T('fetch', 'fetch', src=f'{D}/NET.CFG', dest=f'{back}/NET.CFG'), T('nofetch', 'fetch', src=f'{D}/NO.CFG', dest=f'{back}/', fail_on_missing=False),
        T('template', 'template', src='net.j2', dest=f'{D}/NET.CFG', backup=True), T('bak', 'fetch', src=f'{D}/NET.BAK', dest=f'{back}/'), T('new', 'fetch', src=f'{D}/NET.CFG', dest=f'{back}/'),
        T('same length', 'copy', content='jello\n', dest=f'{D}/SUB/DEEP/HELLO.TXT'), T('rename', 'file', path=f'{D}/EMPTY.TXT', dest=f'{D}/SUB/E2.TXT', state='renamed'), T('rename again', 'file', path=f'{D}/EMPTY.TXT', dest=f'{D}/SUB/E2.TXT', state='renamed'),
        T('password', 'user', name='BARBARA', password='other', path=users), T('same in capitals', 'user', name='barbara', password='OTHER', path=users), T('on_create', 'user', name='barbara', password='third', update_password='on_create', path=users),
        T('privileged', 'user', name='barbara', privileged=True, path=users), T('delete', 'user', name='admin', state='absent', path=users), T('delete again', 'user', name='admin', state='absent', path=users), T('last', 'user', name='barbara', state='absent', path=users), dict(T('users', 'fetch', src=users, dest=f'{back}/'), diff=False),
    ], '--diff', '-e', '{"telnet": false, "addr": "10.0.0.2"}')
    check(changed(got, 'fetch') is False and changed(got, 'nofetch') is False, 'fetch of the same file, and of none', why(got, 'nofetch'))
    check(changed(got, 'template') and there('NET.BAK') == NET and there('NET.CFG') == b'ADDRESS 10.0.0.2\r\n; \x84\r\nFTP\r\n', 'a template with other values, and the backup', why(got, 'template'))
    check(changed(got, 'same length'), 'other content of the same length', why(got, 'same length')); check(changed(got, 'rename') and changed(got, 'rename again') is False, 'rename, and once more', why(got, 'rename'))
    check([changed(got, n) for n in ('password', 'same in capitals', 'on_create', 'privileged', 'delete', 'delete again')] == [True, False, False, True, True, False], 'users: only what is new changes', str([why(got, n) for n in ('password', 'same in capitals', 'on_create', 'privileged', 'delete', 'delete again')]))
    is_ = there('USERS.TXT'); check(is_ == b'Barbara,other,0P\r\n', 'the file of users', repr(is_)); check(fails(got, 'last', 'last user'), 'the last user stays', why(got, 'last'))
    check(not re.search('shazam|xyzzy|other,|third', ''.join(logs[2:4]) + re.sub(r'"play.*', '', logs[-1])) , 'no password of a user in the output of -vvv --diff', '; '.join(re.findall('.*(?:shazam|xyzzy|other,|third).*', logs[-1])[:3]))

    print('--- an update of files that belong together')
    def files(*names): return [dict(src=f'files/{n}', dest=f'{D}/{d}') for n, d in names]
    for n in ('one', 'two', 'three', 'four'): open(f'{play}/files/{n}', 'wb').write(n.encode() * 1000)
    keep = f'{tmp}/keep'; both, three = files(('one', 'S1.SYS'), ('two', 'SUB/S2.SYS')), files(('three', 'S1.SYS'), ('two', 'SUB/S2.SYS'), ('four', 'S3.SYS'))
    def kept(): return {os.path.relpath(f'{d}/{f}', keep).split('/', 1)[1]: open(f'{d}/{f}', 'rb').read()[:5] for d, _, fs in os.walk(keep) for f in fs}
    def now(*names): got, _ = run([T(n, 'fetch', src=f'{D}/{n}', dest=f'{back}/{n}', fail_on_missing=False) for n in names]); return [(there(n) or b'')[:5] if got[n][1].get('checksum') else None for n in names]
    got, _ = run([T('check', 'update', files=both, backup_dir=keep)], '--check'); check(changed(got, 'check') and not os.path.exists(keep), 'check mode', why(got, 'check'))
    got, _ = run([T('new', 'update', files=both, backup_dir=keep), T('again', 'update', files=both, backup_dir=keep)]); check(changed(got, 'new') and changed(got, 'again') is False and kept() == {}, 'two new files, and once more', why(got, 'new') + why(got, 'again'))
    got, _ = run([T('more', 'update', files=three, backup_dir=f'{keep}/x')]); k = got['more'][1].get('backup') or '/'; f = got['more'][1].get('files', [{}] * 3)
    check(changed(got, 'more') and [x.get('changed') for x in f] == [True, False, True] and open(f'{k}{D}/S1.SYS', 'rb').read() == b'one' * 1000 and not os.path.exists(f'{k}{D}/S3.SYS'), 'one changed, one the same, one new; the old one is kept here', why(got, 'more'))
    check(now('S1.SYS', 'SUB/S2.SYS', 'S3.SYS') == [b'three', b'twotw', b'fourf'], 'they are there')
    left = [f'{D}/{n}' for n in ('UPDATE1.NEW', 'UPDATE1.OLD', 'SUB/UPDATE2.NEW', 'UPDATE3.NEW', 'UPDATE3.OLD')]; got, _ = run([T(n, 'stat', path=n) for n in left]); check(all(got[n][1].get('stat', {}).get('exists') is False for n in left), 'and nothing else', str(got)[:300])
    odd = {'no backup': (dict(files=both, backup_dir='/dev/null/x'), 'cannot write the backup'), 'twice': (dict(files=both + both, backup_dir=keep), 'twice'), 'no source': (dict(files=files(('five', 'S1.SYS')), backup_dir=keep), 'five'), 'empty': (dict(files=files(('empty.txt', 'S1.SYS')), backup_dir=keep), 'is empty'),
           'no directory there': (dict(files=files(('one', 'S1.SYS'), ('two', 'NODIR/S2.SYS')), backup_dir=keep), 'cannot write', 'old files are back')}
    if fake: odd['fails in the middle'] = (dict(files=files(('one', 'S1.SYS'), ('two', 'S4.SYS'), ('two', 'STUCK.TXT')), backup_dir=keep), 'cannot rename', 'old files are back')
    for n, (args, *words) in odd.items():
        got, _ = run([T(n, 'update', **args)]); check(fails(got, n, *words), f'{n}: refused', why(got, n))
    check(now('S1.SYS', 'S3.SYS', 'S4.SYS', 'STUCK.TXT', 'UPDATE1.NEW', 'UPDATE1.OLD', 'UPDATE2.NEW') == [b'three', b'fourf'] + [None] * 5, 'after all that everything is as before', str(now('S1.SYS', 'S3.SYS', 'S4.SYS', 'STUCK.TXT', 'UPDATE1.NEW', 'UPDATE1.OLD', 'UPDATE2.NEW')))
    got, _ = run([T(n, 'file', path=f'{D}/{n}', state='absent') for n in ('S1.SYS', 'SUB/S2.SYS', 'S3.SYS')]); check(all(changed(got, n) for n in got), 'deleted again', str(got)[:300])

    print('--- what must not work')
    bad = {'long name': (T('', 'copy', content='x', dest=f'{D}/LONGNAME1.TXT'), 'LONGNAME1.TXT'), 'long type': (T('', 'copy', content='x', dest=f'{D}/A.JSON'), 'A.JSON'), 'no drive': (T('', 'copy', content='x', dest='X.TXT'), 'drive'), 'drive Q': (T('', 'copy', content='x', dest='Q:X.TXT'), 'drive'),
           'star': (T('', 'file', path=f'{D}/*.*', state='absent'), '*.*'), 'dots': (T('', 'file', path=f'{D}/../X', state='absent'), "'..'"), 'on a directory': (T('', 'copy', content='x', dest=f'{D}/SUB'), 'is a directory'), 'on a drive': (T('', 'copy', content='x', dest=f'{a.drive}:'), 'drive'),
           'no directory': (T('', 'copy', content='x', dest=f'{D}/NODIR/X.TXT'), 'cannot write'), 'not empty': (T('', 'file', path=f'{D}/SUB', state='absent'), 'not empty', 'DEEP'), 'delete a drive': (T('', 'file', path=f'{a.drive}:', state='absent'), 'is a drive'), 'no source': (T('', 'copy', src='nofile', dest=f'{D}/X.TXT'), 'nofile'),
           'fetch nothing': (T('', 'fetch', src=f'{D}/NO.TXT', dest=f'{back}/'), 'there is no'), 'rename over': (T('', 'file', path=f'{D}/NET.CFG', dest=f'{D}/BIG.386', state='renamed'), 'already'), 'rename nothing': (T('', 'file', path=f'{D}/NO.1', dest=f'{D}/NO.2', state='renamed'), 'neither'),
           'both sources': (T('', 'copy', src='a', content='b', dest=f'{D}/X.TXT'), 'mutually'), 'unknown option': (T('', 'copy', content='b', dest=f'{D}/X.TXT', mode='0644'), 'mode'), 'user: comma': (T('', 'user', name='a,b', password='x', path=users), 'name needs'), 'user: long password': (T('', 'user', name='new', password='ninechars', path=users), 'password needs'),
           'user: no password': (T('', 'user', name='new', path=users), 'needs a password'), 'user: number': (T('', 'user', name='new', password='x', number=32, path=users), '0 to 31')}
    if fake: bad['replaced not'] = (T('', 'copy', content='x', dest=f'{D}/LOCKED.TXT'), 'cannot')
    got, _ = run([dict(t[0], name=n) for n, t in bad.items()])
    for n, (_, *words) in bad.items(): check(fails(got, n, *words), f'{n}: refused', why(got, n))
    check('ninechars' not in str(got) , 'a wrong password is not repeated', '')

    if a.commands:
        print('--- commands'); mark = f'{D}/SUB/TWO.TXT'; SUB, ROOT = f'CD {a.drive}:/ANSTEST/SUB \\', f'\\CD {a.drive}:/'
        def C(name, cmd, **more): return T(name, 'command', cmd=cmd, **more)
        got, _ = run([C('none', 'NOTTHERE X'), C('show', SUB + f'TYPE {a.drive}:TWO.TXT' + ROOT), C('there', 'DATE', creates=mark), C('gone', 'DATE', removes=f'{D}/NO.TXT'), C('is there', 'DATE', removes=mark), C('long', 'X' * 121), C('empty', ' '), C('odd', 'DIR\a')])
        check(got['none'][0] == 'failed' and got['none'][1].get('rc') == 127 and 'does not know' in got['none'][1].get('msg', ''), 'an unknown command fails, rc 127', why(got, 'none'))
        check(changed(got, 'show') and got['show'][1]['rc'] == 0 and got['show'][1]['stdout_lines'] == ['one', 'two', 'three'], 'the output of TYPE', why(got, 'show'))
        check(changed(got, 'there') is False and changed(got, 'gone') is False and changed(got, 'is there') and got['is there'][1]['stdout'], 'creates and removes', why(got, 'is there'))
        for n in ('long', 'empty', 'odd'): check(fails(got, n, 'printable'), f'{n}: refused', why(got, n))
        got, _ = run([C('c', 'DATE')], '--check'); check(got['c'][1].get('rc') is None and not got['c'][1].get('changed') and 'check mode' in got['c'][1].get('msg', ''), 'nothing runs in check mode', why(got, 'c'))
        got, _ = run([C('asks', SUB + f'DELETE {a.drive}:TW?.TXT' + ROOT, timeout=5), T('still', 'stat', path=mark), dict(C('next', 'DATE'), register='r', until='r.rc != 126', retries=5, delay=2), C('back', ROOT[1:])])
        check(fails(got, 'asks', 'has not ended after 5 s') and got['still'][1].get('stat', {}).get('exists') is True, 'one that asks is stopped, and nothing is deleted', why(got, 'asks')); check(got['next'][1].get('rc') == 0 and got['back'][1].get('rc') == 0, 'the next one runs', why(got, 'next'))

    print('--- logging on'); look = [T('look', 'stat', path=D)]
    got, _ = run(look, hostvars={'ansible_password': 'nope1234'}); check(fails(got, 'look', 'wrong user id, password or key'), 'a wrong password', why(got, 'look'))
    if a.key:
        got, _ = run(look, hostvars={'ansible_password': None, 'ansible_ssh_private_key_file': a.key}); check(changed(got, 'look') is False, 'a key and no password', why(got, 'look'))
        got, _ = run(look, hostvars={'ansible_password': None}, ANSIBLE_PRIVATE_KEY_FILE=a.key); check(changed(got, 'look') is False, 'the key of ansible.cfg', why(got, 'look'))
        got, _ = run(look, hostvars={'ansible_ssh_private_key_file': '/no/key'}); check(fails(got, 'look', 'there is no private key'), 'a key that is not there', why(got, 'look'))
        other = f'{tmp}/other'; subprocess.run(['ssh-keygen', '-q', '-t', 'ed25519', '-N', '', '-f', other], check=True)
        got, _ = run(look, hostvars={'ansible_password': None, 'ansible_ssh_private_key_file': other}); check(fails(got, 'look', 'wrong'), 'the key of somebody else', why(got, 'look'))
    got, _ = run(look, ANSIBLE_HOST_KEY_CHECKING='True'); check(fails(got, 'look', 'known_hosts'), 'an unknown host key is refused', why(got, 'look'))
    os.makedirs(f'{tmp}/home/.ssh'); known = f'{tmp}/home/.ssh/known_hosts'; where = a.host if a.port == 22 else f'[{a.host}]:{a.port}'
    t = paramiko.Transport((a.host, a.port)); t.start_client(timeout=30); key = t.get_remote_server_key().get_base64(); t.close()
    open(known, 'w').write(f'{where} ssh-ed25519 {key}\n'); got, _ = run(look, ANSIBLE_HOST_KEY_CHECKING='True'); check(changed(got, 'look') is False, 'a known one is taken', why(got, 'look'))
    open(known, 'w').write(f'{where} ssh-ed25519 {key[:-6]}{"AAAAAA" if key[-6:] != "AAAAAA" else "AAAAAB"}\n')
    got, _ = run(look); check(fails(got, 'look', 'ANOTHER HOST KEY'), 'another key than the known one is refused, also without the check', why(got, 'look')); os.unlink(known)
    got, _ = run(look, hostvars={'ansible_port': 1}); check(fails(got, 'look', 'no connection'), 'nobody there', why(got, 'look'))

    print('--- the end')
    ends = ['SUB/DEEP/HELLO.TXT', 'SUB/DEEP', 'SUB/TWO.TXT', 'SUB/E2.TXT', 'SUB', 'BIG.386', 'NET.CFG', 'NET.BAK', 'USERS.TXT', '']
    got, _ = run([T(f'delete {n}', 'file', path=f'{D}/{n}', state='absent') for n in ends] + [T('left', 'stat', path=D)])
    check(all(changed(got, f'delete {n}') for n in ends) and got['left'][1].get('stat', {}).get('exists') is False, 'everything can be deleted', str({n: r[1].get('changed', r[1].get('msg')) for n, r in got.items()}))
    check(password not in ''.join(logs), "the machine's password is in no output")
    print(f'RESULT {"PASS" if not nfail else "FAIL"} passed={npass} failed={nfail}')
    if not nfail: shutil.rmtree(tmp)
    else: open(f'{tmp}/log', 'w').write('\n=====\n'.join(logs)); print(f'see {tmp}/log')
    return nfail != 0


if __name__ == '__main__': sys.exit(main())
