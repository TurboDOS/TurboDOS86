# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
from __future__ import annotations

from ansible_collections.turbodos.tdos.plugins.plugin_utils.tdos import TdosAction, TdosError, is_drive, tdos_path


class ActionModule(TdosAction):
    SPEC = dict(path=dict(type='str', required=True), dest=dict(type='str'),
                state=dict(type='str', required=True, choices=['directory', 'absent', 'renamed']))
    RULES = dict(required_if=[['state', 'renamed', ['dest']]])

    def work(self, args):
        path = tdos_path(args['path'])
        if args['dest'] is not None and args['state'] != 'renamed':
            raise TdosError('dest is only for state=renamed')
        return getattr(self, args['state'])(self.tdos(), path, args)

    def directory(self, tdos, path, args):
        made = []
        parts = path.split('/')
        for n in range(2, len(parts) + 1):
            part = '/'.join(parts[:n])
            info = tdos.stat(part) if not (made and self.check) else None
            if info is None:
                if is_drive(part):
                    raise TdosError(f'there is no drive {part}')
                made.append(part)
                if not self.check:
                    tdos.mkdir(part)
            elif not tdos.is_dir(info):
                raise TdosError(f'{part} is a file, not a directory')
        return dict(changed=bool(made), path=path, made=made)

    def absent(self, tdos, path, args):
        if is_drive(path):
            raise TdosError(f'{path} is a drive')
        info = tdos.stat(path)
        if info is not None and tdos.is_dir(info):
            left = tdos._do('list', path, tdos.sftp.listdir, path)
            if left:
                raise TdosError(f'the directory {path} is not empty: {", ".join(sorted(left)[:5])}{" ..." if len(left) > 5 else ""}')
            if not self.check:
                tdos.rmdir(path)
        elif info is not None and not self.check:
            tdos.remove(path)
        return dict(changed=info is not None, path=path)

    def renamed(self, tdos, path, args):
        dest = tdos_path(args['dest'])
        if is_drive(path) or is_drive(dest) or path[1] != dest[1]:
            raise TdosError('state=renamed needs two names on the same drive')
        old, new = tdos.stat(path), tdos.stat(dest)
        if path == dest or (old is None and new is not None):
            return dict(changed=False, path=path, dest=dest)
        if old is None:
            raise TdosError(f'there is neither {path} nor {dest}')
        if new is not None:
            raise TdosError(f'{path} cannot be renamed: there is a {dest} already')
        if not self.check:
            tdos.rename(path, dest)
        return dict(changed=True, path=path, dest=dest)
