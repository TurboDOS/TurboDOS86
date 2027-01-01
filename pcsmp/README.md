# TurboDOS 86 PC SMP (PXE UNDI, PC Screen or Serial Consoles)

Runs TurboDOS 86 1.43 across all cores of a real x86 PC booted over PXE (`bootsmp.0`):

- **BSP (CPU 0)** runs `OSMASTRS.SYS` (TurboDOS master, `~396 KB` RAM):
  - **Circuit 01 (`CKTDRA`)**: `CKTUND` — PXE UNDI link to `tdfsd` (drives `A:`–`J:`).
  - **Circuit 02 (`CKTDRB`)**: `CKTSMPM` — shared-memory SPSC rings to AP `1..11`.
  - **Local disk (`DSKDRA`)**: `DSKBIO` — BIOS `INT 13h` EDD driver for CP/M partitions (`0x2E`, `0xD8`, `0x52`, `0xDB`), exposing 8 MB slices as `K:`–`N:`, plus FAT12/FAT16 partitions (`0x01`, `0x04`, `0x06`, `0x0E`) as `O:`–`P:` via `FATMGR`.
  - **Consoles (`CONDRA`)**: `CONVC` on the PC screen, or `CONBSM` + `VSERSMP` on serial ports (see [Console Choice](#console-choice)). `CONVC` — VGA text mode + ANSI emulation with 12 consoles switched by `Alt-F1`..`Alt-F11` (AP `1..11`) and `Alt-F12` (BSP master), plus a row-25 status bar (`*` marks consoles with new output).
  - **Server processes**: `NMBSVC = 11` (one per AP slave).
- **APs (CPU `1..N`, capped at 11)** run `OSSLAVES.SYS`, loaded from `A:` through the master (see [How an AP gets its system](#how-an-ap-gets-its-system)), in **Virtual 8086 mode (`VM=1`, `IOPL=3`, `CR4.VME=1`)** with per-CPU paging (`CR3`), blocked TSS IOPB (`0xFF`), `CONSMP` IPC console rings, and **`~958 KB` private RAM** each.

Everything TurboDOS-side builds purely with TurboDOS 86's `TASM.CMD`, `PACKAGE.CMD`, and `TLINK.CMD` under `emu2`. NASM is used only for the PXE loader (`bootsmp.0`) and to emit `BYTE` tables from `blobs.asm` for `SMPMAIN.A`.

## Quick Start

```bash
./lab build pcsmp
```

Outputs:
- `drives/A/OSSLAVEP.SYS` — concatenated boot image fetched by `bootsmp.0` from `tdfsd`:
  - `SMPMAIN.SYS`, whole 128-byte records (relocates itself to `6000:0000`; ≤ 56 KB, because the start code of the APs is at `0x6F000`)
  - after it `OSMASTRS.SYS` (≤ 64 KB, moved to `0050:0000` for the BSP)
- `drives/A/OSSLAVES.SYS` — the system of the APs. **It must be on `A:` of the master**: every AP loads it from there, at boot and after each reset. It is not part of the boot image
- `work/pcsmpbuild/OSSLAVSF.SYS` — the same for the FAT16 systems, with `F:` as spool drive. `mkfatimg.sh` puts it on the disk as `OSSLAVES.SYS`
- `work/pcsmpbuild/OSSLAVEC.SYS`, `OSSLAVFC.SYS`, `bootsmc.0` — the same boot images and PXE NBP with serial consoles
- `images/bootsmp.0` — PXE NBP (`tdfsd/boot/bootser.asm -DUNDI -DSUFX="'P'"`)
- `work/OSSLAVEF.SYS` & `work/TDOSBOOT.BIN` — standalone FAT16 SMP image (`OSMASTFT.SYS` + `SMPMAIN.SYS`) and SYSLINUX real-mode bzImage loader
- `drives/A/PCSLIST.CMD`, `PCSRESET.CMD`, `TDFDISK.CMD`, `CD.CMD`, `DATE.CMD`, `DIR.CMD`, `TPC3.CMD`

On a real PC (needs ≥ 16 MB RAM for 11 APs), press **F8** at `pxe01`'s PXE prompt and choose **"TurboDOS 86 SMP: master + one slave per CPU (Alt-F1..F11, Alt-F12)"**.

## Console Choice

The console is chosen by the master's `.GEN`/`.PAR` set. Everything else is the same. The APs run `OSSLAVES` with the PXE systems and `OSSLAVSF` (`OSSLAVES` with another spool drive) with the FAT16 ones.

| Boot | PC screen (`CONVC`) | Serial (`CONBSM` + `VSERSMP`) |
|---|---|---|
| PXE (`A:`–`J:` = `tdfsd`) | `OSMASTRS.GEN`/`.PAR` → `OSSLAVEP.SYS`, `bootsmp.0` | `OSMASTRC.GEN`/`.PAR` → `OSSLAVEC.SYS`, `bootsmc.0` |
| FAT16 (`A:`–`D:` local) | `OSMASTFT.GEN`/`.PAR` → `OSSLAVEF.SYS` | `OSMASTFC.GEN`/`.PAR` → `OSSLAVFC.SYS` |

`build.sh` first assembles the standard modules from the sources of this repository (`build/build-dist.sh`, into `work/dist86`). It needs `emu2` (`EMU`) and a folder with `TASM.CMD`, `TLINK.CMD` and `PACKAGE.CMD` (`TOOLS`, `~/src/turbodos86` if not set). `DIST86=DIR` takes ready-made `.O` files and the tools from `DIR` instead.

With serial consoles the master is on `COM1` (115200 8N1) and AP `k` is on port `k` of a QEMU `virtio-serial-pci` device (`disable-modern=on`), so every CPU can be reached over telnet. `run-serial.sh` starts such a VM:

```bash
pcsmp/build.sh
CONSOLE=serial pcsmp/mkfatimg.sh work/pcsmp-serial.img
CPUS=4 pcsmp/run-serial.sh fat work/pcsmp-serial.img
telnet 127.0.0.1 2351      # master
telnet 127.0.0.1 2352      # AP 1; AP k is 2351 + k
```

`run-serial.sh pxe` boots over PXE instead; copy `OSSLAVEC.SYS` into `tdfsd`'s `sysdir` first. A sample server configuration is in `tdfsd.conf.example`.

- `max_ports` must be the number of APs + 1 (port 0 is reserved). APs without a port run without a console.
- On a real PC only the master has a serial console: there is no virtio-serial device, so the APs have no console.
- Keep the PAR files of a pair in step: they differ only in the sign-on text and in `COMTBL`, which keeps `COM1` for the console.
- Use a default `virtio-blk-pci` or an IDE disk. SeaBIOS cannot boot from a virtio disk with `disable-modern=on` on current QEMU, which gives legacy devices 1024-entry queues.

## Standalone FAT16 & Dual-Boot (SYSLINUX + FreeDOS)

TurboDOS 86 SMP can also boot directly from a local **FAT16** partition with no PXE server or `tdfsd` required, optionally sharing the same FAT16 partition with **FreeDOS** behind a **SYSLINUX** boot menu:

```bash
bash pcsmp/build.sh
bash pcsmp/mkfatimg.sh [output.img] [size_mb]
```

Host requirements: `syslinux`, `syslinux-common`, `mtools`, `dosfstools`, `sfdisk`.

### How it boots

1. **SYSLINUX** boots from the active FAT16 LBA (`0x0E`) partition and presents `SYSLINUX.CFG` (`menu.c32`):
   - **1. TurboDOS 86 SMP (Standalone FAT16)**: loads `TDOSBOOT.BIN` (Linux `bzImage` protocol 2.02 stub) with `INITRD OSSLAVEF.SYS`.
   - **2. FreeDOS 1.4**: chainloads `KERNEL.SYS` directly via `chain.c32 freedos=/KERNEL.SYS`.
   - **3. TurboDOS 86 SMP (Serial consoles)**: `TDOSBOOT.BIN` with `INITRD OSSLAVFC.SYS`. It is the default when the image is made with `CONSOLE=serial`.
2. **`TDOSBOOT.BIN`** (`pcsmp/tdosboot.asm`) relocates itself from `1000:0000` (SYSLINUX 6 setup load address) to `5000:0000`, enables Fast A20 and unreal mode, copies `OSSLAVEF.SYS` from `ramdisk_image` (`[0x0218]`, `ramdisk_size` `[0x021C]`) down to `0050:0000`, and jumps to `0050:0000`.
3. **`SMPMAIN.SYS`** counts the AP cores (`1..N`) and starts **`OSMASTFT.SYS`** (`OSMASTFT.GEN` / `OSMASTFT.PAR`) on the BSP:
   - `NMBCKT = 2`, `CKTAST = (0x0100),(CKTDRA)` (`CKTVIO` virtio-net -> `tdfsd`) and `(0x0200),(CKTDRB)` (`CKTSMPM` -> AP slaves), `DEFDID = (0x0200)` (no boot stall when standalone without virtio-net or `tdfsd`).
   - **Local drives first**: `A:`–`D:` map to BIOS disk FAT12/FAT16 partitions `0..3` (`0x10..0x13,(DSKDRA)`), so the shared FAT16 boot partition is `A:` on both the BSP and every AP slave. `E:`–`J:` map to `tdfsd` drives `A:`–`F:` (`0x80..0x85,(0x0101)`), `K:`–`N:` map to optional local RomWBW hd1k CP/M slices `0..3`, and `O:`–`P:` map to `tdfsd` drives `G:`–`H:`.
   - **Printing needs `tdfsd`**: printer and queue `A:` are those of `tdfsd`, and it can only print a spool file on one of its own drives. So the spool drive of the master and the APs is `F:` (`tdfsd`'s `B:`), `SPLDRV = 0x05`. Without `tdfsd`, `PRINT DRIVE=A FILE` keeps print output in files on the local `A:`.
   - Under FreeDOS (Entry 2), `C:` is the local FAT16 partition; running `TDFSD` loads `NE2000Q` + `TPCRDR` to mount `tdfsd` drives when an NE2000 NIC is attached.

4. The master starts the APs, and they load `OSSLAVES.SYS` from `A:`, the FAT16 partition. `mkfatimg.sh` puts `OSSLAVSF.SYS` of `build.sh` there under that name.

### Testing in QEMU

```bash
qemu-system-i386 -m 64 -smp 4 -drive file=work/pcsmp-fat.img,format=raw,if=ide -net none
```

## AP Discovery & Timer Calibration

1. `SMPMAIN.A` (`blobs.asm`) scans the **ACPI MADT** (falling back to the Intel MP table) for enabled Local APICs other than the BSP (`0xFEE00020`), up to **11 APs**.
2. It calibrates the Local APIC timer against the BIOS 18.2 Hz tick (`0040:006C`) and stores the 50 Hz initial count at `0x7000C` (read by APs via the `0xF000C` IPC alias after paging is enabled).
3. It copies the 16-bit trampoline to `0x6F000` (SIPI vector `0x6F`) and the 32-bit V86 monitor (`MON32`) to `0x100000`, sends directed `INIT`–`SIPI`–`SIPI` to each discovered AP, waits for `ap_count`, and starts `OSMASTRS.SYS` on the BSP. An AP only takes its slot in the IPC block then and halts.
4. `NITSMU.A` keeps the BIOS 18.2 Hz IRQ0 running (chaining to `OLD8`) because the PXE UNDI stack times its own operations via `0040:006C`.
5. `RTCPC.A`, called first by `HDWNIT` (`NITSMU.A`), sets the date and time of the master from the PC's battery clock, as the Implementor's Guide describes for clock drivers (chapter 5). The APs ask the master. The clock is read once and taken as it is, with no time zone. Without a clock, with a dead battery or an impossible date, the date stays "not set" until `DATE SET`.

### INIT code: one-time code outside the resident system

Code that runs only at cold start does not have to stay in the code segment. The 8086 TLINK has no `?INIT?` segment as the Z80 `GEN` has, but `LOC Extra#` does the same: in a system (link options `HB`) TLINK puts the extra segment right after the data segment, at `EndData`, where the dynamic workspace begins. The code is loaded there, runs once during `HDWNIT`, and the workspace takes the memory afterwards. `RTCPC.A` is the example: a stub in `Code#` makes a far call to segment `DS + EndData/16`, and the code there ends in `RETF`, reads its own data with a `CS` prefix and calls nothing in `Code#`. INIT code still counts for the 64 KB limit of the file (`SMPMAIN` moves that much).

## How an AP gets its system

At boot and after every reset an AP loads `OSSLAVES.SYS` from `A:` of the master, record by record over the rings. This is the standard TurboDOS slave download (8086 Implementor's Guide 5-11, 5-12), as `MCNCPS` and `DLC86` do it. `NETSVC` on the master serves the file without any change.

1. `CKTSMPM` reports the AP to TurboDOS as crashed, and `NETMGR` answers when its files are closed. At boot this happens at the first poll.
2. `CKTSMPM` clears the rings, copies the loader `DLCSMP` to `0010:0000` in the AP's memory, gives the AP its next session number and starts it.
3. `DLCSMP` asks for the file. `CKTSMPM` lets only two APs load at the same time.
4. `DLCSMP` checks the header (`SLVHDR.A`): the name, the version of the ring layout, which must be the one of the boot image (IPC `+4`), and the length. Only then it jumps to `0050:0000`.

To try a new `OSSLAVES.SYS`, copy it to `A:` and run `PCSRESET n`. No new boot image and no reboot is needed.

If the file cannot be loaded, the AP keeps trying every 5 seconds and starts by itself as soon as it can. There is no other copy of the file and no fallback. `PCSLIST` shows `LOAD` meanwhile, `PCSRESET` says that the system has not been loaded, and the master's console tells the reason in one line for all APs that wait, for example `AP 1 2 3 cannot load OSSLAVES.SYS: not found on A:, or A: is not ready. Trying again.` The line comes again when an AP or the reason changes, otherwise every 5 minutes, and `AP 1 2 3 loaded OSSLAVES.SYS.` ends it. The reasons are:

- `not found on A:, or A: is not ready`: the first record could not be read. With PXE this is also what an absent file server looks like.
- `the length of the file is wrong`: it is not the length in the header, for example because the file was still being copied or the file server went away.
- `the file is not for this version of the system`: another ring layout, a file from before this check, or some other file. Install the `OSSLAVES.SYS` of the same build as the boot image.
- `no answer from the file server`: a request has had no answer for 10 seconds. The AP does not ask twice, because the server still has the first request. If it stays like this, `PCSRESET` starts it again.

The watchdog leaves an AP alone that loads or waits: `DLCSMP` counts the heartbeat. If the loader itself dies, the AP is started again as after any other hang. A program that sends a request to an AP that is loading waits until its system runs.

Patch points in the master's `.PAR` file: `LODMAX` (2) APs load at the same time, 1 to 11; `LDAGN` (300) seconds until an unchanged line is repeated; `SSTCSB`, 11 bytes, one per AP, the last letter of the file name (`'S'` = `OSSLAVES.SYS`), so that an AP can run another system. `'D'` = `OSSLAVED.SYS` runs FreeDOS on the AP: see [freedos-ap/README.md](freedos-ap/README.md).

## Memory Map

| Physical Range | Purpose |
|---|---|
| `0x00500` – `0x637FF` | BSP TurboDOS (`MSTSMU.A`, `~396 KB`) |
| `0x63800` – `0x6EBFF` | `CONVC` off-screen console buffers (12 × 3,840 B) |
| `0x6F000` – `0x6FFFF` | AP real-mode trampoline (SIPI vector `0x6F`) |
| `0x70000` – `0x7FFFF` | Shared IPC block (`0x7000` on BSP, aliased to `0xF000` on each AP) |
| `0x80000` – `INT 12h` | Free / PXE UNDI stack |
| `0x100000` | `MON32` (32-bit V86 monitor) |
| `0x110000 + k*0x4000` | Per-AP page directory/tables, IDT, TSS |
| `0x140000` – `0x16FFFF` | Received Ethernet frames for a `.386` program: 128 slots of 1,536 bytes (length word `+0`, frame `+4`), written by `CKTANY`, read by `MON32` |
| `0x1E0000` – `0x1E1BFF` | `VSERSMP` buffers (serial consoles only) |
| `0x200000 + (k-1)*1MB` | AP `k` private 1 MB RAM (`k = 1..11`) |
| `0xD00000` – `0xDCFFFF` | `VSERSMP` virtqueues `0..25` (32 KB each, serial consoles only) |
| `0x1000000 + (k-1)*2MB` | AP `k` 32-bit Ring-3 TPA |

### Shared IPC Layout (`0x7000:xxxx` / `0xF000:xxxx`)

- `0x0000`–`0x001F`: header (`"TDOS"`, version `3`, `ap_count` `+6`, `ap_max` `+8`, LAPIC 50 Hz count `+0x0C`, spinlock `+0x10`, port that switches the power off `+0x14` (0 = not QEMU, see `PWRPC`), `reset_slot` `+0x1C`)
- `0x0020`: slot 0, the BSP: its APIC ID, then the wake-up vector at `+1` (0 until `CKTSMPM` is ready)
- `0x0020 + k*64`: `MON32` per-AP slot (APIC ID `+0`, wake-up pending `+2`, ticks `+0x0C`, HLTs `+0x10`, wake-ups received `+0x20` and sent `+0x24`, reset request `+0x28`, 16-bit session number `+0x2C`: 1 at the first start, one more before each restart, 0 only before the first one, `+0x2E` 1 while a `.386` program runs, `+0x2F` `0x80` + vector after a fatal error) and the heartbeat of `CKTSMP` and `DLCSMP` (`+0x30`), `+0x32` 1 while `DLCSMP` loads the system, `+0x33` why it does not get it (1 to 4, 0 = no error)
- `0x0340 + (k-1)*16`: `CKTSMP`/`CKTSMPM` status table (`state`, `node`, `com`, `ticks`, `ap_rx`, `ap_tx`, `bsp_tx`, `bsp_rx`)
- `0x0400 + (k-1)*0x1000`: SPSC packet rings (`RX` at `+0x000`, `TX` at `+0x800`)
- `0xC000 + (k-1)*0x0400`: `CONSMP` console rings, served by `CONVC` or `VSERSMP` (256-byte `IN` at `+0x000`, 256-byte `OUT` at `+0x200`)
- `0xEC00`–`0xFE3F`: Ethernet frames between `CKTANY` and a `.386` program (`INT 0x30` functions 242-244):
  - `0xEC00`: interface present `+0`, MAC address `+2`, owner AP `+8`, frames received `+9` and taken `+10`, frame to send `+11`, length to send `+16`, counts of frames received `+18`, dropped `+20` and sent `+22`
  - `0xEC40`–`0xF83F`: free
  - `0xF840`: 10-byte virtio header and the frame to send. The card reads it from here.
- `0xFE40 + k`: the AP whose `.386` program has claimed the console of AP `k`, 0 = none. Only `MON32` writes it (`INT 0x30` functions 245-247).
- `0xFE50 + k`: not 0 = `MON32` must keep off the console rings of AP `k`. Bit 0: `CONVC` or `VSERSMP` uses them. Bit 1: `CKTSMPM` is resetting the AP and has not cleared them yet.

### Implementation notes

- `STDMASTR` with `NETREQ` needs `MSGFMT`; without it the `T0` request reads address `0000:0000` and overwrites the BSP's interrupt vectors. Loading programs from another node needs `NETLOD`.
- With several server processes (`NMBSVC`), a circuit driver must set `TXMSG` only after it holds the `TXMX` semaphore ([tdfsd PR 10](https://github.com/TurboDOS/tdfsd/pull/10)).
- `CKTSMP`/`CKTSMPM` call `SIGNAL#` only while the `RXSPH` count is not positive, so the 8-bit semaphore count cannot wrap.
- A CPU that puts a message in a ring sends the other side a wake-up interrupt, so a halted CPU does not wait for its next clock tick:
  - **BSP to AP:** `CKTSMPM` sends vector `0x41` through the Local APIC. `MON32` ends the AP's `HLT` without reflecting a clock tick.
  - **AP to BSP:** V86 code cannot reach the Local APIC, so `CKTSMP` calls `INT 0x30` with `AX=0xC306` and `MON32` sends vector `0xF6`. `WAKISR` in `CKTSMPM` acknowledges it.
  - Each side also sets a flag, and the next idle returns at once if it is set. Without it, a wake-up that comes between the poll and the `HLT` would be lost. The masters therefore link `IDLSMU` instead of `IDLEPC`.
  - The console rings (`CONSMP`) send no wake-up: they are still polled at the clock tick.
- `CKTANY` uses the virtio-net card's PCI interrupt (`VIOISR`), taken from PCI register `3Ch`. Polled only, it moved one 128-byte record per 55 ms tick.
  - The line can be shared: an interrupt that is not ours goes to the old vector. After 200 of those in a row, and only if the BIOS did not use the line, `VIOISR` masks it and the driver goes on polled.
  - QEMU often puts `virtio-net` and `virtio-serial` on the same line. `VSERSMP` is polled and never reads its interrupt status, so it sets `avail.flags = 1` (no interrupts) on every queue. Another virtio driver on this machine must do the same or handle its interrupt.
  - A DATA frame that comes while the last one is still in `SLOT` stays in the receive ring instead of being dropped, which would cost tdfsd's resend time.
- One `.386` program can claim the virtio-net card for IPv4 and ARP frames ([functions 242-244](PROGRAMMERS_GUIDE_386.md#functions-242244-f2hf4h--ethernet-frames-tdos_net_ctl-tdos_net_recv-tdos_net_send)). Link frames keep their path, and while no program has the interface nothing changes.
  - `CKTANY` hands over frames for the card's address or broadcast only. It copies them to 128 slots above 1 MB as they come, instead of leaving them in the card's ring of 16, which also carries the link frames. When every slot is full it drops the frame, so a slow program never holds up `tdfsd` traffic.
  - The card does not interrupt for sent frames. While it has an IP frame, `IPTX` sets `WAKFLG`, so that the BSP keeps polling instead of halting.
  - `MON32` frees the interface when the program exits or faults, when its AP starts again after `PCSRESET`, and when the CLI returns to its prompt (`REL386`), which covers a program aborted with `^S` `^C`.
  - [`TCPIP.386`](../tools/tcpip386/README.md) uses it to answer ping, and is a Telnet server for the consoles of other APs and an FTP server for the files of all drives. `TCPIPS.386`, for a Pentium or later, is the same with an SSH server for the consoles and an SFTP server for the files.
  - PXE boot (`CKTUND`) and cards driven through UNDI have no interface yet.
- The program that has the network interface can also use the console of other APs ([functions 245-247](PROGRAMMERS_GUIDE_386.md#functions-245247-f5hf7h--console-of-another-ap-tdos_con_ctl-tdos_con_read-tdos_con_write)), which the Telnet server in `TCPIP.386` does.
  - A ring has one reader and one writer, so the change of hands has two steps: `MON32` enters the owner, and the console driver lets go at its next poll, when no other use of the rings is under way. Only then does `MON32` touch them. After a release the driver takes them back in the same way.
  - The machine's own console shows a line at each change. In between, keys typed there are lost.
  - A console goes back in every case in which the network interface does.
- **`PWRPC.A` switches the machine off or restarts it**: module `PCPOWER` of [T-function 41](../docs/manuals/8086-programmers-guide/IPG5-t-functions.md). [`TCPIP.386`](../tools/tcpip386/README.md#guest-agent) uses it when Proxmox asks for a shutdown.
  - It first writes the buffers of all local drives (T-function 26), then the lengths of open files on the FAT drives (`FATHLD` in `FATMGR`). It keeps `FATSEM` after that, so no FAT operation can be half done when the power goes.
  - `SMPMAIN` looks for the power port at boot (`FINDPW` in `blobs.asm`), so the master needs no ACPI code. It takes the PM1a control port from the `FACP` table, but only if the table has QEMU's name `BOCHS `. On a real PC the value to write is in AML code, so there power off is refused. The restart through the keyboard controller works there too.
- **`COM1` to `COM4` are the comm channels 0 to 3 of the master** (`COMPC.A`, the `COMDRV` of the Implementor's Guide, chapter 5). Programs use them with T-functions 34 to 40, on an AP with bit 7 of the channel number set, and `.386` programs with [function 248](PROGRAMMERS_GUIDE_386.md#function-248-f8h--comm-channels-tdos_comm-t-34-to-t-40).
  - No port is touched before the first call for its channel. That call looks for the UART and sets it to 9600 baud, 8N1, with RTS and DTR on.
  - Input goes to a buffer of 256 characters by interrupt. When it is full, the rest waits in the UART (and, in QEMU, on the host). A real sender that does not stop then loses characters.
  - If other software already has the IRQ of the port, the port is read only when a program calls. This is also so for `COM3` with a serial console on `COM1`.
  - Output waits 10 seconds at most, then the character is dropped, so that a device that takes nothing cannot hold a server process for good.
  - T-function 38 returns `0xFF` for a port that is not there, and bit 0 of T-function 40 says that T-function 36 would not wait. Both are additions of this driver.
  - With a serial console, `COM1` is not a comm channel. Patch points: `COMTBL` (13 bytes for each port, which begin with the address, the IRQ and the rate code) and `COMTMO` (time limit for output, in ticks of 55 ms).
- The APs' TSS I/O bitmap blocks every port: AP code may not use `IN`/`OUT`, and console and disk go through the shared IPC block.
- BIOS and UNDI calls can reset the BSP's 4 GB `ES` limit. Code that reaches above 1 MB must set it again each time (`FLAT` in `VSERSMP.A`).

## Utilities

- **`PCSLIST.CMD`** (runs on BSP or any AP): displays the live AP status table (`STATE`: `UP`, `LOAD` while it loads its system, `RESET`, `HUNG`, `DOWN`; `NODE`, `TICKS`, `AP_RX`, `AP_TX`, `BSP_TX`, `BSP_RX`).
- **`PCSRESET.CMD <1..11>`** (runs on BSP or any AP): restarts one AP, also one that hangs. The circuit driver `CKTSMPM` does the work: it stops the AP with `INIT`, reports it to TurboDOS as crashed, so that its files and locks are closed, then sets its current directories back to the root (`CLRCWD` in `FATMGR`, and an UNREACH frame to `tdfsd`, `NODGON` in the network driver), clears its rings and starts it with the loader, which gets `OSSLAVES.SYS` from `A:` again. `PCSRESET` waits for that too.
- **An AP that hangs** is stopped by `CKTSMPM` on its own and started again. TurboDOS closes its files, and the other APs keep working. The master's console shows one line with the reason, for example `AP 3 stopped: no sign of life. Starting it again.` The reasons are:
  - `it took no messages`: its receive ring was full for 1.5 seconds and it took nothing from it.
  - `no sign of life`: for 10 seconds its 50 Hz clock stood still (interrupts off), or TurboDOS on it no longer ran. A `.386` program that computes for a long time without a system call stops TurboDOS too. `MON32` marks such a program, and then only the clock counts.
  - `fatal error`: `MON32` met an exception it cannot handle. This one is seen within about a second.

  After three such restarts the AP stays stopped at the next hang. The line then ends in `PCSRESET 3 starts it again.`, and `PCSLIST` shows `HUNG` until you do so. `PCSRESET`, or 5 minutes without a hang, sets the count back. Things to know:
  - A program that loops with interrupts on, but still lets TurboDOS run, is not a hang for the watchdog. Use `PCSRESET`.
  - A healthy AP is restarted too if the host gives its virtual CPU no time for about 1.5 seconds while its ring is full, for example on a Proxmox host with too few free cores while the AP loads a file. The AP had to be stopped then: a message for it was dropped, and it would go on with wrong data. The same goes for 10 seconds without any CPU time. A pause of the whole VM or of the master does not cause this.
  - A program that sends a request to a stopped AP waits until that AP runs again.
  - Patch points for the watchdog in the master's `.PAR` file: `WDTIM` (10) seconds without a sign of life, 0 turns the watchdog off, and a hung AP then waits for `PCSRESET`; `WDMAX` (3) restarts in a row; `WDGOOD` (300) good seconds that set the count back.
  - Patch points in the master's `.PAR` file, in ticks of 1/18.2 s: `STLTIM` (27) is this limit and must stay below the 3 seconds after which `tdfsd` drops a message. `DRNTIM` (55) is how long a reset waits for requests of the AP that are still being served.
- **Long pauses**: use a `tdfsd` with TurboDOS/tdfsd PR 21 (`silence` in `tdfsd.conf`). When the whole VM or `tdfsd` stands still for more than about 3 seconds while an AP waits for `tdfsd` (a paused VM, a host with a busy disk), a program can report an error such as `Unable to read source file`; run it again. With an older `tdfsd` a program could also wait for ever or read the wrong data. What is still open is in tdfsd's `docs/link-protocol.md`, "Long pauses".
- **Message buffers of the master**: TurboDOS never gives them back to its free memory, so `MAXMBS` (40) limits them to 7.6 KB of the 24 KB (`OSMLEN`).
- **`TDFDISK.CMD`** (runs on BSP `Alt-F12` only): interactive MBR partitioning utility for BIOS drives `0x80`–`0x83`.
  - Directly manages CP/M partitions (`0x2E` RomWBW hd1k, `0xD8` CP/M-86, `0x52` CP/M-80, `0xDB` CP/M / CCP/M-86) in 2048-sector-aligned whole 8 MB slices (up to 16 slices per partition).
  - Also allows creating (`5) Hex`), retyping (`T`), and deleting (`D`) non-CP/M partitions with explicit warnings; `C)lear` (directory wipe with `0xE5`) is restricted to CP/M partitions. Refuses GPT (`0xEE`) disks.
- **`DATE.CMD`** replaces the one of TurboDOS 1.43, which shows 2026 as `<6` and stores a typed `26` as 1926. A two-digit year is 1978-1999 for `78`-`99` and 2000-2077 for `00`-`77`; four digits work too. Wrong input is asked for again.
- **`DIR.CMD`** is the C program in [`cmds/`](../cmds/README.md), and looks the same on all TurboDOS systems. Without Open Watcom, `build.sh` makes the older one from `DIR.A`.
  - The heading has the drive, the directory and the file system: `Directory of A:/DEMO      FAT`. Whether a drive is local or remote is missing here, because this system doesn't have the module `DRVTBL`. `MOUNT` doesn't work here for the same reason.
  - On FAT drives, and in user area 0 of `tdfsd` drives, directories are listed first, as `<DIR>`.
  - `DIR SUB`, `DIR SUB/*.TXT`, `DIR E:/JRL/SUB` and `DIR ..` list another directory. The current directory stays as it is. Use `/`: TurboDOS takes `\` as the end of the command here.
  - `;D` shows a line for each file, with its size in bytes and the date and time of the last change. Files on CP/M drives and in the user areas above 0 of `tdfsd` have no dates, so nothing is shown for them. `;L` prints, as before.
- **`VER.CMD`** shows the TurboDOS version, the CPU and the network node in one line: `TurboDOS 1.45 (80386, BDOS=0x0031, node=0x0201)`. The systems of the release 1.45 itself and older ones show 1.4, because their T-function 12 does not return the release. It runs on every 8086 TurboDOS, also on slaves of `tdfsd`.
- **`CD.CMD`, `MKDIR.CMD`, `RMDIR.CMD`** (run on BSP or any AP): change/display, create, or remove subdirectories on local FAT12/FAT16 drives (`A:`–`D:` / `O:`–`P:`) and `tdfsd` drives (`E:`–`J:` / `A:`–`J:`).
  - Uses TurboDOS T-function 41 module `"FATDIR  "` so each AP console and the BSP have independent current directories per drive.
  - Programs (`.CMD`, `.386`, `.EXE`) in the root of `A:` are found from any directory of `A:`, on FAT and `tdfsd` drives alike. Other files are not.
  - Paths take `/` or `\` (`CD \`, `CD E:\JRL\SUB`). TurboDOS separates commands with `\`, so `CMDINT38` treats it as part of the path for these three commands only, up to the next blank. To put another command after one of them, leave a blank before the separator: `CD DEMO \DIR`, `BATCH CD DEMO |DIR`, `AUTOLOAD CD DEMO |DIR`. After every other command `\` works as always.
  - `CD` in a user area other than 0 of a `tdfsd` drive says that directories belong to user 0.
- **Command prompt** (`CMDINT38`): it shows the user number only where that matters, and the current directory if it is not the root.

  | Drive | Prompt | Files |
  |---|---|---|
  | FAT | `A}`, `A\DEMO}` | all belong to user 0 |
  | CP/M | `0K}`, `5K}` | user areas 0 to 31, no directories |
  | `tdfsd` | `0E}`, `0E\SUB}`, `5E}` | user 0 has directories, users 1 to 31 have one area each |

  - The user number carries over when you change drives, but commands on a FAT drive run as user 0: after `5:` on `A:` the prompt is still `A}`, and `K:` then gives `5K}`. An explicit number is taken as typed: `5A:FILE` finds nothing, because FAT has no user 5.
  - Programs on a FAT drive are found from every user number (`5K}DIR` runs `A:DIR.CMD`). They run as user 5; a DOS `.EXE` runs as user 0.
  - All this is for privileged log-ons. Others, and a console after `LOGOFF`, stay in their user number also on FAT drives, and the prompt shows it.
  - `0:` changes only the user number, never the directory.
  - The drive's owner is asked at each prompt (T-function 41, module `FATDIR  `, `GETCWD`). If it does not answer, the next prompt appears without directory.
- **Command-line editing** (`FANLED`, in the place of the standard module `INPLN`, on the masters and the APs): works at the prompt and in every program that reads a line with C-function 10. It has the keys of S. Kluger's FANLED 1.40 (1985), and the cursor keys of the PC and of ANSI terminals (Telnet, serial):

  | Key | Does |
  |---|---|
  | `^R`, up | last command line, only while the line is empty |
  | `^B` `^F`, left, right | one character back or forward |
  | `^A` `^E`, Home, End | beginning or end of the line |
  | `^H`, Backspace, `^D`, Del | delete the character before or at the cursor |
  | `^K`, `^X`, `^U` | kill from the cursor to the end, from the beginning to the cursor, or the whole line |
  | `^Y` | insert what was killed last |
  | `^Q` | insert the next key as it is |

  - Return ends the line wherever the cursor is. Only one command line is kept, with all commands in it. Answers to programs and empty lines do not replace it.
  - `^X` used to erase the whole line. It still does when the cursor is at the end.
  - On `CONVC`, and on terminals whose backspace stops at the left edge, a line longer than the screen is wide can look wrong while you edit it. What runs is right.
  - The last line belongs to the AP, not to a user: after a Telnet session the next user of that AP can call it up.
  - Keys can be patched in the `.PAR` files, for example `FANRC = 0x17` (all symbols are in `FANLED.A`).
  - `MASTER` uses `^A` itself; use Home there.
  - `FANLED=STDSLAVE pcsmp/build.sh` leaves it out of the masters, which saves 424 bytes in each.
- **`TPC3.CMD [cmd [args]]`** (runs on BSP, any AP, or stock TurboDOS 86 1.43): clean-room MS-DOS 3.30 (`INT 21h`) emulator, `.COM`/`MZ` `.EXE` loader, and `COMMAND.COM`-like interactive shell (see [TPC3.md](TPC3.md) for architecture, commands, and gotchas).
  - Run a single DOS command/program and return to TurboDOS: `TPC3 PROG [args]`
  - Or launch without arguments for a `COMMAND.COM`-style `A:\>` prompt (`DIR [/W][/P]`, `TYPE`, `COPY`, `DEL`/`ERASE`, `REN`/`RENAME`, `CD`/`CHDIR`, `MD`/`MKDIR`, `RD`/`RMDIR`, `CLS`, `VER`, `VOL`, `DATE`, `TIME`, `MEM`, `ECHO`, `REM`, `PAUSE`, `SET`, `PATH`, `PROMPT`, `EXIT`, `HELP`/`?`, `<drv>:`, `<`/`>`/`>>` redirection, `.BAT` batch files with `@`/`%0`-`%9`/`GOTO`/`IF`, and `INT 21h AH=4Bh` EXEC).
  - Allocates a transient DOS arena with real MCBs (`48h`/`49h`/`4Ah`), uses `FATDIR` (`T-41`) and `TPCSUP` (`T-44`/`T-48`) when available, and gracefully degrades with a startup warning on stock TurboDOS 86 1.43 systems without `TPCSUP`/`FATMGR`.

## Batch Worker

One AP can run queued commands in the background while the other APs stay free. It is the standard TurboDOS batch processor: a FIFO holds the jobs, and the worker runs `DO` on it and sleeps while it is empty.

Set it up once, from any AP, on drive `A:`. This makes AP 3 the worker:

```text
0A}FIFO BATCH.DO                           ; answer D (disk), Y (suspend), 100 (records)
0A}AUTOLOAD DO BATCH                       ; writes AUTOLOAD.AUT
0A}RENAME AUTOLOAD.AUT WARMST03.AUT        ; 03 = the worker's AP number, 01..11
```

Restart AP 3 with `PCSRESET 3` on the BSP, or reboot. Then queue jobs from any AP:

```text
0A}BATCH TLINK86 -o hello.386 hello.o|HELLO
```

- `BATCH` takes several commands separated by `|` and starts them on your current drive and user number. It always writes to `A:BATCH.DO`.
- **The queue needs a drive with FIFO files:** a `tdfsd` drive (with [tdfsd PR 19](https://github.com/TurboDOS/tdfsd/pull/19)) or a CP/M slice (`K:`–`N:`). FAT partitions do not support them, and with an older tdfsd the `FIFO` command seems to work but the queue does not.
- When `A:` is a FAT partition, put the queue on a CP/M slice: `FIFO K:BATCH.DO` and `AUTOLOAD DO K:BATCH`. Queue with `SEND K:BATCH.DO command`, or with a copy of `BATCH` that writes to `K:`. The drive is the byte at `CS+6` (0 = `A:`, 10 = `K:`), byte 134 of the file. On Linux:

  ```bash
  cp BATCH.CMD KBATCH.CMD
  printf '\012' | dd of=KBATCH.CMD bs=1 seek=134 conv=notrunc
  ```
- Several APs can work on one queue: give each its own `WARMSTnn.AUT`. Each job goes to whichever worker is free.
- Each AP looks for its own warm-start autoload file, `WARMSTnn.AUT`, in place of `WARMSTRT.AUT` (`NITSMP.A`). To stop using an AP as a worker, delete the file and reset the AP.
- `FFOMGR.A` differs from the stock module in one place, marked `[pcsmp]`: a request that waits on a FIFO ends when its AP is stopped. With the stock module the request of the old session took the next job, which was lost, and each `PCSRESET` of a waiting worker kept a server process of the BSP until none was left after about 10.
- If a command fails or aborts the do-file, the autoload starts `DO` again and the worker goes on with the next job. If the queue file is missing, the worker repeats `Unable to activate DO file` until the file exists.
- Jobs run one at a time. A job sent with `SEND` runs on the worker's current drive and user, at first user 0 on `A:`. With `SEND`, name the drive in the job and send one command at a time: `SEND` does not convert `|`, although the User's Guide says so.
- A job that reads the keyboard takes its input from the queue, so it swallows the next jobs. Output appears only on the worker's console.
- `COMPAT = 0x80` in the `.PAR` files makes files open in permissive mode by default instead of exclusive (Programmer's Guide, "File Sharing"). Without it, nobody can open a queue on a CP/M slice while the worker is reading it. It applies to every program: several programs may read a file at once, and the first one that writes to it locks the others out of writing.
- Do-files skip NUL characters (`DOMGR.A` of the base system, since 1.44). `SEND` fills its records with NULs, and without the change only the first job ran.

`tests/batch_worker.py CMDDIR TDFSD [K|A]` checks this in QEMU, with the queue on `K:` or on tdfsd's `A:`.

## Load Test (`tests/smptest.py`)

Boots the serial-console build in QEMU with its own `tdfsd`, both on 127.0.0.1, and puts all APs to work at once: `STRES386` on the local FAT disk and on a `tdfsd` drive, then `COPY` between them with a comparison on the host. It prints a PASS or FAIL line per check, and its exit status is 0 only if all passed. It deletes its files after a pass and keeps the logs after a failure.

```bash
pcsmp/build.sh && make -C tools/tlink86 && pcsmp/tests/build.sh
CONSOLE=serial pcsmp/mkfatimg.sh work/pcsmp-serial.img 64
pcsmp/tests/smptest.py --boot fat --cpus 4 --tdfsd ../tdfsd/tdfsd
```

- `--boot pxe` tests the PXE build, with the same image as local disk `O:`. `--cpus` takes 3 to 12, `--tests` takes a list of `stress`, `copy`, `reset`, `dirs`, `special`, `serialno`, `bootid`, `many`, `pause`, `watch`, `load`, `frames`, `share`, `comm`, `ping`, `telnet`, `ftp` and `agent`.
- `--tests reset` restarts APs while they hold files, in the middle of file I/O and while they hang with a full receive ring, with the other APs at work: files and locks must be free afterwards, and the others must get answers all the time. `--tests many` does 60 resets in random states. `--tests dirs` restarts an AP that is in a subdirectory of the local FAT disk and of a `tdfsd` drive: it must start, in the root of both.
- `--tests special` opens the special files `$.DIR` and `$.DSK` on the CP/M drive with a request for their S1 byte, on the master and on AP 1. TurboDOS 1.43 needed patch 1.43-01 for that, which is in `FILMGR.A` now.
- `--tests serialno` calls T-function 12 on the master and on AP 1. Since 1.44 it returns 0 for the origin and the unit number.
- `--tests bootid` stops `tdfsd` for 8 seconds. The master says HELLO again with the same boot id, so `tdfsd` must not take it for a restarted machine and drop its open files.
- `--tests pause` takes the CPU time away from one AP, from the master, from all CPUs and pauses the whole machine, each while messages wait for the AP. Only an AP without CPU time for 5 seconds may be restarted, and none may go on with a message missing. Without KVM, QEMU sometimes stops all CPUs with the one that is held. The test notices that and does the case again. It stops threads of its own QEMU with `ptrace`.
- `--tests watch` checks the watchdog: programs of all three kinds that compute for 50 seconds must not get their AP restarted. `DEADAP.CMD` ends AP 2 in four ways (interrupts off, halted, TurboDOS stuck with interrupts on, fatal error): it must be back each time, stay stopped the fourth time, and AP 1 must get its answers meanwhile. At the end a pause of the machine for 30 seconds and of the master for 15 seconds must not restart an AP.
- `--tests load` checks how the APs get `OSSLAVES.SYS`: a new file after `PCSRESET`, no file, another version, no header, a wrong length, `tdfsd` stopped or killed and started again before and during the download, a lost answer, and a boot without the file. The AP must never start a wrong file, the watchdog must leave it alone, the master must say why in few lines, and the AP must start by itself when the file is there.
- `--tests frames` (FAT boot only) checks functions 242-244 with `NETECHO.386` on AP 1 and a second host on the VM's network, which the script plays itself (`netpeer.py`): round trips of 60 to 1514 bytes, bursts, the same while the other APs run the load, bad arguments, and that the interface is free after every way a program can end.
- `--tests share` (FAT boot only) checks functions 245-247 with `CONTAKE.386`: AP 1 uses the console of AP 2 for commands and a long `TYPE`, takes it and gives it back while AP 2 prints (no character may be lost), and AP 2 gets its console back after every way the program can end and after a reset of either AP.
- `--tests comm` checks the comm channels with a second serial port, whose other end is the script: the port stays as it was until a program uses it. Then `COMTEST.386` on AP 1 sends back every byte value, blocks up to 16 KB, the same while the other APs run the load, and after a host that disconnects or does not read. It checks rates, options and wrong arguments, the time limit for output, a reset, a waiting T-function 35, `COMIO.CMD` as a 16-bit program on the master and on an AP, and a machine without the port.
- `--tests ping` (FAT boot only) runs [`TCPIP.386`](../tools/tcpip386/README.md) on AP 1 with the address in its `TCPIP.CFG`, 192.168.0.36, on the VM's private network: ARP, 1000 pings of 56 bytes and 100 of 1400, wrong addresses and checksums, pings during the load on a `tdfsd` drive, and the load with `TCPIP.386` idle. Every ping must be answered.
- `--tests telnet` (FAT boot only, at least 4 CPUs) tests the Telnet server of `TCPIP.386` on AP 1, with normal clients through QEMU's user network and hand-made TCP connections from the script: the login (users and passwords, a missing, changed or unreachable file of users, the limits, whose a detached session is), options byte for byte, the menu, all byte values, long output on several sessions, reconnecting, clients that stop reading or vanish, malformed input, too many connections, the load on all other APs, resets, and the start at boot. Pings run all the time and must all be answered.
- `--tests ftp` (FAT boot only, at least 4 CPUs) tests the FTP server of `TCPIP.386` on AP 1 with `ftplib`, `curl` and `wget`, by hand and from the script's own host: logins, paths and wrong names, files of 0 bytes to 1 MB on a FAT, a `tdfsd` and a CP/M drive compared byte for byte, two users with Telnet and pings at the same time, aborts, clients that die, vanish or stop reading, a full disk, files that another AP has open, many connections, `tdfsd` stopped, the load on the other APs, and the end of `TCPIP` in the middle of an upload. This run keeps what the machine writes to its copy of the image, and `fsck.fat` checks the FAT drive at the end. It takes about 17 minutes and needs `fsck.fat` (dosfstools), `curl` and `wget`.
- `--tests random` (FAT boot only, at least 4 CPUs, alone) tests what [`TCPIPS.386`](../tools/tcpip386/README.md#tcpips386) has more than `TCPIP.386`: it starts the machine about 30 times, with several kinds of CPU, a new, missing, damaged and read-only seed file and host key, a full disk, the power failing in the middle of a write, and a disk that forgets. `ssh-keygen` checks the key, and wolfSSL's own tests run too. It needs `make -C tools/tcpip386 all test`, `ssh-keygen` and `mtools`, and takes about 8 minutes.
- `--tests ssh` (FAT boot only, at least 4 CPUs) tests the SSH server of `TCPIPS.386` with OpenSSH, and with `plink` and `dbclient` if they are there (or `PLINK` and `DBCLIENT` name them): logins, algorithms, what must be refused, the keys of the line editor, every byte value, long output, new keys, changing between SSH and Telnet, clients that vanish or stop reading, damaged input, too many connections, and where the private key is after the end.
- `--tests detach` (FAT boot only, at least 4 CPUs) tests `Ctrl-S D` in Telnet and SSH sessions of `TCPIPS.386`, with the same clients: at the prompt, while a program types, computes or is stopped by `Ctrl-S` already, and keys that are no `Ctrl-S D`. The AP must go on afterwards. Then the same with `ATTENTION` lines: wrong ones, `OFF`, another key than the APs have, and APs whose `OSSLAVES.SYS` has other keys.
- `--tests keys` (FAT boot only, at least 4 CPUs) tests logging on to that SSH server with a key, with the same clients (`plink` and `dbclient` need `puttygen` and `dropbearconvert` for it): the file of `AUTHKEYS` with right and wrong lines, keys of others, RSA keys, keys and passwords mixed, an agent of the script that has the public key and signs with rubbish, and the file changed, too long or gone. It takes less than a minute.
- `--tests exec` (FAT boot only, at least 4 CPUs) tests single commands over SSH (`EXEC`): output that looks like prompts and error messages, wrong commands, too many at once, clients that go away, programs that do not stop, and an AP that is reset under a command.
- `--tests sftp` (FAT boot only, at least 4 CPUs) tests the SFTP server of `TCPIPS.386` with OpenSSH's `sftp` and `scp`, `psftp` if it is there (or `PSFTP` names it), and requests made by the script: files of 0 bytes to 1 MB on a FAT, a `tdfsd` and a CP/M drive compared byte for byte, every kind of request with right and wrong input, file times with and without a time zone, uploads in the order in which WinSCP sends them (that was read in its source, WinSCP itself does not run here), with cancelling, resuming and lost connections, two users with FTP, Telnet, SSH and pings at the same time, clients that send too much ahead, take no answers or send garbage, a full disk, and the end of `TCPIPS` in the middle of an upload. It prints the speed next to that of FTP. `fsck.fat` checks the drive at the end. It takes about 15 minutes.
- `--tests ansible` (FAT boot only, at least 4 CPUs) runs the test of the [Ansible collection](../tools/ansible/ansible_collections/turbodos/tdos/README.md) against `TCPIPS.386`, on a FAT and a `tdfsd` drive. It needs `ansible-core` and `paramiko`; `ANSIBLE_PYTHON` names the Python that has them.
- `--tests agent` (FAT boot only, at least 4 CPUs, alone) tests the guest agent of `TCPIP.386` on `COM2`, with the script as Proxmox: the port stays untouched without an `AGENT` line, every command, wrong and long lines, hosts that go away or do not read, 1000 pings, and pings with FTP, Telnet and the load at once. Then `guest-shutdown` comes while AP 2 has a new file open and an upload runs: QEMU must end, `fsck.fat` must find nothing, and after the next start `POWER.386` checks the file. The same with a restart. The last machine has ACPI tables without QEMU's name (`MACHINE=,x-oem-id=REALPC` of `run-serial.sh`), as a real PC: the port must stay untouched there. It takes about 4 minutes.
- `--secure` runs `ping`, `telnet`, `ftp` and `agent` with `TCPIPS.386` instead of `TCPIP.386`.
- `pctest.py` checks the same change of hands on the PC screen (`CONVC`) through QEMU's monitor. It needs an image made without `CONSOLE=serial`: `pcsmp/mkfatimg.sh work/pcsmp-pc.img`.
- `fanledtest.py` checks the line editor on the master and on AP 1 (`fanledtest.py master` and `fanledtest.py ap` test one of them), at the prompt and with `READBUF.CMD`, which shows what C-function 10 returned and whether anything behind its buffer was overwritten. It takes the same image as `pctest.py`.
- `fdaptest.py` checks `CKTRDR` with FreeDOS on AP 2 and AP 3 of the live demo: files, the `NET` command of `tpcnet`, a restart of `tdfsd` during a copy, a lost server, record locks, TurboDOS functions and printing. See its header.
- `clocktest.py IMAGE` checks the date and time after a cold start, `DATE` and the dates of files on FAT, on the master and on AP 1, with the battery clock at four dates (2026, 29 February 2000, and just before midnight at the end of 1999 and 2028). Then it creates, copies, overwrites, renames and reads files and makes directories on a copy of the disk, and compares the dates in the FAT directory: only what was created or written to may have a new one. It also reads them with C-function 102. It needs `tests/build.sh` first, takes the same image as `pctest.py` and does not change it.
- `prompttest.py IMAGE TDFSD` checks the prompt, `CD`, `DIR` and the user areas on a FAT, a CP/M and a `tdfsd` drive, on the master and on AP 1. It takes the same image as `pctest.py`.
- `--base` and `--ether` pick the ports, so that several runs can go on at once. A port in use is an error.
- It needs `mcopy` (mtools), `gcc` with 32-bit support for `STRES386`, and the TurboDOS `COPY`, `DELETE` and `TYPE` commands (`--dist86` or `DIST86`).

## FAT12/FAT16 Filesystem Support (`FATMGR.A` + `TPCSUP.A`)

`FATMGR.A` hooks `FILMGR.A` and `TPCSUP.A` (`T-44..T-49`) on the BSP master so both local AP slaves and remote `TPCRDR` DOS clients can access FAT12/FAT16 MBR partitions (`O:` and `P:`):
- **User 0**: all FAT files belong to user `0` (searches with `?` match regardless of user; open/make/delete/rename require user `0`). `CMDINT38` runs commands as user `0` when the current drive is FAT. The check itself has to stay: without it `COPY 5A:X 0A:X` would delete `X`, because `COPY` sees two files where FAT has one.
- **Names** are 8.3; long names of Windows are not shown. Deleting, renaming or moving such a file, or removing such a directory, removes the long name from the disk as well; the new name is the short one only.
- **Attributes**: FAT Read-Only (`0x01`) ↔ `F1'`, Hidden|System (`0x06`) ↔ `F2'`, Archive (`0x20`) ↔ `F3'`.
- **Modified date and time**: the system date and time go into the directory entry, as in DOS (offsets `0x16` and `0x18`), when a file or directory is created and when a file that was written to is flushed or closed. Reading, renaming, moving and changing attributes keep the date. While the system date is not set, dates stay as they are. The creation-time field (`0x0E`) holds the serial number of the entry, not a time.
- **C-function 102** (`FILDAT.A`, called by the changed copy of `OSNTRY.A` here): the CP/M 3 function "Read File Date Stamps", on the master and the APs. `DS:DX` is an FCB with drive, name and type. `AL` = `0` or `0xFF` (no such file, or `?` in the name). FCB `+28..31` is the time of the last change: day number (word, 1 = 1 January 1978, as in C-functions 104 and 105), hour and minute in BCD. `+24..27`, the create stamp, and `+12`, the password mode, are always 0. The dates come from `BL=6` below, so FAT and `tdfsd` drives have them. Files on CP/M drives and in the user areas above 0 of `tdfsd` give a stamp of 0. TurboDOS 1.43 itself answers 0 to function 102 without doing anything, so a program that must run there, too, should fill `+24..31` with another value first.
- **128-byte CP/M records & byte-exact `TPCSUP`**: mapped directly to exact FAT byte sizes (`0x1A` `^Z` padded on partial final record reads; `T-44..T-49` `TOFFCN`/`TMFFCN`/`SFLFCN`/`RFLFCN` expose exact 32-bit byte lengths). Open-file handles store `0xFA71, WDIRCL, WDIRIX` in `FCB+16..21` so `FINDOF`/`REOPENF` stay consistent across `NMBSVC=11` server processes.
- **Native DOS/directory operations (`T-41` `"FATDIR  "`)**:
  - `BL=0`: `CHDIR` (per-node/console working directory cluster)
  - `BL=1`: `GETCWD` (ASCIIZ path). `FATMGR` returns `DH=0xFA`, `tdfsd` does not change `DH`: this is how `CMDINT38` and `CD` tell a FAT drive from a `tdfsd` drive
  - `BL=2`: probe FAT drive (`AL=0` if FAT12/FAT16)
  - `BL=3`: `MKDIR` (`DOMKD`)
  - `BL=4`: `RMDIR` (`DORMD`); refuses a directory that is the current directory of any node in `CWDTAB`, also of one that is idle
  - `BL=5`: `FINDFIRST`/`FINDNEXT` (`DOFIND`, stateless via `dir_cl` in `M_REC+22..23`)
  - `BL=6`: `GETATTR`/`SETATTR` (`DOATTR`, raw FAT attributes + DOS time/date/size)
  - `BL=7`: cross-directory `RENAME` (`DOMVRN`)

## Native 32-Bit `.386` Mode & CLI Dispatch (`MON32` + `LOD386` + `CMDINT38`)

> **Full reference:** See [PROGRAMMERS_GUIDE_386.md](PROGRAMMERS_GUIDE_386.md) for the complete 32-bit Programmer's Guide, `M386` binary format, `tlink86` build instructions, and full `INT 0x30` API reference (`0`–`244`).

Each PC SMP Application Processor (`Alt-F1..Alt-F11`) runs under `MON32`
(`pcsmp/mon32.asm`), which maps a private 2 MB Ring-3 TPA per AP at linear
`0x00400000..0x005FFFFF` (physical `0x01000000 + (k-1) * 0x00200000`),
backed by DPL=3 code/data GDT selectors `0x1B`/`0x23` and an `INT 0x30`
gate (`IRBM[0x30] = 1`, `IDT[0x30]` DPL=3).

- **Resident native execution (`LOD386.A` + `CMDINT38.A`):** Linked directly into `OSSLAVES.SYS` (and `CMDINT38.A` into `OSMASTRS.SYS`/`OSMASTFT.SYS`). Typing a command with no extension searches **`.386` -> `.CMD` -> `.EXE`** per drive on 386 APs, and **`.CMD` -> `.EXE`** on the BSP master / 16-bit nodes (where `CHK386#` resolves to `UndCode#` -> `0`, and explicit `.386` prints `386 execution not supported`). Matched `.EXE` files launch transparently via `TPC3.CMD`, while `.COM` stays unambiguous for Z80/`TZ80` nodes (or explicit `TPC3 <name>`).
- **16-bit MP/M & CDOS support (`MPMSUP`):** Linked into `OSSLAVES.SYS`, `OSMASTRS.SYS`, and `OSMASTFT.SYS` (`INT 0xE0` `134`–`142`, `153`, `159`–`161`).
- **Concurrent DOS 386 & TurboDOS-386 `INT 0x30` API (`tools/tlink86/tdos386.h`):** Both resident `LOD386.A` and transient `CPM386.CMD` (`pcsmp/CPM386.A`) implement standard CP/M & Concurrent DOS 386 BDOS calls (`0`–`40`, `42`/`43` `F_LOCK`/`F_UNLOCK`, `46` `DRV_SPACE`, `104`/`105` `T_SET`/`T_GET`, `108` `P_CODE`, `141` `P_DELAY`, `142` `P_DISPATCH`, `150` `P_CLI`, `163` `S_OSVER`, `221`, `228`) plus TurboDOS-386 extensions `230`–`241` (`TDOS_NODE_INFO`, `TDOS_ALLOC_INFO`, `TDOS_CHDIR`/`GETCWD`/`MKDIR`/`RMDIR`, `TPCSUP` byte-exact file lengths & byte-range locks, and `241` `TDOS_USER_FUNC` for network-routable `T-41` RPC across processors). `242`–`244` (Ethernet frames) are answered by `MON32` itself.
- **Hardware x87 FPU support:** `MON32` initializes and enables the hardware x87 FPU (`CR0.EM=0, TS=0, MP=1, NE=1`, `fninit`) per AP, allowing floating-point arithmetic in C, FASM, and Zig to run natively. The FPU state is reset at program start (and when a `.386` program ends, by `BDOS 0` or a fault) and kept across the program's other BDOS calls. x87 errors raised in 8086 code are cleared and ignored.
- **Hardware fault isolation:** CPU exceptions (`#DE`, `#UD`, `#GP`, `#PF`, etc.) are caught by `MON32`, reported with vector/EIP/Err/CR2, and unwound cleanly back to the AP's `0A}` prompt without affecting the BSP or other APs.
- **32-Bit Toolchains & Runtime SDKs:**
  - **[`tools/libc386/`](../tools/libc386/PROGRAMMERS_GUIDE.md)** — Freestanding C99 runtime (`crt0_386.o`, `libc386.a`, 14 8.3 headers).
  - **[`tools/fasm386/`](../tools/fasm386/PROGRAMMERS_GUIDE.md)** — Native self-hosting Flat Assembler (`FASM.386`, `format ELF`).
  - **[`tools/zig386/`](../tools/zig386/PROGRAMMERS_GUIDE.md)** — Zig 0.13/0.14 cross-compiling SDK (`tdos386.zig`, `zig build-obj` / `zig cc`).
  - **[`tools/tlink86/`](../tools/tlink86/README.md)** — Zero-libc linker supporting `.a` archives and dynamic ELF32 section tables.
- **Automated stress suite:** `pcsmp/tests/stress386.c` (`STRES386.386`, built via `pcsmp/tests/build.sh`) exercises 12 API/file suites (64 KB sequential, 16 KB scrambled random, 8 simultaneous open files, byte-exact lengths, nested FAT16 subdirs, `T-41` RPC, 512 KB Ring-3 TPA integrity, and 3-AP concurrent SMP contention).

```text
0A}tlink86 -m 256 -o hello.386 hello.o    ; runs TLINK86.386 natively on APs
0A}hello                                  ; runs HELLO.386 natively (no CPM386 prefix)
0A}tlink86.cmd cd.cmd                     ; explicit .cmd forces 16-bit binary
0A}edit readme.txt                        ; .EXE launches transparently via TPC3.CMD
0A}cpm386 hello                           ; transient loader still supported
```
