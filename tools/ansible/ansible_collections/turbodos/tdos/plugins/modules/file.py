# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
# Only the documentation: the work is done on the controller, by plugins/action/file.py
DOCUMENTATION = r'''
module: file
short_description: Directories, deleting and renaming on a TurboDOS machine
version_added: 0.1.0
description:
  - Makes or deletes a directory, deletes or renames a file.
  - A directory that is not empty is not deleted.
options:
  path:
    description: Like C(A:\DIR\FILE.TXT) or C(/A/DIR/FILE.TXT).
    type: str
    required: true
  state:
    description:
      - V(directory) makes it and the ones above it. Only FAT drives and those of tdfsd have directories.
      - V(absent) deletes a file or an empty directory.
      - V(renamed) renames O(path) to O(dest). If there is only O(dest), that was done before.
    type: str
    required: true
    choices: [directory, absent, renamed]
  dest:
    description: The new name for V(renamed), on the same drive.
    type: str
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
- turbodos.tdos.file:
    path: B:\WORK\LETTERS
    state: directory

- turbodos.tdos.file:
    path: B:OLD.TXT
    state: absent
'''

RETURN = r'''
path: {description: The name as /A/DIR/FILE.TXT, returned: always, type: str}
made: {description: Directories that were made, returned: for directory, type: list, elements: str}
'''
