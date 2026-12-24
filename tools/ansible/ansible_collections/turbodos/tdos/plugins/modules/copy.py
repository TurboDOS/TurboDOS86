# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
# Only the documentation: the work is done on the controller, by plugins/action/copy.py
DOCUMENTATION = r'''
module: copy
short_description: Copy a file to a TurboDOS machine
version_added: 0.1.0
description:
  - Makes a file on a TurboDOS drive have the content of a file of the controller, or of O(content).
  - The old file stays until the new one has arrived completely.
options:
  src:
    description: The file on the controller, looked for in C(files) as M(ansible.builtin.copy) does. This or O(content).
    type: str
  content:
    description: The content itself, a text.
    type: str
  dest:
    description:
      - Like C(A:\DIR\FILE.TXT) or C(/A/DIR/FILE.TXT). Names have 8 and 3 characters.
      - With a slash, a backslash or a colon at the end the name of O(src) is added.
    type: str
    required: true
  newline:
    description: V(crlf) gives the lines of a text the ends that TurboDOS expects. V(keep) changes nothing, for programs.
    type: str
    choices: [keep, crlf]
    default: keep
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
- name: A program
  turbodos.tdos.copy:
    src: TLINK86.386
    dest: A:\TLINK86.386

- name: A text
  turbodos.tdos.copy:
    content: |
      DIR A:
      DATE
    dest: B:SHOW.DO
    newline: crlf
'''

RETURN = r'''
dest: {description: The file as /A/DIR/FILE.TXT, returned: always, type: str}
size: {description: Its length, returned: always, type: int}
checksum: {description: Its SHA-256, returned: always, type: str}
backup_file: {description: Where the old file is, returned: with backup if it changed, type: str}
'''
