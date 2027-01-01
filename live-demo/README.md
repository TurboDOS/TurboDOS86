# TurboDOS 86 1.45 SMP Live Demo (Bootable HD/USB Image & Live ISO)

A self-contained, self-hosting **TurboDOS 86 1.45 SMP** demo system that boots directly from a FAT16 hard-disk/USB image or a bootable Live ISO—no PXE server or `tdfsd` required—and automatically connects to **`tdfsd`** if a supported network interface is present. The [release bulletin](../docs/manuals/release-1.45-bulletin.md) says what is new in 1.45.

There is also a ready-made image of the release, [`images/turbodos-1.45-pcsmp.zip`](../images/) ([release/README.md](../release/README.md)). It is this demo with all sources, also those of the Z80 version, in CP/M user areas instead of `A:\BUILD` and `A:\SRC`.

## What's Included

- **Multi-CPU TurboDOS 86 1.45 SMP** (BSP master + up to 11 AP Virtual-8086 slaves with ~958 KB private real-mode RAM + 2 MB flat 32-bit Ring-3 RAM each, switched via `Alt-F1..F11` and `Alt-F12`).
- **Native 32-Bit `.386` Mode & Unified CLI (`CMDINT38` + `LOD386` + `MPMSUP`)**:
  - Each AP runs flat 32-bit protected-mode `.386` programs natively from the `A}` prompt without invoking `CPM386.CMD`, with Concurrent DOS 386–aligned `INT 30h` BDOS extensions, record locking (`MPMSUP`), and TurboDOS T-function bridge (`230..241`, including network-routable `T-41` RPC).
  - `CMDINT38` searches **`.386` → `.CMD` → `.EXE`** on 386 APs and **`.CMD` → `.EXE`** on BSP/16-bit nodes, launching MS-DOS `.EXE` files transparently via `TPC3.CMD` while keeping `.COM` unambiguous for Z80/`TZ80`.
  - See [PROGRAMMERS_GUIDE_386.md](../pcsmp/PROGRAMMERS_GUIDE_386.md) (also included on-disk as `A:\DEMO\GUIDE386.TXT`) and [tools/tlink86/README.md](../tools/tlink86/README.md).
- **32-Bit Tools and C Library** (APs only):
  - **`FASM.386`**: the flat assembler ([tools/fasm386](../tools/fasm386/README.md)). It makes `.386` programs and `.O` files for `TLINK86`.
  - **`A:\LIB\`** (`CRT0_386.O`, `LIBC386.A`) and **`A:\INC\`** (headers): the C library [libc386](../tools/libc386/README.md). C and Zig programs are compiled on another machine and can be linked here.
- **FAT directories, file dates and command recall**: the prompt shows the directory, `DIR ;D` the date and time of each file, and the up-arrow key or `Ctrl-R` calls back the last command to edit it.
- **TCP/IP** over a VirtIO-Net card. It does not start by itself, and every server is off until you make a file of users and start it with a config file that turns it on. See [TCP/IP, Telnet and SSH](#tcpip-telnet-and-ssh).
  - **`TCPIP.386`**: ping, Telnet for the consoles of other APs, FTP, and the guest agent for Proxmox.
  - **`TCPIPS.386`**: the same with SSH and SFTP, for a Pentium or later.
- **FreeDOS 1.4 on a CPU**: entry 4 of the boot menu runs a real FreeDOS on AP 3 while the other CPUs run TurboDOS. See [FreeDOS on CPU 3](#freedos-on-cpu-3).
- **Background jobs**: an AP can work as a batch worker, with its queue on a `tdfsd` drive or a CP/M slice (not on `A:`, which is FAT). See [Batch Worker](../pcsmp/README.md#batch-worker).
- **Auto-detecting Network Driver (`CKTANY`)**:
  1. Probes **PXE UNDI** first (`0040:00F0` / `INT 1Ah AX=5650h`) — works with any NIC when PXE/iPXE booted.
  2. Falls back to **VirtIO-Net PCI** (`1AF4:1000`) — works out of the box in QEMU, KVM, Proxmox, and VirtualBox (with VirtIO-Net).
  3. If neither is present, prints **`Network: unable to network (standalone mode)`** on the sign-on banner and continues normal standalone operation off the local FAT16 drive with zero delay.
- **Full TurboDOS 86 Utility Suite (`A:\`)**:
  - All 44 stock TurboDOS 86 `.CMD` utilities (`TASM`, `TLINK`, `PACKAGE`, `TBUG`, `OTOASM`, `TZ80`, `TPC2`, `DIR`, `COPY`, `TYPE`, `DELETE`, `RENAME`, `SET`, `SHOW`, `DATE`, `DRIVE`, `DUMP`, `BACKUP`, `PRINT`, `QUEUE`, etc.).
  - PC SMP, 32-bit & FAT16 utilities: **`TLINK86.386`** / **`TLINK86.CMD`** (native TurboDOS linker for `.CMD`/`.SYS`/`.386`), **`CPM386`**, **`PCSLIST`**, **`PCSRESET`**, **`TDFDISK`**, **`CD`**, **`MKDIR`**, **`RMDIR`**, **`VER`**, **`TPC3`** (MS-DOS 3.30 emulator + `COMMAND.COM`-like shell), and **`TPA`**.
- **Self-Hosting Build Kit (`A:\BUILD\`) & Full OS Source Tree (`A:\SRC\`)**:
  - `A:\BUILD\`: all `.O` files, with the PC SMP modules as `pcsmp/build.sh` assembled them, `STDMASTR.PKG`, `STDSLAVE.PKG` (configured with `CMDINT38` + `DSPCHRID`), and PC SMP `.A`/`.GEN`/`.PAR` sources (`LOD386`, `CMDINT38`, `MPMSUP`, `FATMGR`, `CKTANY`, `SYSJOIN`, etc.) so you can assemble and link TurboDOS 86 utilities or OS images natively inside TurboDOS 86. The two systems that the demo starts, `OSSLAVEF.SYS` and `OSSLAVES.SYS` (made as `OSSLAVSF.SYS`), are byte for byte those of `pcsmp/build.sh` when made there. `README.TXT` there says how, and how to install them.
  - `A:\SRC\`: all TurboDOS 86 1.45 `.A` source files (`CMDINT.A`, `FILMGR.A`, `FILCOM.A`, `LCLUSR.A`, `NETSVC.A`, `NETFWD.A`, `OSLOAD.A`, `SYSNIT.A`, etc.), organized with board subdirectories (`CPS16X`, `CPS186`, `CPZ186`, `CPZ186B`, `CTVI925`, `MCDCPS`, `MTVI925`) and `SMP/`.
- **On-Disk Demos (`A:\DEMO\`)**:
  - `README.TXT`, `HELLO.A` (native 8086 assembly example), the 32-bit `.386` Ring-3 stress test suite (`STRES386.386`, `STRES386.C`, `TDOS386.H`), `HELLO386.ASM` for `FASM`, the C library test (`TSTLIBC.386`, `.C`), a Zig program (`ZIGHELLO.386`, `.ZIG`), and the `TPC3` DOS compatibility test suite (`TPC3TEST.COM`, `TPC3CHLD.EXE`, `TPC3TEST.BAT`).
  - `BULLETIN.TXT`, the release bulletin of 1.45, and guides: `GUIDE386.TXT`, `LIBC386.TXT`, `FASM386.TXT`, `TCPIP.TXT`, `TPC3.TXT`, `FREEDOS.TXT`.
  - Licences of the flat assembler and lwIP: `FASMLIC.TXT`, `LWIPLIC.TXT`. `TCPIPS.386` contains wolfSSL and wolfSSH and is under the GNU General Public License, version 3: `GPL3.TXT`, and `SOURCES.TXT` with the way to its sources. **Whoever passes the image on passes these on with it.**
- **Boot menu**: 1. TurboDOS on the PC screen (default), 2. FreeDOS, 3. TurboDOS with [serial consoles](../pcsmp/README.md#console-choice), 4. TurboDOS with FreeDOS on CPU 3, and 5. iPXE if the image was built with it.
- **Dual-Boot FreeDOS 1.4 (`A:\FDOS\`)**:
  - Shares the exact same FAT16 partition (`C:` in FreeDOS = `A:` in TurboDOS) and includes `EDIT`, `MEM`, `MORE`, `ATTRIB`, `FC`, `XCOPY`, `DELTREE`, plus `NE2000Q.COM` / `TPCRDR.COM` (`TDFSD.BAT`).

## Drive Map (Local Drives First)

| Drive | Target | Notes |
|---|---|---|
| `A:`–`D:` | Local BIOS disk FAT12/FAT16 partitions `0..3` | `A:` is the boot disk (shared with FreeDOS `C:`) |
| `E:`–`J:` | `tdfsd` drives `A:`–`F:` | Available automatically when connected to `tdfsd` |
| `K:`–`N:` | Local RomWBW hd1k CP/M slices `0..3` | Optional CP/M partitions on local disks |
| `O:`–`P:` | `tdfsd` drives `G:`–`H:` | Available automatically when connected to `tdfsd` |

## Running the Demo

### 1. QEMU (Fastest Way to Try)

```bash
# Boot standalone HD image (offline, zero network setup):
./live-demo/run-qemu.sh img --snapshot

# Boot Live ISO (RAM-backed writable 16 MB FAT16 disk):
./live-demo/run-qemu.sh iso

# Boot with tdfsd connected on UDP port 7011:
./live-demo/run-qemu.sh img --tdfsd 7011

# Boot with 127.0.0.1:2323 passed on to the Telnet server (see "TCP/IP, Telnet and SSH"),
# and the same for SSH and SFTP on port 2222:
./live-demo/run-qemu.sh img --telnet 2323 --ssh 2222
```

Manual QEMU command (standalone):

```bash
qemu-system-i386 -machine pc -smp 4 -m 64 \
  -drive file=turbodos86-demo.img,format=raw,if=ide -net none
```

Manual QEMU command (Live ISO):

```bash
qemu-system-i386 -machine pc -smp 4 -m 64 \
  -cdrom turbodos86-demo.iso -boot d -net none
```

### 2. Real PC (USB Flash Drive, Hard Disk, or Live CD)

- **USB Flash Drive / Hard Disk (persistent read-write FAT16)**:
  ```bash
  sudo dd if=turbodos86-demo.img of=/dev/sdX bs=4M status=progress conv=fsync
  ```
  Boot via Legacy BIOS / CSM. Choose **1. TurboDOS 86 SMP** or **2. FreeDOS 1.4**.
- **CD / Live ISO / Ventoy**:
  Burn or boot `turbodos86-demo.iso` (Legacy BIOS / CSM, ≥ 64 MB RAM recommended). `memdisk` loads the 16 MB FAT16 image into RAM so you have a fully writable `A:` drive without modifying your host disk.

### 3. VirtualBox / Proxmox / VMware

- **VirtualBox**: convert raw image with `VBoxManage convertfromraw turbodos86-demo.img turbodos86-demo.vdi --format VDI` (or attach `turbodos86-demo.iso` directly). Set OS type to *Other/DOS*, Legacy BIOS, 2–8 CPUs, 64 MB RAM, and **VirtIO-Net** NIC if connecting to `tdfsd`.
- **Proxmox VE**: create a SeaBIOS VM (4 CPUs, 64 MB RAM, IDE disk, VirtIO-Net NIC) and import the disk via `qm importdisk <vmid> turbodos86-demo.img <storage>` or boot `turbodos86-demo.iso` from CD-ROM.

## First-Boot Walkthrough

1. On boot, **BSP (`Alt-F12`)** shows the TurboDOS 86 sign-on banner and network status (`Network: virtio-net active`, `Network: PXE UNDI active`, or `Network: unable to network (standalone mode)`).
2. Switch between CPUs using **`Alt-F1`..`Alt-F11`** (AP slaves) and **`Alt-F12`** (BSP master).
3. Try native commands:
   ```text
   PCSLIST              ; view running AP CPUs and IPC ring counters
   TPA                  ; view node ID and free TPA (~948 KB on APs)
   VER                  ; TurboDOS version, CPU and network node
   DATE                 ; date and time, set from the clock of the PC
   DIR ;D               ; files with the date and time of their last change
                        ; (up-arrow or Ctrl-R: the last command again)
   CD DEMO
   TYPE README.TXT      ; read the on-disk cheat sheet (TYPE takes no directory names)
   CD /
   MKDIR TEST           ; create a directory on FAT16 A: (or tdfsd E:)
   CD TEST              ; change directory (programs in A:\ remain runnable!)
   CD ..
   RMDIR TEST
   ```
4. Try **native 32-bit `.386` mode** on an AP (`Alt-F1`..`Alt-F11`):
   ```text
   TLINK86              ; runs TLINK86.386 natively on APs (TLINK86.CMD on BSP Alt-F12)
   CD DEMO
   FASM HELLO386.ASM HELLO386.386   ; assemble with the flat assembler
   HELLO386
   CD /LIB
   TLINK86 -M 512 -O TSTLIBC.386 CRT0_386.O TSTLIBC.O LIBC386.A   ; link a C program
   TSTLIBC              ; LIBC386_TEST:PASS
   CD /DEMO
   TYPE GUIDE386.TXT    ; read the TurboDOS-386 Programmer's & API Guide
   ZIGHELLO             ; a program written in Zig
   STRES386 0 FAT       ; 12-test Ring-3 API, record lock, T-func & FAT16 stress suite
   ```
   - `.386`, `.CMD` and `.EXE` programs in the root of `A:` are found from any directory of `A:`.
   - `TLINK86` reads files from the current directory only, so link in `A:\LIB`.
   - `STRES386` ends in the root directory.
5. Assemble and run a program **natively inside TurboDOS 86**:
   ```text
   CD DEMO
   TASM HELLO.A -X
   TLINK HELLO.CMD
   HELLO
   ```
   Or rebuild system utilities from `A:\BUILD\`:
   ```text
   CD /BUILD
   DO BLDUTIL
   ```
   `A:\BUILD\README.TXT` says how to make the whole system there and start it.
6. Launch MS-DOS `.EXE` files directly or use the **MS-DOS 3.30 shell (`TPC3`)**:
   ```text
   CD DEMO
   TPC3CHLD             ; launches TPC3CHLD.EXE transparently via TPC3.CMD
   TPC3
   A:\>CD \DEMO
   A:\DEMO>TPC3TEST.BAT
   A:\DEMO>EXIT
   ```

## TCP/IP, Telnet and SSH

> **Telnet asks for a user id and a password, but nothing is encrypted.** SSH and SFTP are encrypted. Whoever logs on with any of them has full privileges and can read and change the files on all drives. Use them only in a network that you trust.

It needs a VirtIO-Net card. The address in all four `.CFG` files is `192.168.0.36`, with mask `255.255.255.0`. On a real network, change it to a free address first, for example with `EDIT` under FreeDOS. Then in the root directory on `Alt-F1` (the `.CFG` files are there):

```text
TCPIP                ; answers ping; Q ends it
TCPIP TELNET.CFG     ; the same, and Telnet to APs 2 and 3
TCPIPS SSH.CFG       ; SSH to APs 2 and 3, and SFTP for the files (Pentium or later)
```

The demo has no users, so all of these stay off until you make `A:\USERID.SYS`, with a line for each user: user id, password (up to 8 characters each) and a user number. The DOS shell can write it. Choose your own user id and password:

```text
TPC3
ECHO myname,mypasswd,0 > \USERID.SYS
EXIT
```

`>>` adds another user. On the ISO, `A:` is in memory, so the file is gone after a restart.

`TCPIP` and `TCPIPS` keep their AP until `Q` ends them, and only one of them can run at a time. In QEMU no change of address is needed: with `run-qemu.sh img --telnet 2323 --ssh 2222` these reach the servers, from this machine only:

```bash
telnet 127.0.0.1 2323
ssh -p 2222 myname@127.0.0.1
sftp -P 2222 myname@127.0.0.1
```

`TCPIPS` makes a host key, `A:\TCPIPS.KEY`, at its first start and shows its fingerprint. If you copy a disk on which it has run, delete `TCPIPS.KEY` and `TCPIPS.SED` on the copy. On the ISO, and with `--snapshot`, each start has another key, and `ssh` will warn about it.

FTP, logging on with a key, single commands (`EXEC`) and the guest agent for Proxmox are lines in the same files. `A:\DEMO\TCPIP.TXT` ([README](../tools/tcpip386/README.md)) has the rest.

## FreeDOS on CPU 3

Entry 4 of the boot menu starts the same system, but AP 3 (`Alt-F3`) runs FreeDOS 1.4 from the diskette image `A:\FREEDOS.IMG`, at the same time as TurboDOS on the other CPUs. The machine needs four CPUs. At its prompt, this gives FreeDOS the disk of TurboDOS as `C:`:

```text
CKTRDR C:=A
```

With `tdfsd`, `CKTRDR C:=A E:=0101:A` adds its drive `A:`. `NET USE` changes the drives afterwards, `NET TIME` sets the clock of FreeDOS. A program that uses an I/O port or divides by zero restarts this AP. `A:\DEMO\FREEDOS.TXT` ([Chapter 6 of the TurboDOS/PC Guide](../docs/manuals/turbodos-pc-guide/PCG6-freedos-on-an-ap.md)) has the rest.

Its master is `A:\OSSLAVDF.SYS`, which is `OSSLAVEF.SYS` with another letter for AP 3 in the patch point `SSTCSB`. If you install a system of your own, that file stays as it was.

## Connecting the Demo to `tdfsd`

If you run **`tdfsd`** (the Linux TurboDOS network file server), the Live Demo mounts `tdfsd` drives `A:`–`F:` as **`E:`–`J:`** and `G:`–`H:` as **`O:`–`P:`** (with full FAT-style Linux subdirectories via `CD`/`MKDIR`/`RMDIR` and `TPC3`!).

### 1. Start `tdfsd` on Linux

Copy [tdfsd.conf.example](tdfsd.conf.example), create the drive directories, and start `tdfsd`:

```bash
mkdir -p ~/tdfsd-demo/drives/{A,B,C,D,E,F,G,H,spool}
cp live-demo/tdfsd.conf.example ~/tdfsd-demo/tdfsd.conf
cd ~/tdfsd-demo
/path/to/tdfsd -c tdfsd.conf -v
```

### 2. Attach Networking

- **QEMU (local UDP bridge, no root needed)**:
  ```bash
  ./live-demo/run-qemu.sh img --tdfsd 7011
  ```
  `CKTANY` automatically detects the `virtio-net-pci` adapter (`Network: virtio-net active`) and connects to `tdfsd` on UDP port `7011`. Under FreeDOS (Menu entry 2), run `TDFSD` at `C:\>` to load `NE2000Q` + `TPCRDR` (`F:`–`M:` = `tdfsd A:`–`H:`).
- **Real LAN / Proxmox Bridge (raw EtherType `0x88B5`)**:
  1. Grant raw socket permission to `tdfsd`:
     ```bash
     sudo setcap cap_net_raw+ep /path/to/tdfsd
     ```
  2. Uncomment `ether = eth0` (using your actual LAN interface) in `tdfsd.conf` and restart `tdfsd`.
  3. On Proxmox / KVM, attach a legacy **VirtIO-Net** NIC bridged to that LAN (`CKTANY` detects it automatically).
  4. On a **physical PC** with an Intel/Realtek/Broadcom NIC, boot via **PXE** (e.g. `bootsmp.0` or iPXE) so the NIC's **UNDI** stack stays resident in RAM — `CKTANY` automatically detects UNDI (`Network: PXE UNDI active`) and talks directly to `tdfsd` over EtherType `0x88B5`.
     *(Note: a standard BIOS only loads its UNDI stack when PXE-booting; booting directly from USB/CD without PXE leaves no BIOS UNDI stack in RAM, so `CKTANY` will report `unable to network (standalone mode)` unless VirtIO-Net is present or booted via PXE/iPXE.)*

## Building the Images from Source

Host dependencies (Debian/Ubuntu):

```bash
sudo apt install syslinux syslinux-common isolinux xorriso mtools dosfstools nasm gcc-multilib fasm curl
```

These variables name what is not in this repository:

| Variable | What it is |
|---|---|
| `EMU` | the emulator `emu2` |
| `TOOLS` | folder with the stock TurboDOS commands. `pcsmp/build.sh` uses `TASM.CMD`, `TLINK.CMD` and `PACKAGE.CMD` of it, and `mkdemo.sh` copies all its `.CMD` files to the disk |
| `FD14` | FreeDOS 1.4 diskette image (default: `images/fd14.img` in `LAB`). Without it the demo has no FreeDOS |
| `WATCOM` | Open Watcom v2, for `DIR` (default: `~/src/watcom`, see [`cmds/`](../cmds/README.md)) |
| `TPCNET` | clone of [tpcnet](https://github.com/TurboDOS/tpcnet), for FreeDOS on CPU 3 (default: `~/src/tpcnet`) |

**Leave `DIST86` unset for `pcsmp/build.sh`.** It then assembles all modules from source. With `DIST86` it takes the old objects of that folder instead. `ipxe` (optional) adds the iPXE entry to the boot menu.

Build everything:

```bash
# 1. Assemble and link PC SMP binaries (OSSLAVEF.SYS, OSSLAVES.SYS, TDOSBOOT.BIN, utilities)
bash pcsmp/build.sh

# 2. Build native TLINK86 (.386 and .CMD) and test binaries (STRES386.386, TPC3TEST)
make -C tools/tlink86
bash pcsmp/tests/build.sh

# 3. Build the flat assembler, TCP/IP and the Zig demo (fetches fasm, lwIP, wolfSSL
#    and wolfSSH once;
#    mkdemo.sh leaves out, with a note, what is not built)
make -C tools/fasm386 fetch && make -C tools/fasm386
make -C tools/tcpip386 fetch && make -C tools/tcpip386
ZIG=zig bash tools/zig386/build.sh      # Zig 0.13 or 0.14, see tools/zig386/README.md

# 4. Build 64 MB HD/USB FAT16 image -> work/turbodos86-demo.img
bash live-demo/mkdemo.sh

# 5. Build bootable Live ISO -> work/turbodos86-demo.iso
bash live-demo/mkiso.sh
```

Test them in QEMU. The first two go through the walkthrough above, the first also through the build kit and the other entries of the boot menu, and the last runs the load, console and network tests of `pcsmp` on the demo disk:

```bash
live-demo/demotest.py img --tdfsd ../tdfsd/tdfsd
live-demo/demotest.py iso
CONSOLE=serial bash live-demo/mkdemo.sh work/demo-serial.img
pcsmp/tests/smptest.py --image work/demo-serial.img --tests stress,copy,special,serialno,frames,share,ping,telnet,ftp --dist86 "$TOOLS"
```
