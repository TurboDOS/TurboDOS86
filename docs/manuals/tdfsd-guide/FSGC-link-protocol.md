[TDFSD File Server Guide](README.md)

# Appendix C: Link Protocol

This appendix gives an overview of the protocol between a circuit driver and tdfsd, version 3. It helps you to read a trace. If you want to write a driver, use the complete description in docs/link-protocol.md of the tdfsd repository, and an existing driver as a model: CKTSER.A for a serial line, or CKTNE2.A for Ethernet.

The protocol moves TurboDOS network messages without changing them. The 8086 Implementor's Guide describes circuit drivers in Chapter 5.

### Frames

On a serial line or TCP connection, a frame is:

```
7E | type | seq | contents ... | CRC high | CRC low | 7E
```

The bytes 7E and 7D inside a frame are sent as 7D, followed by the byte XOR 20. The CRC is CRC-16/CCITT with the initial value FFFF, over type, seq and contents.

On Ethernet, a frame is:

```
destination (6) | source (6) | 88 B5 | length (2) | type | seq | contents ...
```

The length is that of the contents, with the low byte first. There is no CRC of its own, because Ethernet has one.

| Type | Name | Contents |
|---|---|---|
| 01 | DATA | One TurboDOS network message, at most 184 bytes |
| 02 | ACK | None. Confirms a DATA frame. |
| 03 | HELLO | Version, flags, network address, boot id. tdfsd adds the address it has assigned. |
| 04 | PING | None. Asks whether the other side is there. |
| 05 | PONG | None. Answers PING. |
| 06 | UNREACH | Address of a computer that has gone |

### Exchange of Messages

- When a side starts, it sends HELLO each second until it gets an answer. The _boot id_ is a new number for each start. From a changed boot id, the other side sees that its partner has been restarted.
- Each side sends one DATA frame and waits for its confirmation before it sends the next. Bit 0 of "seq" alternates between 0 and 1, so that a repeated frame is recognized.
- A DATA frame can carry the confirmation of the frame before it. A request and its answer therefore take only two frames.
- Without a confirmation, a frame is repeated after 500 milliseconds. A TurboDOS driver gives up after 6 attempts, or 3 seconds, and reports to TurboDOS that the other side has failed.
- A side that has heard nothing for 2 seconds sends PING.

### Loading a System

A start-up program sends a message with a single byte, the download suffix, for example "Q". tdfsd answers with the first 128 bytes of OSSLAVEQ.SYS. This is repeated until tdfsd answers with a single byte, which is the system drive. The start-up program stores the system from address 0050:0000 and starts it there. The download uses the same messages as that of a TurboDOS master.

### Reading a Trace

Option -t writes every frame. In this example, a slave opens the file TYPE.CMD, and tdfsd answers:

```
855.740850 link1 R DATA  seq=0 len=56
    38 01 01 00 20 01 20 01 00 00 29 00 0F 00 20 01
    2B 01 C0 01 54 59 50 45 20 A0 20 20 43 4D 44 00
    00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
    00 00 00 00 00 00 00 00
855.740990 link1 T DATA  seq=128 len=56
    38 20 01 00 01 01 20 01 00 00 A9 00 0F 00 20 01
    00 00 C0 01 54 59 50 45 20 A0 20 20 43 CD 44 00
    00 00 08 54 44 00 00 01 00 00 09 00 00 00 00 00
    00 00 00 00 00 00 00 00
```

The first line of a frame shows the time in seconds, the connection, the direction (R is received by tdfsd, T is transmitted), the type, "seq" in decimal, and the length of the contents. The contents of a DATA frame start with the header of the message:

| Offset | Bytes in the example | Meaning |
|---|---|---|
| 0 | 38 | Length of the message |
| 1 | 01 01 | Address of the receiver, low byte first: 0x0101, tdfsd |
| 3 | 00 | Process id |
| 4 | 20 01 | Address of the sender: 0x0120 |
| 6 | 20 01 | Address of the originator |
| 8 | 00 | Process id of the originator |
| 9 | 00 | Forwarding level |
| 10 | 29 | Format code. Bit 7 is set in an answer. |
| 11 | 00 | Register AL: in an answer, the result |
| 12 | 0F | Register CL, the function number: here C-function 15, Open File |

The registers CH, DL, DH, BL and BH, a byte with the user number, and the file control block follow. In the answer, "seq" is 128: bit 7 says that the frame also confirms the request.

---

_© 2026 Lodden Services, LLC. Not a Software 2000 publication._
