[TDFSD File Server Guide](README.md)

# Chapter 3: Connecting Computers

This section shows how to connect each kind of computer. All examples use the configuration file from Chapter 2 and add lines to it. Restart tdfsd after you have changed the file.

### Choosing a Connection

A diskless 8086 slave needs a system and a start-up program that fit its connection:

| Connection | System | Start-up program | Loads the system over |
|---|---|---|---|
| Serial line | OSSLAVEQ.SYS | tdosboot.img | the serial line |
| NE2000 | OSSLAVEN.SYS | tdosbootN.img | the serial line |
| NE2000 | OSSLAVEN.SYS | tdosbootE.img | the NE2000 |
| Virtio-net | OSSLAVEV.SYS | tdosbootV.img | the serial line |
| Virtio-net | OSSLAVEV.SYS | tdosbootW.img | virtio-net |
| Network boot (PXE) | OSSLAVEU.SYS | bootund.0 | the network card |

"sysgen.sh" and "build-boot.sh" take the letter as their last argument. For example, this makes everything for an NE2000 card:

```
EMU=/path/to/emu2 scripts/sysgen.sh /path/to/tools build N
scripts/build-boot.sh build E
cp build/OSSLAVEN.SYS /srv/tdos/sys/
```

Every start-up program asks tdfsd for its own system. You can therefore keep all systems in "sysdir" and serve all kinds of slaves at the same time.

Ethernet is about ten times as fast as the serial line. Copying a file of 600K in QEMU (without hardware virtualization) takes:

| Connection | Time |
|---|---|
| Serial line | about 17 seconds |
| NE2000 | about 1.8 seconds |
| Virtio-net | about 1.8 seconds |

### Serial Line

**In QEMU.** The second serial port of the emulated PC is a TCP connection to the address in "listen". The script run-qemu.sh does this. Its complete command is:

```
qemu-system-i386 -machine isapc -cpu 486 -m 4 -display none \
    -drive file=build/tdosboot.img,format=raw,if=floppy -boot a \
    -serial mon:stdio \
    -chardev socket,id=tdfs,host=127.0.0.1,port=7010,reconnect-ms=1000,nodelay=on \
    -serial chardev:tdfs
```

Before version 9.2 of QEMU, write "reconnect=1" instead of "reconnect-ms=1000". Do not leave out "nodelay=on". Without it, each message waits for about 40 milliseconds.

**With a real computer.** Connect the second serial port (COM2) of the PC to a serial port of the Linux computer with a null-modem cable. Add a "tty" line:

```
tty = /dev/ttyS0 115200
```

Write the diskette image to a real diskette and start the PC from it:

```
sudo dd if=build/tdosboot.img of=/dev/fd0 bs=18k
```

The driver uses 115200 baud, 8 data bits, no parity and one stop bit, at I/O address 2F8. The console is the first serial port (COM1), so this system needs a terminal there. Each serial line connects one computer. If you use only serial lines and no TCP, write "listen = none".

The Linux user of tdfsd needs access to the serial port. On Debian and Ubuntu, this is the group "dialout".

### NE2000 Ethernet Card

**In QEMU.** QEMU sends every Ethernet frame to tdfsd as a UDP message. Add:

```
ether = udp:127.0.0.1:7011
```

Then start the slave. It loads its system over the card, too, and needs no serial line:

```
scripts/run-qemu.sh build/tdosbootE.img 7010 7011
```

For a second slave at the same time, add another Ethernet address, because tdfsd uses it to tell the computers apart:

```
scripts/run-qemu.sh build/tdosbootE.img 7010 7011 52:54:00:00:01:02
```

**With a real computer.** The PC needs a card that is compatible with the NE2000, in 8-bit mode at I/O address 300 (hexadecimal). It has to be in the same Ethernet network as the Linux computer. Routers do not pass on these frames, because they are not Internet protocol (IP) frames. Name the network interface of the Linux computer:

```
ether = eth0
```

The command "ip link" lists the names. tdfsd needs the permission to use raw Ethernet frames. You can give it once after each build:

```
sudo setcap cap_net_raw+ep ./tdfsd
```

Start the PC from a diskette with build/tdosbootE.img. Its console is the first serial port.

NOTE: The NE2000 driver has been tested in QEMU, but not yet with a real card.

### Virtio-Net

Virtio-net is a network card for virtual machines. The configuration is the same as for the NE2000:

```
ether = udp:127.0.0.1:7011
```

```
VIRTIO=1 scripts/run-qemu.sh build/tdosbootW.img 7010 7011
```

If you write your own QEMU command, it needs "-machine pc" and "disable-modern=on", because the driver uses the older form of virtio:

```
LOCAL=local.type=inet,local.host=127.0.0.1,local.port=7012
REMOTE=remote.type=inet,remote.host=127.0.0.1,remote.port=7011
qemu-system-i386 -machine pc -cpu 486 -m 4 -display none \
    -drive file=build/tdosbootW.img,format=raw,if=floppy -boot a \
    -serial mon:stdio \
    -netdev dgram,id=n0,$LOCAL,$REMOTE \
    -device virtio-net-pci,netdev=n0,disable-modern=on,mac=52:54:00:00:02:01
```

Give every slave its own "mac" and its own "local.port". The two variables only keep the command short.

If a virtual machine is connected to a bridge of the Linux computer, for example under Proxmox, use "ether" with the name of the bridge, such as "ether = vmbr0".

### Network Boot (PXE)

Most PCs can load a program over their network card when they are switched on. This function is called PXE. TurboDOS then uses the driver in the memory of the card, so it works with any card that can start the PC this way. The console is the screen and keyboard of the PC.

You need the system OSSLAVEU.SYS in "sysdir" and the start-up program:

```
scripts/build-boot.sh build U
```

This makes build/bootund.0. A PC finds it by means of a DHCP server and a TFTP server. tdfsd is neither of them. If your network has no other DHCP server, the program "dnsmasq" can do both. Its configuration could be:

```
interface=eth0
dhcp-range=192.0.2.100,192.0.2.150,12h
enable-tftp
tftp-root=/srv/tftp
dhcp-boot=bootund.0
```

Copy bootund.0 to /srv/tftp. If your network already has a DHCP server, do not start a second one. Set the boot file and the address of the TFTP server there. After it has been loaded, the start-up program talks to tdfsd directly over Ethernet, so tdfsd needs the "ether" line with the network interface:

```
ether = eth0
```

Then select "network" or "PXE" in the boot menu of the PC. The PC must start in the traditional way (BIOS, also called legacy or CSM), not with UEFI.

```
TurboDOS 1.44, (c) 1986 Software 2000, Inc., 2026 Lodden Services, LLC
PC slave over PXE UNDI, drives served by tdfsd
0A}
```

### Computers with Several Processors

The system in the directory "pcsmp" of the TurboDOS86 repository runs TurboDOS on every processor of a PC. It uses tdfsd in one of two ways:

- **Started from tdfsd.** The PC starts over PXE with bootsmp.0 and loads OSSLAVEP.SYS. The drives A through J are the drives of tdfsd.
- **Started from its own disk.** The drives A through D are on the disk. If tdfsd can be reached, the drives E through J are its drives A through F, and O and P are its drives G and H. Without tdfsd, the PC works just with its own disk.

For tdfsd, this PC is one computer with one connection, no matter how many processors it has. "pcsmp/README.md" describes the installation.

### Z80 Computers

The repository [TurboDOS/RomWBW](https://github.com/TurboDOS/RomWBW) contains Z80 TurboDOS for computers with the RomWBW firmware, such as the RC2014 and the SC126. This computer is a master and starts from its own disk. Its drives A through E are local, and its drives F through O are the drives A through J of tdfsd.

With a serial line, connect a second serial port of the Z80 computer and add, for example:

```
tty = /dev/ttyUSB0 115200
```

The SC126 can use a W5500 Ethernet module instead. This driver sends UDP messages, so the "ether" line must have an address that the SC126 can reach:

```
ether = udp:192.0.2.10:7011
```

The documentation in the RomWBW repository describes the drivers, their settings, and how to test the system in an emulator.

### MS-DOS Computers

A computer that runs MS-DOS or FreeDOS can use the drives of tdfsd, too. It needs an Ethernet card with a packet driver, and one of two programs from the repository [TurboDOS/tpcnet](https://github.com/TurboDOS/tpcnet):

- **TPCRDR** makes drives of tdfsd available as network drives of MS-DOS.
- **TurboDOS/PC** also provides the TurboDOS functions, with a network driver for the packet driver.

Chapter 5 of the _TurboDOS/PC 1.0 Guide_ describes how to install and use them. On the side of tdfsd, they need only an "ether" line:

```
ether = eth0
```

These computers talk to tdfsd only while a program uses a drive. tdfsd knows this and does not treat their silence as a failure.

NOTE: TPCRDR works with the directories described in Chapter 4. TurboDOS/PC has its own kind of subdirectories, which it keeps under user numbers. Neither of them shows the directories of the other.

### Serving All of Them

One configuration file can contain all connections:

```
listen = 127.0.0.1:7010          # serial lines of QEMU
tty    = /dev/ttyS0 115200       # a real serial line
ether  = udp:127.0.0.1:7011      # network cards of QEMU
ether  = eth0                    # real computers
```

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
