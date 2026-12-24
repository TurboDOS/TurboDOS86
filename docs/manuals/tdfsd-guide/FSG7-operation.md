[TDFSD File Server Guide](README.md)

# Chapter 7: Operation

This section describes how to run tdfsd every day, how to read its log, and how to find the cause of problems.

### Starting tdfsd Automatically

On most Linux systems, "systemd" starts programs. Install tdfsd, create a user for it, and give this user the drives:

```
sudo install -m 755 tdfsd /usr/local/sbin/
sudo cp /srv/tdos/tdfsd.conf /etc/tdfsd.conf
sudo useradd --system --home-dir /srv/tdos tdfsd
sudo chown -R tdfsd: /srv/tdos
```

The files now belong to this user. Copy new ones under its name, so that tdfsd can change them:

```
sudo -u tdfsd cp NEW.TXT /srv/tdos/B/
```

This works if the user tdfsd can read NEW.TXT.

Write the file /etc/systemd/system/tdfsd.service:

```
[Unit]
Description=TurboDOS file server
After=network.target

[Service]
User=tdfsd
ExecStart=/usr/local/sbin/tdfsd -c /etc/tdfsd.conf -v
StateDirectory=tdfsd
AmbientCapabilities=CAP_NET_RAW
Restart=on-failure

[Install]
WantedBy=multi-user.target
```

"AmbientCapabilities" replaces "setcap" for raw Ethernet. Leave the line out if you don't use an "ether" line with a network interface. "StateDirectory" creates /var/lib/tdfsd for the "nodefile". For real serial lines, add "SupplementaryGroups=dialout".

Then start it, now and at each start of the Linux computer:

```
sudo systemctl daemon-reload
sudo systemctl enable --now tdfsd
journalctl -u tdfsd -f
```

The last command displays the log. After a change of /etc/tdfsd.conf, use "sudo systemctl restart tdfsd".

### Reading the Log

Without options, tdfsd logs only connections and problems. Option -v adds every request:

```
01:09:57 link 1: C15 open file A:COLDSTRT.AUT user 0 -> FF
01:18:24 link 1: C15 open file A:DIR     .CMD user 0 -> 00
01:18:24 link 1: C16 close file A:DIR     .CMD user 0 -> 00
01:17:19 link 1: T30 queue print file B:HELLO   .TXT user 0 -> 00
```

A line contains the number of the connection, the function (C15 is C-function 15, T30 is T-function 30), the file, the user number, and the result that TurboDOS receives. For most functions, 00 is success and FF an error. FF for "open file" often means nothing bad: here, TurboDOS looked for a start-up file which does not exist.

Reading and writing records is logged with -vv, and with -vvv every frame on the connection.

### Restarts and Pauses

**tdfsd is restarted.** The TurboDOS computers connect again within a few seconds and go on. Files that were open are found again by their names, but locks are lost. It is best to end programs that use data files before you restart tdfsd.

**A TurboDOS computer is restarted.** tdfsd notices this, closes its files and frees its locks.

**A computer is paused**, for example a virtual machine. tdfsd keeps its files and locks for 2 minutes ("silence"). If a program was waiting for an answer during a pause of more than about 3 seconds, it can report an error. Start it again.

```
silence = 600
```

This keeps them for 10 minutes. For a computer that serves others, the time is always 8 seconds, because others wait for it.

### Backups

The drives are ordinary directories, so any Linux backup program can save them. It has to include the extended attributes. Otherwise, the attributes A, G and F are missing when you restore the files, and FIFOs no longer work.

```
tar --xattrs -czf /backup/tdos.tar.gz -C /srv tdos
rsync -aX /srv/tdos/ /backup/tdos/
```

Make the backup while nobody works on the drives. TurboDOS programs can have files open that are only partly written.

### When Something Does Not Work

| What happens | Check |
|---|---|
| The start-up program shows no dots | Is tdfsd running? Does its log show a connection? If not, compare the port or interface on both sides. |
| "download of OSSLAVEx.SYS failed: not found" in the log | Copy the system for this connection to "sysdir". See the table in Chapter 3. |
| "Command not found" for every command | Are the .CMD files in the directory of drive A, and can the user of tdfsd read them? |
| "Command not found" only under other user numbers | Give the commands the global attribute: SET \*.CMD ;NG |
| A file is missing in DIR | Does its name fit (Chapter 4)? Is it under another user number or in a subdirectory? |
| "Destination drive read only" | Does the "drive" line end with "ro"? |
| A file cannot be changed or created | Has the Linux user of tdfsd write permission for the file and the directory? |
| Attributes cannot be set | Does the file system support extended attributes? Try "setfattr -n user.test -v 1 FILE". |
| A file cannot be opened | Another program may have it open, or a computer that was switched off less than 2 minutes ago. |
| "raw Ethernet needs CAP_NET_RAW" | Use "setcap" (Chapter 3) again after each build, or the service file above. |
| "controller ... already owns circuit" | Another tdfsd is running in this network. Make this one a member (Chapter 6). |
| "too many links" | More than 16 computers and lines are connected. |
| The connection in QEMU is very slow | Is "nodelay=on" in the QEMU command? |
| A message about an unknown key at the start | The configuration file has a typing error in the line given. |
| Two computers disturb each other | Do they have the same Ethernet address? |

To examine a problem in detail, "-t FILE" writes every frame with its time to a file. Appendix C explains the frames.

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
