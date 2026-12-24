# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
from __future__ import annotations

import os

from ansible.errors import AnsibleError
from ansible.module_utils.common.text.converters import to_bytes, to_native
from ansible_collections.turbodos.tdos.plugins.plugin_utils.tdos import TdosAction, TdosError, convert, tdos_path


class ActionModule(TdosAction):
    SPEC = dict(
        src=dict(type='str'), content=dict(type='str', no_log=False), dest=dict(type='str', required=True),
        newline=dict(type='str', choices=['keep', 'crlf'], default='keep'), backup=dict(type='bool', default=False),
    )
    RULES = dict(required_one_of=[['src', 'content']], mutually_exclusive=[['src', 'content']])

    def work(self, args):
        dest = args['dest']
        if args['src'] is None:
            data = to_bytes(args['content'], encoding='cp437', errors='surrogate_or_strict')
        else:
            try:
                source = self._loader.get_real_file(self._find_needle('files', args['src']))     # opens a vault
            except AnsibleError as e:
                raise TdosError(to_native(e)) from e
            if os.path.isdir(source):
                raise TdosError(f"{args['src']} is a directory; this copies one file")
            with open(source, 'rb') as f:
                data = f.read()
            if dest.endswith(('/', '\\', ':')):
                dest += os.path.basename(args['src'])
        return self.deploy(tdos_path(dest), convert(data, args['newline']), args['backup'])
