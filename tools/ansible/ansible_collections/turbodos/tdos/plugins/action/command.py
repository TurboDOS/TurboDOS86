# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
from __future__ import annotations

from ansible_collections.turbodos.tdos.plugins.plugin_utils.tdos import TdosAction, TdosError, tdos_path

LONGEST = 120                   # COMMAND_MAX in exec.h of TCPIPS
MEANING = {1: 'it was stopped, or a program cancelled the rest of the line', 126: 'no processor is free for commands',
           127: 'TurboDOS does not know this command'}


class ActionModule(TdosAction):
    SPEC = dict(cmd=dict(type='str', required=True), creates=dict(type='str'), removes=dict(type='str'),
                timeout=dict(type='int', default=300))

    def work(self, args):
        cmd = args['cmd'].strip()
        if not 1 <= len(cmd) <= LONGEST or not all(' ' <= c <= '~' for c in cmd):
            raise TdosError(f'a command has 1 to {LONGEST} printable characters')
        if args['timeout'] < 1:
            raise TdosError('timeout is at least 1 second')
        out = dict(changed=False, cmd=cmd, rc=None, stdout='', stdout_lines=[], stderr='')
        for name, there in (('creates', True), ('removes', False)):
            if args[name] and (self.tdos().stat(tdos_path(args[name])) is not None) == there:
                return dict(out, msg=f"not run: {args[name]} {'is there' if there else 'is not there'}")
        if self.check:
            return dict(out, skipped=True, msg='not run in check mode')
        if self.machine is not None:            # that connection was for files
            self.machine.close()
            self.machine = None
        status, text, error = self.tdos().command(cmd, args['timeout'])
        text = text.decode('cp437').replace('\r\n', '\n').strip('\n')
        out.update(changed=status not in (126, 127), rc=status, stdout=text, stdout_lines=text.split('\n') if text else [],
                   stderr=error.decode('cp437').strip())
        if status:
            out.update(failed=True, msg=MEANING.get(status, f'status {status}'))
        return out
