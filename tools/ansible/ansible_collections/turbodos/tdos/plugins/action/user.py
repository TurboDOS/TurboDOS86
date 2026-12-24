# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
"""One user in USERID.SYS: userid,password,uu{P},{d:},{cmdline}. users.c of TCPIPS reads
it like LOGON: without case and spaces, and the first line with a user id counts."""
from __future__ import annotations

from ansible_collections.turbodos.tdos.plugins.plugin_utils.tdos import TdosAction, TdosError, tdos_path

LINE = 159                      # users.c ignores longer ones


def key(field):
    return ''.join(field.split()).upper()


def right(text, what):
    if not 1 <= len(text) <= 8 or not all('!' <= c <= '~' and c != ',' for c in text) or text[0] == ';':
        raise TdosError(f'{what} needs 1 to 8 characters, and no space or comma')     # never say which
    return text


class ActionModule(TdosAction):
    SPEC = dict(
        name=dict(type='str', required=True), password=dict(type='str', no_log=True),
        update_password=dict(type='str', choices=['always', 'on_create'], default='always', no_log=False),
        privileged=dict(type='bool'), number=dict(type='int'), drive=dict(type='str'), command=dict(type='str'),
        state=dict(type='str', choices=['present', 'absent'], default='present'),
        path=dict(type='str', default='A:USERID.SYS'),
    )

    def line_of(self, args, old):
        """The fields that this user is to have; old: those that they have, or None"""
        now = (old or ['', '', '0', '', '']) + [''] * 5
        uu = key(now[2])
        number = args['number'] if args['number'] is not None else uu.rstrip('P') or '0'
        privileged = args['privileged'] if args['privileged'] is not None else uu.endswith('P')
        if not str(number).isdigit() or not 0 <= int(number) <= 31:
            raise TdosError('number goes from 0 to 31')
        password = now[1]
        if args['password'] is not None and (old is None or args['update_password'] == 'always'):
            if key(args['password']) != key(password):
                password = right(args['password'], 'password')
        if not key(password):
            raise TdosError(f"{args['name']} needs a password: without one anybody gets in with this user id")
        drive = now[3]
        if args['drive'] is not None:
            drive = args['drive'].upper().rstrip(':')
            if drive and (len(drive) != 1 or not 'A' <= drive <= 'P'):
                raise TdosError('drive goes from A to P')
            drive = f'{drive}:' if drive else ''
        command = now[4] if args['command'] is None else args['command']
        if not all(' ' <= c <= '~' for c in command):
            raise TdosError('command must be one line')
        return [now[0] or args['name'], password, f'{int(number)}{"P" if privileged else ""}', drive, command]

    def work(self, args):
        path, name = tdos_path(args['path']), right(args['name'], 'name')
        tdos = self.tdos()
        data = tdos.content(path)
        text = (data or b'').split(b'\x1a')[0].decode('latin-1')
        end = '\n' if '\n' in text and '\r\n' not in text else '\r\n'
        lines = text.splitlines()
        mine = [i for i, line in enumerate(lines) if key(line.split(',')[0]) == key(name)]
        if args['state'] == 'absent':
            new = [line for i, line in enumerate(lines) if i not in mine]
            if mine and not any(line.count(',') >= 2 and line.strip()[0] != ';' for line in new):
                raise TdosError(f'{name} is the last user: without one nobody can log on any more')
        else:
            old = lines[mine[0]].split(',', 4) if mine else None
            fields = self.line_of(args, old)
            new = list(lines)
            same = old is not None and [key(f) for f in (old + [''] * 5)[:4]] == [key(f) for f in fields[:4]] and (old + [''] * 5)[4] == fields[4]
            if not same:
                line = ','.join(fields).rstrip(',')
                if len(line) > LINE:
                    raise TdosError(f'the line of {name} is longer than {LINE} characters')
                if mine:
                    new[mine[0]] = line
                else:
                    new.append(line)
        changed = new != lines
        # No diff: it would show the passwords
        if changed and not self.check:
            tdos.write(path, ''.join(line + end for line in new).encode('latin-1'))
        return dict(changed=changed, name=name, path=path, state=args['state'])
