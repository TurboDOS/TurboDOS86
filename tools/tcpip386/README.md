# TCPIP.386: TCP/IP for TurboDOS 86 PC SMP

`TCPIP.386` gives the whole machine one fixed IPv4 address on its virtio-net card, next to the `tdfsd` traffic on the same card. It uses [lwIP](https://github.com/lwip-tcpip/lwip) 2.2.1 without an operating system. It answers ARP and ping, and it can be a **Telnet server** for the consoles of other APs. There is no UDP, DHCP or routing yet.

It needs a FAT boot with a virtio-net card: `INT 0x30` functions 242-244 ([Programmer's Guide](../../pcsmp/PROGRAMMERS_GUIDE_386.md)) give it the frames, and 245-247 the consoles.

## Running it

Copy `TCPIP.386` and `TCPIP.CFG` to `A:` and set the address in `TCPIP.CFG`:

```text
; comment
ADDRESS 192.168.0.36
MASK    255.255.255.0
;GATEWAY 192.168.0.1
;TELNET 2 3
```

`GATEWAY` is optional: without it the machine answers only its own network. Then start it on a spare AP. It keeps that AP until it ends:

```text
0A}TCPIP
TCPIP: address 192.168.0.36 mask 255.255.255.0 gateway none
TCPIP: ready, Q ends it, S shows counts
```

- `TCPIP D:NAME.CFG` reads another file.
- It does not check whether another machine already has the address.
- There are 128 receive buffers, so bursts of frames and the fragments of large pings come through. If they are all full, frames are lost.

## Telnet

> **There is no password.** Every AP is logged on with full privileges, and anyone who can reach port 23 can use them all. That includes a session that someone else has left running. Nothing is encrypted. Turn Telnet on only in a network that you trust.

Telnet is off until `TCPIP.CFG` has a line with the APs that it may use, for example `TELNET 2 3`. The AP that runs `TCPIP` is left out. A client that connects gets a menu:

```text
TurboDOS

  AP 2   free
  AP 3   detached

Number = connect to that AP, R number = give a detached AP back to the
machine's own console, Q = quit: 2

Connected to AP 2. Closing the connection detaches it.
```

Press Return for the prompt.

- **The machine's own console** of that AP shows `[This console is in use by Telnet]`, and keys typed there are lost.
- **Closing the connection detaches the AP.** It and its program go on, but their output is thrown away until someone connects again. The screen is not redrawn. `R 2` in the menu gives AP 2 back to the machine's own console.
- A client that crashes or loses its network is noticed after about two minutes. Until then its AP stays `in use`.
- A client that stops reading holds up the program on its AP, and nothing is lost.
- There can be 12 connections at once. One that chooses nothing in the menu for two minutes is closed.
- When `TCPIP` ends in any way, all consoles go back to the machine.

### Starting it at boot

Each AP runs the command in its own `WARMSTnn.AUT` on `A:`. For AP 1:

```text
0A}AUTOLOAD TCPIP
0A}RENAME AUTOLOAD.AUT WARMST01.AUT
```

`TCPIP` then starts when the machine boots, after `PCSRESET 1`, and again after `Q` or an abort. To stop that, delete `WARMST01.AUT` first (`DELETE WARMST01.AUT ;N`), from any AP.

### Reaching a VM

- **Bridged virtio-net card** (such as on Proxmox): clients connect to the address in `TCPIP.CFG`. It must be free on that network. This has not been tested yet.
- **QEMU without a bridge:** `TELNET=2323 pcsmp/run-serial.sh fat IMAGE` forwards port 2323 of `BIND` (127.0.0.1) to port 23 of `192.168.0.36` inside the VM's private network. It needs no privileges.

## Building it

```bash
cd tools/tcpip386
make fetch      # once: lwIP into lwip-source/ (git-ignored), checksums verified
make
```

`make fetch` needs `curl`, `tar` and `sha256sum`. `LWIP=DIR` keeps the sources elsewhere. `make` also builds `libc386` and `tlink86` if needed.

## Files

- `tcpip.c`: the card, `TCPIP.CFG` and the main loop
- `telnet.c`, `telnet.h`: the Telnet server
- `lwipopts.h`, `arch/cc.h`: lwIP options and compiler settings
- `fetch-lwip.sh`, `lwip-source.sha256`: fetch and check the pinned lwIP sources, which are not kept in this repository
- `lwip-source/COPYING` (after `make fetch`): lwIP's licence. Ship it with the binary.

`pcsmp/tests/smptest.py --tests ping,telnet` tests it in QEMU.
