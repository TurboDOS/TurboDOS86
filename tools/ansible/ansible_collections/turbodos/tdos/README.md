# turbodos.tdos: TurboDOS 86 with Ansible

Files, settings and users of TurboDOS 86 machines from an Ansible playbook. TurboDOS has no Python and no Unix shell, so the modules of Ansible itself (`copy`, `template`, `command`, `setup` ...) cannot work there. These do everything on the computer where Ansible runs, and need only the SFTP server of [`TCPIPS.386`](../../../../tcpip386/README.md#sftp) on the machine.

| Module | What it does |
|---|---|
| `turbodos.tdos.copy` | copies a file, or a text, to the machine |
| `turbodos.tdos.template` | the same with a Jinja2 template |
| `turbodos.tdos.fetch` | copies a file from the machine |
| `turbodos.tdos.file` | makes directories, deletes, renames |
| `turbodos.tdos.stat` | length, time and SHA-256 of a file |
| `turbodos.tdos.user` | one user in `USERID.SYS` |

All of them change only what is not yet as it should be, so a second run changes nothing, and work with `--check`. `copy`, `template` and `fetch` show changes with `--diff`. `ansible-doc turbodos.tdos.copy` has all options.

They cannot run commands on TurboDOS yet, and so cannot restart `TCPIPS`.

## Setup

On the computer with Ansible: `ansible-core` 2.19 or later, and `paramiko` in the same Python (`pip install paramiko`). Tell Ansible where this directory is, for example in `ansible.cfg`:

```ini
[defaults]
collections_path = /path/to/TurboDOS86/tools/ansible
```

or build and install the collection with `ansible-galaxy collection build` and `install`.

On TurboDOS: `TCPIPS` with an `SFTP` line, a host key and a user. Put the host key into `known_hosts` first and compare its fingerprint with the one that `TCPIPS` shows on its console:

```sh
ssh-keyscan -t ed25519 192.168.0.36 >> ~/.ssh/known_hosts
ssh-keygen -lF 192.168.0.36
```

## Example

```ini
# hosts.ini
[turbodos]
tdos1 ansible_host=192.168.0.36

[turbodos:vars]
ansible_user=admin
ansible_password="{{ vault_tdos_password }}"
```

```yaml
- hosts: turbodos
  gather_facts: false          # setup needs Python there
  tasks:
    - name: Settings
      turbodos.tdos.template:
        src: TCPIPS.CFG.j2
        dest: A:TCPIPS.CFG
        backup: true

    - name: A program
      turbodos.tdos.copy:
        src: TLINK86.386
        dest: A:TLINK86.386

    - name: A user
      turbodos.tdos.user:
        name: barbara
        password: "{{ vault_barbara_password }}"
```

`ansible_host`, `ansible_port`, `ansible_user`, `ansible_password`, `ansible_ssh_private_key_file` (`TCPIPS` does not take keys yet) and the setting `host_key_checking` work as with SSH. `ansible_connection` does not matter.

## Good to know

- **Paths** are `A:\DIR\FILE.TXT` or `/A/DIR/FILE.TXT`, with a drive. In YAML write a backslash without quotes or in single ones. Names have 8 and 3 characters; anything else is an error before the machine is asked. Directories work on FAT and `tdfsd` drives.
- **Lines** of a text need CR LF on TurboDOS. `template` does that by itself, `copy` with `newline: crlf`.
- **The old file stays until the new one is complete**, also if the connection is lost. After each upload the file is read back and compared.
- To see whether a file is right it is read completely if the length is the same. That is quick for files of up to some megabytes.
- **Each task logs on once.** That costs a slow CPU a key exchange each time (about 0.1 s on a Pentium 100, estimated). `TCPIPS` has four places for SFTP, so more than four playbooks at once for one machine fail.
- `TCPIPS` reads its settings only at its start. `USERID.SYS` counts at once.
- **Passwords:** `user` never shows them. But they are in `USERID.SYS` as they are, and every user can read that file. `--diff` of `copy`, `template` and `fetch` shows what is in a file: give a task with a secret `no_log: true`. If the `user` task changes the password of the user with whom Ansible logs on, the next task needs the new one.
- The host key and the seed of `TCPIPS` cannot be read or replaced.

## Tests

`python3 ../../../tests/test_collection.py` runs playbooks against a small SFTP server in the script. With `--host` it uses a real machine, and `pcsmp/tests/smptest.py --tests ansible` does that in QEMU.

GNU General Public License, version 3 or later, because it uses Ansible's own code.
