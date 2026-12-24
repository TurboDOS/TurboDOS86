# GNU General Public License v3.0+ (https://www.gnu.org/licenses/gpl-3.0.txt)
# Only the documentation: the work is done on the controller, by plugins/action/command.py
DOCUMENTATION = r'''
module: command
short_description: Run a command on a TurboDOS machine
version_added: 0.1.0
description:
  - Needs an C(EXEC) line in the settings of C(TCPIPS), which names the processors for this.
  - The command gets no input. A program that asks something waits until O(timeout), so write C(DELETE *.BAK ;N)
    rather than C(DELETE *.BAK).
  - TurboDOS programs do not tell whether they succeeded. The task fails only if TurboDOS did not know the command, if
    no processor was free, or if the command was stopped. For anything else look at RV(stdout) with C(failed_when).
  - The task counts as a change each time a command ran; set C(changed_when) for one that only shows something.
options:
  cmd:
    description:
      - What you would type at the prompt, at most 120 characters. C(\) separates two commands.
      - It starts on drive A:. The current directory of a drive stays as the last command left it.
      - So C(TYPE B:\DIR\FILE.TXT) does not work here, as it does not at the prompt. Write
        C(CD B:/DIR \TYPE B:FILE.TXT\CD B:/), with the blank after the directory.
    type: str
    required: true
  creates:
    description: Do not run it if this file is there. A path like C(A:\DIR\FILE.TXT).
    type: str
  removes:
    description: Do not run it if this file is not there.
    type: str
  timeout:
    description: After so many seconds the command is stopped and the task fails.
    type: int
    default: 300
requirements:
  - paramiko, on the controller
attributes:
  check_mode:
    description: With C(--check) the command does not run.
    support: partial
  diff_mode:
    description: Shows nothing.
    support: none
author: TurboDOS86 project
'''

EXAMPLES = r'''
- name: Free space on drive B
  turbodos.tdos.command:
    cmd: DRIVE B
  register: drive
  changed_when: false

- name: Make the work directory's list once
  turbodos.tdos.command:
    cmd: DO MAKELIST
    creates: B:\LIST.TXT

- name: Wait for a free processor
  turbodos.tdos.command:
    cmd: DIR A:
  register: dir
  until: dir.rc != 126
  retries: 5
  delay: 10
  changed_when: false
'''

RETURN = r'''
rc:
  description:
    - 0 it ended, 1 it was stopped, 126 no processor was free, 127 TurboDOS did not know it.
    - None if it did not run.
  returned: always
  type: int
stdout:
  description: What it showed.
  returned: always
  type: str
stdout_lines:
  description: The same as a list of lines.
  returned: always
  type: list
stderr:
  description: Messages of C(TCPIPS).
  returned: always
  type: str
'''
