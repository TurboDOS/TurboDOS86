# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
# Only the documentation: the work is done on the controller, by plugins/action/template.py
DOCUMENTATION = r'''
module: template
short_description: Copy a Jinja2 template to a TurboDOS machine
version_added: 0.1.0
description:
  - Fills in a template on the controller and copies the result, as M(turbodos.tdos.copy) does.
  - The text is sent in the PC's character set (code page 437).
options:
  src:
    description: The template on the controller, looked for in C(templates).
    type: str
    required: true
  dest:
    description: Like C(A:\DIR\FILE.TXT) or C(/A/DIR/FILE.TXT).
    type: str
    required: true
  newline:
    description: V(crlf) gives the lines the ends that TurboDOS expects.
    type: str
    choices: [keep, crlf]
    default: crlf
  backup:
    description: Keep the old file as NAME.BAK.
    type: bool
    default: false
requirements:
  - paramiko, on the controller
attributes:
  check_mode:
    description: Can run with C(--check) and changes nothing then.
    support: full
  diff_mode:
    description: Shows with C(--diff) what changes.
    support: full
author: TurboDOS86 project
'''

EXAMPLES = r'''
- name: Settings of TCPIPS. They count after its next start.
  turbodos.tdos.template:
    src: TCPIPS.CFG.j2
    dest: A:TCPIPS.CFG
    backup: true
'''

RETURN = r'''
dest: {description: The file as /A/DIR/FILE.TXT, returned: always, type: str}
size: {description: Its length, returned: always, type: int}
checksum: {description: Its SHA-256, returned: always, type: str}
backup_file: {description: Where the old file is, returned: with backup if it changed, type: str}
'''
