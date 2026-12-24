# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
# Only the documentation: the work is done on the controller, by plugins/action/user.py
DOCUMENTATION = r'''
module: user
short_description: Users in the USERID.SYS of a TurboDOS machine
version_added: 0.1.0
description:
  - Adds, changes or deletes one user in C(USERID.SYS), the file of C(LOGON), Telnet, FTP, SSH and SFTP. Other lines stay as they are.
  - The passwords are in that file as they are, and everyone who can log on can read them.
  - There is no output for C(--diff), because it would show them.
options:
  name:
    description: The user id, 1 to 8 characters. Capitals do not matter.
    type: str
    required: true
  password:
    description: 1 to 8 characters; capitals do not matter. A new user needs one.
    type: str
  update_password:
    description: V(on_create) leaves the password of a user who is already there.
    type: str
    choices: [always, on_create]
    default: always
  privileged:
    description: Whether the user is a privileged one (P). If left out, a new user is not, and others stay as they are.
    type: bool
  number:
    description: The user number, 0 to 31. A new user gets 0.
    type: int
  drive:
    description: The drive after C(LOGON), A to P, or empty.
    type: str
  command:
    description: The command that C(LOGON) runs, or empty.
    type: str
  path:
    description: The file, if it is another one. TCPIPS has its name in the line C(USERS).
    type: str
    default: A:USERID.SYS
  state:
    description: The last user cannot be deleted.
    type: str
    choices: [present, absent]
    default: present
requirements:
  - paramiko, on the controller
attributes:
  check_mode:
    description: Can run with C(--check) and changes nothing then.
    support: full
  diff_mode:
    description: Shows with C(--diff) what changes.
    support: none
author: TurboDOS86 project
'''

EXAMPLES = r'''
- turbodos.tdos.user:
    name: barbara
    password: "{{ vault_barbara_password }}"
    path: B:USERID.SYS
'''

RETURN = r'''
name: {description: The user id, returned: always, type: str}
path: {description: The file, returned: always, type: str}
'''
