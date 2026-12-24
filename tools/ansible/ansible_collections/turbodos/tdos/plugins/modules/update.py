# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
# Only the documentation: the work is done on the controller, by plugins/action/update.py
DOCUMENTATION = r'''
module: update
short_description: Replace files of a TurboDOS machine that belong together
version_added: 0.1.0
description:
  - For a new version of the system. C(OSSLAVES.SYS) must be of the same build as the system of the master, and
    a machine with only one of them does not start its other processors.
  - First everything is sent under other names and read back. Then the new files take the places of the old ones in one
    go. If something fails, the old files are put back.
  - The old files are kept on the controller first, and the update does not start if that fails.
  - TurboDOS loads its systems only at its start, so restart the machine after a change. This module does not do that.
options:
  files:
    description: The files. The disks need room for the new ones beside the old.
    type: list
    elements: dict
    required: true
    suboptions:
      src:
        description: On the controller. A relative name is looked for as in M(ansible.builtin.copy).
        type: path
        required: true
      dest:
        description: Like C(A:\OSSLAVES.SYS) or C(/A/OSSLAVES.SYS). The directory must exist.
        type: str
        required: true
  backup_dir:
    description:
      - A directory on the controller; a relative name starts at the playbook. Each update that changes something makes one in it with the date and time as its
        name, and in that the files with their paths, like C(A/OSSLAVES.SYS).
      - Take another one for each machine.
    type: path
    required: true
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
- name: The new system
  turbodos.tdos.update:
    files:
      - {src: work/pcsmpbuild/OSSLAVEF.SYS, dest: 'A:OSSLAVEF.SYS'}
      - {src: work/pcsmpbuild/OSSLAVES.SYS, dest: 'A:OSSLAVES.SYS'}
      - {src: tools/tcpip386/TCPIPS.386, dest: 'A:TCPIPS.386'}
    backup_dir: "backup/{{ inventory_hostname }}"
  notify: restart the machine

- name: Back to the files from before
  turbodos.tdos.update:
    files:
      - {src: backup/tdos1/20261224-101500/A/OSSLAVEF.SYS, dest: 'A:OSSLAVEF.SYS'}
      - {src: backup/tdos1/20261224-101500/A/OSSLAVES.SYS, dest: 'A:OSSLAVES.SYS'}
    backup_dir: "backup/{{ inventory_hostname }}"
'''

RETURN = r'''
backup:
  description: The directory with the old files, on the controller.
  returned: always, none if nothing changed
  type: str
files:
  description: For each file dest, changed, size, checksum and checksum_before (SHA-256).
  returned: always
  type: list
'''
