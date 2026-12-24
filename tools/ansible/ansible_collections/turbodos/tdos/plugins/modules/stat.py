# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
# Only the documentation: the work is done on the controller, by plugins/action/stat.py
DOCUMENTATION = r'''
module: stat
short_description: Look at a file on a TurboDOS machine
version_added: 0.1.0
description:
  - Tells whether there is a file or directory, its length, time and SHA-256.
options:
  path:
    description: Like C(A:\DIR\FILE.TXT) or C(/A/DIR/FILE.TXT).
    type: str
    required: true
  get_checksum:
    description: Whether to read the file for its SHA-256.
    type: bool
    default: true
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
- turbodos.tdos.stat:
    path: A:TCPIPS.386
  register: program

- ansible.builtin.debug:
    msg: "{{ program.stat.size }} bytes"
  when: program.stat.exists
'''

RETURN = r'''
stat:
  description: exists, path, and if it exists isdir, isreg, size, mtime, readonly and checksum. Without a TIMEZONE line in TCPIPS.CFG mtime is only right if the machine's clock is in UTC.
  returned: always
  type: dict
'''
