# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
from __future__ import annotations

import os

from ansible_collections.turbodos.tdos.plugins.plugin_utils.tdos import TdosAction, TdosError, diff_of, sha256, tdos_path


class ActionModule(TdosAction):
    SPEC = dict(src=dict(type='str', required=True), dest=dict(type='str', required=True),
                fail_on_missing=dict(type='bool', default=True))

    def work(self, args):
        src, dest = tdos_path(args['src']), args['dest']
        if dest.endswith('/'):
            dest += src.rsplit('/', 1)[1]
        dest = self._loader.path_dwim(dest)
        data = self.tdos().content(src)
        if data is None:
            if args['fail_on_missing']:
                raise TdosError(f'there is no {src}')
            return dict(changed=False, src=src, msg=f'there is no {src}')
        try:
            old = None
            if os.path.exists(dest):
                with open(dest, 'rb') as f:
                    old = f.read()
            out = dict(changed=old != data, src=src, dest=dest, size=len(data), checksum=sha256(data))
            if out['changed'] and self.diff:
                out['diff'] = diff_of(dest, old, data)
            if out['changed'] and not self.check:
                os.makedirs(os.path.dirname(dest), exist_ok=True)
                with open(dest, 'wb') as f:
                    f.write(data)
        except OSError as e:
            raise TdosError(f'cannot write {dest}: {e.strerror}') from e
        return out
