[TDFSD File Server Guide](README.md)

# Appendix A: Configuration File

tdfsd reads the file given with option -c, or /etc/tdfsd.conf if it exists. Each line has the form "key = value". Everything after "#" is a comment. Upper and lower case make no difference in keys. If tdfsd does not know a key, it reports the line and does not start.

tdfsd reads the file only when it starts.

### General Settings

| Key | Default | Meaning |
|---|---|---|
| node | 0x0101 | Network address of tdfsd. Put this line before "peer" lines. |
| sysdir | . | Directory with the systems for diskless slaves, OSSLAVEx.SYS. The default is the directory in which tdfsd is started. |
| suffix | Q | Download suffix for a start-up program that asks for it. The start-up programs in Chapter 3 do not. |
| sysdrive | A | Drive on which a diskless slave looks for its commands |
| silence | 120 | Seconds for which tdfsd keeps the open files and locks of a silent computer (1 to 86400) |

### Connections

| Key | Default | Meaning |
|---|---|---|
| listen | 127.0.0.1:7010 | Address and port for TCP connections. "none" switches them off. |
| tty | | A serial line: device, baud rate (default 115200), and optionally "rtscts" for hardware flow control. Up to 8 lines. |
| ether | | An Ethernet connection. Up to 4 lines. |
| mac | 02:00:54:44:46:53 | Ethernet address of tdfsd for "udp:" and "mcast:". With a network interface, tdfsd uses the address of the interface. |

An "ether" line has one of three forms:

| Form | Use |
|---|---|
| udp:HOST:PORT | Ethernet frames in UDP messages, as QEMU sends them with "-netdev dgram" |
| mcast:GROUP:PORT | Ethernet frames in multicast messages, as QEMU sends them with "-netdev socket,mcast=" |
| NAME | A network interface of the Linux computer, such as eth0. Needs the permission CAP_NET_RAW. |

Baud rates are 1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400, 460800 and 921600.

### Drives and Printers

| Key | Default | Meaning |
|---|---|---|
| drive X | | Directory of drive X (A to P). Ends with " ro" for a read-only drive, and with " long" to show files with long names under short ones (see Chapter 4). Both can be used together. |
| spooldir | "spool" in sysdir | Directory for print jobs |
| printer X | | Linux command that gets each job of printer X (A to P) on its standard input |

### Network

| Key | Default | Meaning |
|---|---|---|
| assign | 0x0120-0x01FE | Range of the addresses that tdfsd assigns. It must be on the circuit of "node", or of "local_node" for a member. |
| peer | | A fixed address: "ADDRESS mac XX:XX:XX:XX:XX:XX" or "ADDRESS tty DEVICE". Up to 64 lines. |
| nodefile | | File in which tdfsd remembers the assigned addresses |
| route | allow | "tdfsd-only" prevents messages between computers. |
| controller | yes | "no" makes this tdfsd a member of a network with another controller. |
| probe | 3 | Number of times a controller asks for another one when it starts, each for half a second (0 to 10) |
| local_node | node 01 of the next circuit | Address of a member for the computers on its serial lines and TCP connections |

### Example

```
# general
node     = 0x0101
sysdir   = /srv/tdos/sys
sysdrive = A

# connections
listen   = 127.0.0.1:7010
ether    = udp:127.0.0.1:7011
#ether   = eth0
#tty     = /dev/ttyUSB0 38400 rtscts

# drives
drive A  = /srv/tdos/A
drive B  = /srv/tdos/B
drive C  = /srv/tdos/C ro

# printers
spooldir  = /srv/tdos/spool
printer A = lpr -P office

# addresses
nodefile = /srv/tdos/nodes
peer     = 0x0111 mac 52:54:00:00:01:01
```

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
