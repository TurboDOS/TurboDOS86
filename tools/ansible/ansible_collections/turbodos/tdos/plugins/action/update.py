# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
from __future__ import annotations

import datetime
import os

from ansible.errors import AnsibleError
from ansible.module_utils.common.text.converters import to_native
from ansible_collections.turbodos.tdos.plugins.plugin_utils.tdos import TdosAction, TdosError, diff_of, is_drive, sha256, tdos_path


class File:
    """One of the files of an update"""

    def __init__(self, dest, data, number):
        directory = dest.rsplit('/', 1)[0]
        self.dest, self.data = dest, data
        self.new, self.old = f'{directory}/UPDATE{number}.NEW', f'{directory}/UPDATE{number}.OLD'
        self.before, self.moved, self.placed = None, False, False


class ActionModule(TdosAction):
    SPEC = dict(files=dict(type='list', elements='dict', required=True, options=dict(src=dict(type='path', required=True), dest=dict(type='str', required=True))),
                backup_dir=dict(type='path', required=True))

    def work(self, args):
        files = self.sources(args['files'])
        tdos = self.tdos()
        for f in files:
            info = tdos.stat(f.dest)
            if tdos.is_dir(info):
                raise TdosError(f'{f.dest} is a directory')
            f.before = tdos.read(f.dest) if info is not None else None
        differ = [f for f in files if f.before != f.data]
        out = dict(changed=bool(differ), backup=None, files=[
            dict(dest=f.dest, changed=f in differ, size=len(f.data), checksum=sha256(f.data),
                 checksum_before=None if f.before is None else sha256(f.before)) for f in files])
        if self.diff and differ:
            out['diff'] = [diff_of(f.dest, f.before, f.data) for f in differ]
        if differ and not self.check:
            out['backup'] = self.keep(args['backup_dir'], differ)
            self.replace(tdos, differ, out['backup'])
        return out

    def sources(self, wanted):
        files = []
        for n, w in enumerate(wanted, 1):
            dest = tdos_path(w['dest'])
            if is_drive(dest):
                raise TdosError(f"{w['dest']} is a drive: write the name of the file too")
            if dest in [f.dest for f in files]:
                raise TdosError(f'{dest} is there twice')
            try:
                with open(self._find_needle('files', w['src']), 'rb') as f:
                    files.append(File(dest, f.read(), n))
            except (OSError, AnsibleError) as e:
                raise TdosError(to_native(e)) from e
            if not files[-1].data:
                raise TdosError(f"{w['src']} is empty")
        if len(files) not in range(1, 100):
            raise TdosError('files needs 1 to 99 entries')
        return files

    def keep(self, directory, files):
        """What is there now, on the controller"""
        top = first = os.path.join(self._loader.path_dwim(directory), datetime.datetime.now().strftime('%Y%m%d-%H%M%S'))
        again = 1
        while os.path.exists(top):
            again += 1
            top = f'{first}-{again}'
        try:
            os.makedirs(top, mode=0o700)
            for f in files:
                if f.before is not None:
                    name = os.path.join(top, *f.dest.strip('/').split('/'))
                    os.makedirs(os.path.dirname(name), exist_ok=True)
                    with open(name, 'xb') as to:
                        to.write(f.before)
        except OSError as e:
            raise TdosError(f'cannot write the backup, so nothing was changed: {to_native(e)}') from e
        return top

    def replace(self, tdos, files, backup):
        try:
            for f in files:                         # the slow part: nothing counts yet
                for name in (f.new, f.old):         # of an update that was broken off
                    if tdos.stat(name) is not None:
                        tdos.remove(name)
                tdos.write(f.new, f.data)
            for f in files:
                if f.before is not None:
                    tdos.rename(f.dest, f.old)
                    f.moved = True
                tdos.rename(f.new, f.dest)
                f.placed = True
            for f in files:
                if tdos.stat(f.dest).st_size != len(f.data):
                    raise TdosError(f'{f.dest} has another length now')
        except TdosError as e:
            self.restore(tdos, files, backup, e)
        for f in files:
            if f.moved:
                tdos.remove(f.old)

    def restore(self, tdos, files, backup, why):
        """Put the old files back, over a new connection if this one is lost"""
        try:
            if not (tdos.client.get_transport() and tdos.client.get_transport().is_active()):
                tdos.close()
                self.machine = tdos = self.connect()
            for f in reversed(files):
                # The answer to the last request may be lost, so look at what is there
                if tdos.stat(f.old) is not None and f.before is not None:
                    if tdos.stat(f.dest) is not None:
                        tdos.remove(f.dest)
                    tdos.rename(f.old, f.dest)
                elif f.before is None and (f.placed or tdos.stat(f.new) is None) and tdos.stat(f.dest) is not None:
                    tdos.remove(f.dest)
                if tdos.stat(f.new) is not None:
                    tdos.remove(f.new)
        except TdosError as e:
            raise TdosError(f'{why}. AND THE OLD FILES COULD NOT BE PUT BACK: {e}. Do not restart the machine before '
                            f'its files are right: they are in {backup}, and perhaps in UPDATE*.OLD on it') from e
        raise TdosError(f'{why}. The old files are back in place')
