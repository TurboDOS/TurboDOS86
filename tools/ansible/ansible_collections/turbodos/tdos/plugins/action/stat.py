# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
from __future__ import annotations

from ansible_collections.turbodos.tdos.plugins.plugin_utils.tdos import TdosAction, sha256, tdos_path


class ActionModule(TdosAction):
    SPEC = dict(path=dict(type='str', required=True), get_checksum=dict(type='bool', default=True))

    def work(self, args):
        path, tdos = tdos_path(args['path']), self.tdos()
        info = tdos.stat(path)
        out = dict(exists=info is not None, path=path)
        if info is not None:
            out.update(isdir=tdos.is_dir(info), isreg=not tdos.is_dir(info), size=info.st_size, mtime=info.st_mtime,
                       readonly=not info.st_mode & 0o200)
            if out['isreg'] and args['get_checksum']:
                out['checksum'] = sha256(tdos.read(path))
        return dict(changed=False, stat=out)
