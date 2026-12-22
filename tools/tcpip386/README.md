# TCPIP.386: TCP/IP for TurboDOS 86 PC SMP

`TCPIP.386` gives the whole machine one fixed IPv4 address on its virtio-net card, next to the `tdfsd` traffic on the same card. It uses [lwIP](https://github.com/lwip-tcpip/lwip) 2.2.1 without an operating system. **For now it answers ARP and ping, nothing more.** There is no TCP, UDP, DHCP or routing.

It needs a FAT boot with a virtio-net card: `INT 0x30` functions 242-244 ([Programmer's Guide](../../pcsmp/PROGRAMMERS_GUIDE_386.md)) give it the frames.

## Running it

Copy `TCPIP.386` and `TCPIP.CFG` to `A:` and set the address in `TCPIP.CFG`:

```text
; comment
ADDRESS 192.168.0.36
MASK    255.255.255.0
;GATEWAY 192.168.0.1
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

## Building it

```bash
cd tools/tcpip386
make fetch      # once: lwIP into lwip-source/ (git-ignored), checksums verified
make
```

`make fetch` needs `curl`, `tar` and `sha256sum`. `LWIP=DIR` keeps the sources elsewhere. `make` also builds `libc386` and `tlink86` if needed.

## Files

- `tcpip.c`: the card, `TCPIP.CFG` and the main loop
- `lwipopts.h`, `arch/cc.h`: lwIP options and compiler settings
- `fetch-lwip.sh`, `lwip-source.sha256`: fetch and check the pinned lwIP sources, which are not kept in this repository
- `lwip-source/COPYING` (after `make fetch`): lwIP's licence. Ship it with the binary.

`pcsmp/tests/smptest.py --tests ping` tests it in QEMU.
