[TDFSD File Server Guide](README.md)

# Appendix B: Command Line

**Syntax**

```
tdfsd [-c FILE] [-l HOST:PORT] [-s DIR] [-y TTY[:BAUD]] [-v] [-t FILE]
```

**Options**

| Option | Explanation |
|---|---|
| -c FILE | Read the configuration from FILE. Without this option, tdfsd uses /etc/tdfsd.conf if it exists. |
| -l HOST:PORT | Address for TCP connections, instead of "listen" in the file. "none" switches them off. |
| -s DIR | Directory with the systems for slaves, instead of "sysdir" in the file |
| -y TTY[:BAUD] | Serve the serial line TTY, in addition to those in the file. You can give this option several times. |
| -v | Log every request |
| -vv | Also log reading and writing of records, and events on the connections |
| -vvv | Also log every frame |
| -t FILE | Append every frame to FILE |
| -h | Display a short description |

Drives can be defined in the configuration file only. tdfsd writes its log to the standard error output.

**Examples**

```
tdfsd -c /srv/tdos/tdfsd.conf -v
tdfsd -c /srv/tdos/tdfsd.conf -l none -y /dev/ttyS0:115200
tdfsd -c /srv/tdos/tdfsd.conf -vv -t /tmp/frames.txt 2> /tmp/tdfsd.log
```

**Exit Status**

tdfsd runs until you stop it. If it cannot start, it writes the reason and ends with status 2 for an error in the command or the configuration, or with status 1 for other errors, for example if the port is in use or if the network already has a controller.

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
