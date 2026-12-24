# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
# Only the documentation: the work is done on the controller, by plugins/action/fetch.py
DOCUMENTATION = r'''
module: fetch
short_description: Copy a file from a TurboDOS machine
version_added: 0.1.0
description:
  - Copies one file to the controller.
options:
  src:
    description: Like C(A:\DIR\FILE.TXT) or C(/A/DIR/FILE.TXT).
    type: str
    required: true
  dest:
    description: The file on the controller. With a V(/) at the end the name of O(src) is added. Directories are made.
    type: str
    required: true
  fail_on_missing:
    description: Whether it is an error that O(src) does not exist.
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
    support: full
author: TurboDOS86 project
'''

EXAMPLES = r'''
- name: Keep a copy
  turbodos.tdos.fetch:
    src: B:LETTER.TXT
    dest: "saved/{{ inventory_hostname }}/"
'''

RETURN = r'''
dest: {description: The file on the controller, returned: if there is one, type: str}
size: {description: Its length, returned: if there is one, type: int}
checksum: {description: Its SHA-256, returned: if there is one, type: str}
'''
