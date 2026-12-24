# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
from __future__ import annotations

import os

from ansible.errors import AnsibleError
from ansible.module_utils.common.text.converters import to_native, to_text
from ansible.template import trust_as_template
from ansible_collections.turbodos.tdos.plugins.plugin_utils.tdos import TdosAction, TdosError, convert, tdos_path


class ActionModule(TdosAction):
    SPEC = dict(
        src=dict(type='str', required=True), dest=dict(type='str', required=True),
        newline=dict(type='str', choices=['keep', 'crlf'], default='crlf'), backup=dict(type='bool', default=False),
    )

    def work(self, args):
        dest = tdos_path(args['dest'])
        try:
            source = self._find_needle('templates', args['src'])
            text = trust_as_template(self._loader.get_text_file_contents(source))
        except AnsibleError as e:
            raise TdosError(to_native(e)) from e
        search = [*self._vars.get('ansible_search_path', []), self._loader.get_basedir(), os.path.dirname(source)]
        search = [p for d in search for p in (os.path.join(d, 'templates'), d)]
        templar = self._templar.copy_with_new_env(searchpath=search, available_variables=self._vars)
        text = templar.template(text, escape_backslashes=False, overrides=dict(trim_blocks=True))
        try:
            data = ('' if text is None else to_text(text)).encode('cp437')
        except UnicodeEncodeError as e:
            raise TdosError(f"{args['src']}: {e.object[e.start]!r} is no character of the PC") from e
        return self.deploy(dest, convert(data, args['newline']), args['backup'])
