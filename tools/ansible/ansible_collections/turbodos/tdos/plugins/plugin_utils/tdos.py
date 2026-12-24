# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
"""What the action plugins of this collection share: names of TurboDOS and its files over
SFTP. Everything runs on the controller; TurboDOS has only the SFTP server of TCPIPS.386."""
from __future__ import annotations

import errno
import hashlib
import os
import socket
import stat
import time

from ansible import constants as C
from ansible.errors import AnsibleActionFail
from ansible.module_utils.common.text.converters import to_native, to_text
from ansible.plugins.action import ActionBase

try:
    import paramiko
    NO_PARAMIKO = None
except ImportError as e:
    paramiko, NO_PARAMIKO = None, e

BLOCK = 32768                   # of one request; TCPIPS gives no more in one answer
LONGEST = 119                   # a path, as in files.h of TCPIPS
NOT_IN_NAMES = set('*?:/\\.,;<>=[]|"+')


class TdosError(Exception):
    """A message for the user"""


def _name(part, typed):
    base, dot, ext = part.partition('.')
    good = all('!' <= c <= '~' and c not in NOT_IN_NAMES for c in base + ext)
    if not good or not 1 <= len(base) <= 8 or len(ext) > 3 or (dot and not ext):
        raise TdosError(f"'{part}' in '{typed}' is no name of TurboDOS: it needs 1 to 8 characters, and after a dot up to 3")
    return part


def tdos_path(typed):
    r"""A:\DIR\FILE.TXT, A:/DIR/FILE.TXT, A:FILE.TXT or /A/DIR/FILE.TXT as /A/DIR/FILE.TXT"""
    path = to_text(typed).strip().upper().replace('\\', '/')
    if path[1:2] == ':':
        path = f'/{path[0]}/{path[2:]}'
    if not path.startswith('/'):
        raise TdosError(f"'{typed}' has no drive: write it like A:\\DIR\\FILE.TXT or /A/DIR/FILE.TXT")
    parts = [p for p in path.split('/') if p]
    if not parts or len(parts[0].rstrip(':')) != 1 or not 'A' <= parts[0][0] <= 'P':
        raise TdosError(f"'{typed}' does not start with a drive from A to P")
    path = '/' + '/'.join([parts[0][0]] + [_name(p, typed) for p in parts[1:]])
    if len(path) > LONGEST:
        raise TdosError(f"'{typed}' is longer than {LONGEST} characters")
    return path


def is_drive(path):
    return len(path) == 2


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def convert(data, newline):
    """Line ends of a text"""
    if newline == 'keep':
        return data
    return data.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')


def for_diff(data):
    """A text for --diff, or None for something else"""
    if data is None:
        return ''
    text = data.split(b'\x1a')[0]
    if any(c < 32 and c not in b'\t\r\n\f' for c in text):
        return None
    return text.decode('cp437').replace('\r\n', '\n')


def diff_of(path, before, after):
    old, new = for_diff(before), for_diff(after)
    head = {'before_header': path, 'after_header': path}
    if old is None or new is None:
        return dict(head, before=f'(binary, {len(before or b"")} bytes, sha256 {sha256(before or b"")})\n',
                    after=f'(binary, {len(after or b"")} bytes, sha256 {sha256(after or b"")})\n')
    return dict(head, before=old, after=new)


class Tdos:
    """The files of one machine"""

    def __init__(self, host, port, user, password, key_file, timeout, check_host_key):
        if paramiko is None:
            raise TdosError(f'This needs the Python package paramiko where Ansible runs: {NO_PARAMIKO}')
        self.where, self.timeout, self._sftp = f'{user}@{host}:{port}', timeout, None
        self.client = paramiko.SSHClient()
        self.client.load_system_host_keys()
        self.client.set_missing_host_key_policy(paramiko.RejectPolicy() if check_host_key else paramiko.WarningPolicy())
        try:
            self.client.connect(host, port=port, username=user, password=password, key_filename=key_file, timeout=timeout,
                                banner_timeout=timeout, auth_timeout=timeout, allow_agent=False, look_for_keys=False)
        except paramiko.AuthenticationException as e:
            self.close()
            raise TdosError(f'{user}@{host}:{port}: wrong user id, password or key') from e
        except paramiko.BadHostKeyException as e:
            self.close()
            raise TdosError(f'{host}:{port} has ANOTHER HOST KEY than known_hosts: {e}') from e
        except (paramiko.SSHException, OSError, EOFError) as e:
            self.close()
            raise TdosError(f'{self.where}: no connection: {to_native(e) or type(e).__name__}') from e

    @property
    def sftp(self):
        """Opened when it is needed: a connection to TCPIPS is for files or for a command"""
        if self._sftp is None:
            try:
                self._sftp = self.client.open_sftp()
                # A TurboDOS that stands still must not hold up the play for ever
                self._sftp.get_channel().settimeout(max(self.timeout, 60))
            except (paramiko.SSHException, OSError, EOFError) as e:
                raise TdosError(f'{self.where}: no SFTP: {to_native(e) or type(e).__name__}') from e
        return self._sftp

    def close(self):
        self.client.close()

    def _do(self, what, path, function, *args):
        try:
            return function(*args)
        except (OSError, EOFError, socket.timeout, paramiko.SSHException) as e:
            raise TdosError(f'cannot {what} {path}: {to_native(getattr(e, "strerror", None) or e) or type(e).__name__}') from e

    def stat(self, path):
        """None: there is nothing"""
        try:
            return self.sftp.lstat(path)
        except OSError as e:
            if e.errno == errno.ENOENT:
                return None
            raise TdosError(f'cannot look at {path}: {to_native(e.strerror or e)}') from e
        except (EOFError, paramiko.SSHException) as e:
            raise TdosError(f'cannot look at {path}: {to_native(e) or type(e).__name__}') from e

    def command(self, line, timeout):
        """Run it: status, output, errors. Closing the connection stops it."""
        end, out, err = time.monotonic() + timeout, [], []
        try:
            channel = self.client.get_transport().open_session(timeout=60)
            channel.exec_command(line)
            while True:
                more = False
                while channel.recv_ready():
                    out.append(channel.recv(BLOCK))
                    more = True
                while channel.recv_stderr_ready():
                    err.append(channel.recv_stderr(BLOCK))
                    more = True
                if not more and channel.closed or channel.exit_status_ready() and channel.eof_received and not more:
                    break
                if time.monotonic() > end:
                    self.client.close()
                    raise TdosError(f"'{line}' has not ended after {timeout} s and was stopped. It showed: "
                                    f"{b''.join(out).decode('cp437')[-300:].strip()!r}")
                if not more:
                    time.sleep(0.02)
            status = channel.recv_exit_status() if channel.exit_status_ready() else -1
        except (OSError, EOFError, paramiko.SSHException) as e:
            raise TdosError(f"cannot run '{line}': {to_native(e) or type(e).__name__}. Is there an EXEC line in the settings of TCPIPS?") from e
        if status < 0:
            raise TdosError(f"'{line}': the connection was lost, it is not known whether it ended")
        return status, b''.join(out), b''.join(err)

    def is_dir(self, info):
        return info is not None and stat.S_ISDIR(info.st_mode)

    def read(self, path):
        def get():
            with self.sftp.open(path, 'rb') as f:
                size = f.stat().st_size
                f.prefetch(size)
                data = f.read(size)
            if len(data) != size:
                raise TdosError(f'cannot read {path}: {len(data)} of {size} bytes came')
            return data
        return self._do('read', path, get)

    def content(self, path):
        """What is in a file, None: there is none"""
        info = self.stat(path)
        if info is None:
            return None
        if self.is_dir(info):
            raise TdosError(f'{path} is a directory')
        return self.read(path)

    def write(self, path, data):
        def put():
            f = self.sftp.open(path, 'wb')
            try:
                f.set_pipelined(True)
                for at in range(0, len(data), BLOCK):
                    f.write(data[at:at + BLOCK])
                f.flush()
            except BaseException:
                # Closing the file would put a half one in the place of the old one. If the
                # connection ends, TCPIPS keeps the old one.
                self.client.close()
                raise
            f.close()
        self._do('write', path, put)
        # paramiko says nothing if CLOSE fails, and only that puts the file in its place
        if self.read(path) != data:
            raise TdosError(f'cannot write {path}: it is not what was sent; the disk can be full, or the file in use')

    def mkdir(self, path):
        self._do('make the directory', path, self.sftp.mkdir, path)

    def rmdir(self, path):
        self._do('delete the directory', path, self.sftp.rmdir, path)

    def remove(self, path):
        self._do('delete', path, self.sftp.remove, path)

    def rename(self, path, to):
        self._do(f'rename to {to}:', path, self.sftp.rename, path, to)


class TdosAction(ActionBase):
    """run() of the plugins: options, connection, errors. A plugin has SPEC and work()."""

    TRANSFERS_FILES = False
    _requires_connection = False
    _supports_check_mode = True
    _supports_async = False
    SPEC = {}
    RULES = {}

    def _var(self, *names):
        for name in names:
            value = self._templar.template(self._vars.get(name))
            if value not in (None, ''):
                return value
        return None

    def connect(self):
        check = self._var('ansible_ssh_host_key_checking', 'ansible_host_key_checking')
        if check is None:
            check = C.config.get_config_value('HOST_KEY_CHECKING')
        elif isinstance(check, str):
            check = check.lower() not in ('no', 'false', 'off', '0')
        user = self._var('ansible_user', 'ansible_ssh_user') or self._play_context.remote_user
        if not user:
            raise TdosError('no user id: set ansible_user')
        return Tdos(host=str(self._var('ansible_host', 'ansible_ssh_host', 'inventory_hostname')),
                    port=int(self._var('ansible_port', 'ansible_ssh_port') or 22), user=str(user),
                    password=self._secret(), key_file=self._key(),
                    timeout=int(self._play_context.timeout or 10), check_host_key=bool(check))

    def _key(self):
        name = self._var('ansible_ssh_private_key_file', 'ansible_private_key_file') or self._play_context.private_key_file
        if not name:
            return None
        name = os.path.expanduser(name)
        if not os.path.exists(name):
            raise TdosError(f'there is no private key {name}')
        return name

    def _secret(self):
        value = self._var('ansible_password', 'ansible_ssh_pass', 'ansible_ssh_password') or self._play_context.password
        return None if value is None else str(value)

    def run(self, tmp=None, task_vars=None):
        self._vars = task_vars or {}
        result = super().run(tmp, task_vars)
        args = self.validate_argument_spec(self.SPEC, **self.RULES)[1]
        self.check, self.diff = self._task.check_mode, self._task.diff
        self.machine = None
        try:
            result.update(self.work(args))
        except TdosError as e:
            raise AnsibleActionFail(to_native(e)) from e
        finally:
            if self.machine is not None:
                self.machine.close()
        return result

    def tdos(self):
        """The machine; connects at the first call, so that a wrong name costs no login"""
        if self.machine is None:
            self.machine = self.connect()
        return self.machine

    def work(self, args):
        raise NotImplementedError

    def deploy(self, dest, data, backup=False):
        """Make dest have this content"""
        tdos = self.tdos()
        if is_drive(dest):
            raise TdosError(f'{dest} is a drive, not a file')
        info = tdos.stat(dest)
        if tdos.is_dir(info):
            raise TdosError(f'{dest} is a directory')
        differs = info is None or info.st_size != len(data)
        old = None if info is None or (differs and not (backup or self.diff)) else tdos.read(dest)
        changed = differs or old != data
        out = dict(changed=changed, dest=dest, size=len(data), checksum=sha256(data))
        if changed and self.diff:
            out['diff'] = diff_of(dest, old, data)
        if changed and backup and info is not None:
            out['backup_file'] = os.path.splitext(dest)[0] + '.BAK'
            if out['backup_file'] == dest:
                raise TdosError(f'{dest} would be its own backup')
            if not self.check:
                tdos.write(out['backup_file'], old)
        if changed and not self.check:
            tdos.write(dest, data)
        return out
