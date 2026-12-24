[TDFSD File Server Guide](README.md)

# Chapter 6: Building a Network

This section describes networks in which computers use each other's drives, and networks with several servers. You do not need it if all computers use only the drives of one tdfsd.

### Network Addresses

Every computer in a TurboDOS network has an address of two bytes. The first byte is the circuit, and the second one is the node on this circuit. tdfsd is node 01 on circuit 01, written 0x0101. All computers that it serves are on the same circuit.

A computer gets its address when it connects:

- The systems for diskless slaves ask tdfsd for an address. tdfsd assigns the next free one between 0x0120 and 0x01FE.
- A system can have an address of its own, set during system generation. tdfsd accepts it if no other computer has it.
- Older drivers have the address 0x0100. They can use tdfsd, but no other computer can reach them.

The log shows the address:

```
01:09:57 link 2: udp:127.0.0.1:7011/52:54:00:00:01:02 is node 0x0121 (assigned)
```

### Fixed Addresses

If other computers are to use the drives of a computer, its address must not change. There are two ways. With "nodefile", tdfsd remembers all addresses that it has assigned:

```
nodefile = /var/lib/tdfsd/nodes
```

With "peer", you choose the address yourself. tdfsd recognizes the computer by its Ethernet address or by its serial line:

```
peer = 0x0111 mac 52:54:00:00:01:01
peer = 0x0112 tty /dev/ttyUSB0
```

A computer that is connected by TCP has neither, so it cannot get a fixed address from tdfsd.

### Using Drives of Another Computer

A message to another computer of the circuit goes to tdfsd, which passes it on. Two things are necessary:

- The computer that has the disk must contain the module NETSVC, as every TurboDOS master does.
- The other computer must have an entry for the drive in the table DSKAST of its .PAR file.

In this example, a slave keeps the drives of tdfsd and adds drive A of computer 0x0111 as its drive P:

```
DSKAST = 0x80,(0x0101)   ; A: = tdfsd A
         0x81,(0x0101)   ; B: = tdfsd B
         ...
         0x80,(0x0111)   ; P: = drive A of computer 0x0111
```

The table has an entry for each of the 16 letters. The first number is 0x80 plus the number of the drive on the other computer (0 for A), and the second one is the address of that computer. The tables PTRAST for printers and QUEAST for queues have the same form. Link the system again after you have changed the file, copy it to "sysdir" and restart the slave.

If the other computer cannot be reached, a program gets an error and does not wait for ever. MS-DOS computers and computers with older drivers cannot serve others.

To prevent all messages between computers, write:

```
route = tdfsd-only
```

### Several Servers

Several tdfsd programs, usually on different Linux computers, can share an Ethernet network. Exactly one of them is the _controller_. It starts the slaves, assigns addresses and passes on messages. The others are _members_ and only serve their drives and printers.

The controller needs no special setting:

```
node    = 0x0101
ether   = eth0
sysdir  = /srv/tdos/sys
drive A = /srv/tdos/A
drive B = /srv/tdos/B
```

On the second Linux computer, the member has an address of its own:

```
controller = no
node       = 0x0102
ether      = eth0
listen     = none
drive C    = /srv/tdos/C
```

A TurboDOS computer uses the drives of both if its DSKAST names both addresses:

```
DSKAST = 0x80,(0x0101)   ; A: = drive A of the first server
         0x81,(0x0101)   ; B: = drive B of the first server
         0x82,(0x0102)   ; C: = drive C of the second server
```

```
0A}TYPE C:SECOND.TXT

On the second server
```

When a controller starts, it asks for about 1.5 seconds whether there is another one. If there is, it ends:

```
01:18:00 probing Ethernet segment for an existing controller (3 probes)...
01:18:00 controller 02:00:54:44:46:53 (node 0x0101) already owns circuit 01 on eth0
```

The member keeps looking for its controller, so the order in which you start them does not matter. If the controller stops, the drives of the member cannot be reached, either.

You can try this on one Linux computer. Use a multicast address instead of the network interface, and give the member another Ethernet address:

```
ether = mcast:230.0.0.1:7011
mac   = 02:00:54:44:46:54
```

The computers in QEMU join in with "-netdev socket,id=n0,mcast=230.0.0.1:7011". The connections "udp:" and TCP reach only one server and are not suitable.

### Computers behind a Second Server

A member can also serve computers on its own serial lines and TCP connections. They are on a circuit of their own, on which the member has the address "local_node":

```
controller = no
node       = 0x0102
local_node = 0x0201
ether      = eth0
tty        = /dev/ttyS0 115200
```

If you leave out "local_node", it is node 01 on the next circuit, here 0x0201. The member passes on messages between the two circuits.

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
