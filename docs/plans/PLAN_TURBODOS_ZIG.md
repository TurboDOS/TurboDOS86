# Plan: TurboDOS-Zig — Portable Multi-Architecture TurboDOS Kernel & Slave OS

> **Master Index:** Part of the [TurboDOS Evolution Roadmap](ROADMAP.md). This directory holds the only copy to edit; change it with a pull request.

**Repository:** [`TurboDOS/TurboDOS-Zig`](https://github.com/TurboDOS/TurboDOS-Zig) *(Phase 1 leaves `TurboDOS86`, `TurboDOS_Z80` and `tdfsd` untouched)*  
**Phase 1 Targets:** `qemu-system-riscv64 -machine virt` (RV64, primary) and `qemu-system-riscv32 -machine virt` (RV32, same codebase)  
**Also Running, for Comparison:** x86-64 PC in QEMU, as a diskless slave (John, 2026-12-30)  
**Later Targets (Same Portable Core):** `KER64`, the TurboDOS 2.0 kernel on x86-64, real RISC-V boards (StarFive VisionFive 2, Milk-V Mars, Milk-V Duo S, RP2350) and ARM64  
**Reference Sources:** `docs/manuals/8086-implementors-guide/` (`IIG1`, `IIG2`, `IIG4`, `IIG5`), `NETREQ.A`, `NETMGR.A`, `MSGFMT.A`, `DSPCHR.A`, [`PLAN_TURBODOS_1_5.md`](PLAN_TURBODOS_1_5.md), `docs/link-protocol.md` in tdfsd, `tools/libc386/`  
**Audience:** Human reviewers and AI coding agents  
**Status:** Reviewed and corrected 2026-12-30. Steps 1.1 to 1.6 are in the repository's `main` and pass their tests on RV64 and RV32 in QEMU; the x86-64 port passes the same checks. Next: step 1.7 and the user commands. Not tested on real hardware.

---

## 0. Decided by John (2026-12-30)

1. **One shared core.** The TurboDOS 2.0 kernel (`KER64`, Stage E of the roadmap) and this RISC-V kernel are the same portable code in the same repository. `KER64` is its x86-64 target, not a second kernel.
2. **A side project.** It may start now, beside Stages A to D, and holds nothing else up. No other plan waits for it.
3. **Zig 0.17.1**, pinned, for this repository. `tools/zig386` in TurboDOS86 stays on Zig 0.13 or 0.14: its `tdos386.zig` does not compile with 0.16.0 or 0.17.1.
4. **No internal commands.** `CMDINT` has none, as in the 8086 TurboDOS: every user command is a program on disk (`DIR.R64`, `DIR.R32`). The commands inside `cmdint.zig` from step 1.5 are temporary, see section 5. The commands stay as close to the original as possible until there is a working system. The exception is what FAT drives need, such as paths: that goes in from the start, so that no command is written twice.

---

## 1. Vision

`TurboDOS86` (about 51,000 lines of 8086 `TASM` source, plus about 37,000 in `pcsmp/`) is tied to 16-bit segments, BIOS/V86 and x86 hardware. RISC-V, and later the 64-bit kernel of TurboDOS 2.0, need a new implementation in a portable language.

**Why Zig, with a small amount of boot, trap and context-switch assembly per CPU:**
- **Most of TurboDOS does not depend on the CPU:** `OSNTRY`, `DSPCHR`, `NETMGR`, `NETREQ`, `MSGFMT`, the link protocol, `CONMGR`/`INPLN`, `CMDINT`, and later the file system, `NETSVC` and `SPOOLR`.
- **Cross-compilation:** one compiler builds `riscv64-freestanding`, `riscv32-freestanding`, `x86_64-freestanding` and `aarch64-freestanding` from the same `build.zig`, and compiles C as well.
- **Layouts checked at compile time:** see "Rules for Zig 0.17.1" below.
- **Size:** 18 to 45 KB for a slave kernel is a **goal**. Nothing has been measured; report the size in every pull request.

### Rules for Zig 0.17.1

Each was tried with small test programs on 2026-12-30.

| Subject | Rule |
|---|---|
| FCBs, frames and other structures with arrays | `extern struct` with a `comptime` size and offset check. A `packed struct` can't hold an array, and the compiler refuses it. Use `packed struct` only for bit fields in one integer, such as page table entries |
| 11-byte message header | `u16 align(1)` for `MSGDID`, `MSGSID` and `MSGOID`. Without it the structure is 14 bytes |
| RV64 kernel code model | `-mcmodel=medium` (`.code_model = .medium` in `build.zig`). With the default the link at `0x80200000` fails: address out of range |
| Kernel CPU features | Leave out floating point (`baseline_rv64-d-f`, `baseline_rv32-d-f`), so the kernel never changes a user program's floating point registers |
| C code | `@cImport` no longer exists. Compile the C file in the build and declare its functions as `extern fn`, or translate the header in the build |
| Build mode | `-OReleaseSafe` for the kernel, as the roadmap says, with a panic handler that prints and stops |

Get the compiler with a `fetch-zig.sh` that checks the archive's checksum, or from PyPI (`ziglang==0.17.1`).

---

## 2. Architecture

CPU code, board wiring and TurboDOS logic stay strictly apart, so a new CPU or board never touches `src/kernel/`:

```text
TurboDOS-Zig/
├── AGENTS.md                        # The common TurboDOS rules, as in the other repositories
├── build.zig                        # -Dgen=sys/RV64SLV.GEN (parses .GEN + .PAR)
├── fetch-zig.sh                     # Zig 0.17.1
├── sys/                             # .GEN + .PAR per system: RV64SLV, RV32SLV
├── src/
│   ├── hal.zig                      # Compile-time HAL contract
│   ├── kernel/                      # CPU- and board-independent TurboDOS core
│   │   ├── main.zig                 # SYSNIT, sign-on, creates the first processes
│   │   ├── sysgen_par.zig           # .PAR parser + .tdos_par binary config
│   │   ├── dspchr.zig               # Processes, semaphores, delays, poll routines, message nodes
│   │   ├── memmgr.zig               # Kernel memory: message buffers, process areas, stacks
│   │   ├── osntry.zig               # C- and T-function decoder
│   │   ├── vfs.zig                  # Drive table (A:..P:), FCB calls
│   │   ├── fs/tdfsd_fs.zig          # Remote drives, through netreq.zig
│   │   ├── link_v3.zig              # tdfsd link protocol, version 3
│   │   ├── netmgr.zig               # Circuit receive process, reply mailboxes, crash handling
│   │   ├── msgfmt.zig               # CP1FMT & TDXFMT tables (from MSGFMT.A)
│   │   ├── netreq.zig               # PRCREQ / PRCREP / GETREP, server list (from NETREQ.A)
│   │   ├── conmgr.zig               # Console I/O, attention key, INPLN line editor
│   │   ├── cmdint.zig               # 0A} command interpreter
│   │   └── elf_load.zig             # Static ELF64 / ELF32 program loader
│   ├── drivers/                     # uart16550, dtb, virtio_net (Phase 2: virtio_blk)
│   ├── arch/
│   │   ├── riscv/                   # asm.h, boot.S, trap.S, switch.S, csr, plic,
│   │   │                            # mmu_sv39, mmu_sv32 (later mmu_flat for MCUs)
│   │   ├── x86_64/                  # PC slave, for comparison. Later: KER64
│   │   └── aarch64/                 # Later
│   ├── platform/                    # Memory map, linker script and wiring per board
│   │   ├── qemu_riscv_virt/         # Kernel at 0x80200000 (RV64) / 0x80400000 (RV32)
│   │   └── pc/                      # x86-64 PC in QEMU
│   └── user/
│       ├── libtdos/                 # User library (Zig and C), crt0, setjmp, libc files
│       └── cmd/                     # User commands: DIR, COPY, DELETE ...
└── tests/run_qemu.sh                # Tests RV64 & RV32 against a private tdfsd
```

### Process Model (`dspchr.zig`)

TurboDOS is a set of processes on a dispatcher (IIG1 "Process Level", IIG4 "Task Dispatching"). `DSPCHR` is in every standard slave, so this kernel has it from the start; adding it later would mean rewriting `NETREQ`, `CONMGR` and the system call path.

| Primitive | As in TurboDOS |
|---|---|
| `createProcess(entry, arg)` | `CRPROC#`: a process area and a kernel stack of its own |
| `Semaphore.wait()` / `.signal()` | `WAIT#` / `SIGNAL#`: counting, first come first served. `signal` may be called from an interrupt |
| `delay(ticks)` | `DELAY#`. 0 gives up the processor once |
| `linkPoll()` / `unlinkPoll()` | `LNKPOL#` / `UNLINK#`: routines that run at every dispatch, for devices without interrupts |
| `MessageNode.send()` / `.receive()` | `SNDMSG#` / `RCVMSG#` |

Rules:

- **Processes in Phase 1:** the local user, the circuit receiver (`NETMGR`) and an idle process that executes `wfi`. `NETSVC` server processes, remote consoles (`ATTACH`), de-spooling and `FLUSHR` come later on the same primitives.
- **The kernel is not preempted.** A process changes only in `wait` and `delay`. The 50 Hz tick may switch away from a program in user mode, never from kernel code. This keeps the kernel's lists safe without locks on one CPU. Interrupts are off while a semaphore or a list is changed.
  This differs from `DSPCHR`, where `ISRXIT#` can also switch inside the kernel unless `DISDSP#` forbids it; it is chosen for simplicity, so long kernel work must call `delay(0)` now and then.
- **Drivers wait with `wait` or `delay`, never in a loop** (IIG4).
- **One user address space.** Only the local user process has one. Kernel processes run on the kernel's own mappings and never touch user memory.
- **The link lives while a program computes.** The receiver process answers `PING`, sends ACKs and runs the timers from the tick. Otherwise tdfsd drops the machine's open files and locks after 120 seconds, or after about 8 seconds if other machines send it requests.
- **Interrupts:** the supervisor timer (through OpenSBI), and external interrupts through the PLIC for the UART and virtio.
- **More than one CPU is Phase 2.** Keep the state of the dispatcher in one structure, so that it can become one per CPU with locks around the shared lists.

### Compile-Time HAL Contract (`src/hal.zig`)

| Primitive | Purpose |
|---|---|
| `hal.arch_ext` | Program extension: `".R64"`, `".R32"`, `".X64"`, `".A64"` |
| `hal.consoleWrite` / `hal.consoleTryRead` | Non-blocking console I/O (`CONDRV`) |
| `hal.linkSend(frame)` / `hal.linkTryReceive(buf)` | Whole frames to and from `tdfsd` (`CKTDRV`) |
| `hal.setInterruptHandler(source, fn)` | Console, link and later disk interrupts; the handler signals a semaphore |
| `hal.disableInterrupts()` / `hal.restoreInterrupts(state)` | Short critical sections |
| `hal.contextInit(stack, entry, arg)` / `hal.contextSwitch(from, to)` | Kernel stacks of the processes |
| `hal.ticks50Hz()` / `hal.waitInterrupt()` | 20 ms tick counter, low-power idle |
| `hal.mmuCreateUser(tpa_size)` / `hal.mmuDestroyUser()` | User address space |
| `hal.copyFromUser` / `hal.copyToUser` | The only way to reach user memory: check the range, then copy |
| `hal.enterUser(entry, sp)` | Run a program; returns its exit code, the fault, or "aborted" (section 4.7) |

**Hard rule:** no file under `src/kernel/` contains inline assembly, CSR/MSR access, MMIO addresses or a test for a board name.

---

## 3. Decisions Made in This Plan

John can change any of these; they follow from the review.

1. **First link: virtio-net**, one interface, Ethernet frames of type `0x88B5` as in `CKTVIO`. The serial link is optional and later: QEMU `virt` has one UART, and a `pci-serial` card there comes up with no address and switched off, so it would need a PCI driver first.
2. **virtio-mmio version 2.** QEMU offers version 1 by default. Pass `-global virtio-mmio.force-legacy=false`. The driver checks the version register and stops with a message if it is not 2.
3. **Programs are static ELF files** named `.R64` and `.R32`. No new linker is needed.
4. **Nodes are assigned by `tdfsd`** (ASSIGN flag in `HELLO`), as with the 8086 slaves: `CKTAST = (0x0100),(CKTDRA)`, and the driver stores the node it gets. A fixed node belongs in a `peer` line of `tdfsd.conf`. Never claim a node in `0x0120-0x01FE` in a `.PAR`: `tdfsd` hands those out.
5. **User area:** 16 MB on RV64, 8 MB on RV32, set by `TPAMB`.

---

## 4. Phase 1 Technical Specification

### 4.1 Virtual Address Space

The user part is the same as `.X64` in TurboDOS 1.5:

| Virtual Address Range | Mapping | Purpose |
|---|---|---|
| `0x0000_0000` – `0x0000_0FFF` | Unmapped | Catches NULL pointers |
| `0x0000_1000` – `0x0000_1FFF` | User R/W | **Base Page** in the first 256 bytes: `+0x5C` `FCB1`, `+0x6C` `FCB2`, `+0x80` `TAIL_LEN`, `+0x81` `TAIL` |
| `0x0040_0000` – `0x0040_0000 + TPA - 1` | User R/W/X | Program, heap, and the stack at the top (`SP % 16 == 0`) |
| `0x0C00_0000`, `0x1000_0000` … | Supervisor | Devices of QEMU `virt`: PLIC, then UART0 and virtio-mmio (`0x1000_1000` – `0x1000_8FFF`) |
| `0x8000_0000`+ | Supervisor | RAM: OpenSBI, then the kernel at `0x8020_0000` (RV64) or `0x8040_0000` (RV32) |

The devices lie below 2 GB, inside the range a program could grow into. With this identity mapping the user area must end below `0x0C00_0000`, so `TPAMB` may be at most 188; `build.zig` refuses more. A later board or a larger area needs the devices mapped high.

The first 2 MB (`Sv39`) or 4 MB (`Sv32`) slot holds both the unmapped NULL guard page at `0x0000_0000` and the user Base Page at `0x0000_1000`, so it must use a leaf 4 KB page table (never a single megapage). The user TPA from `0x0040_0000` upward may use 4 KB pages or megapages.

RAM size and the device tree's own place come from the device tree. Keep the kernel's memory manager away from both OpenSBI and the device tree.

User programs at `0x0040_0000` link with the default code model on RV32 and RV64. `arch/riscv` starts a new program in this order:

1. Build the page tables, then execute `sfence.vma`, before the kernel copies anything into the program's area through them.
2. Load the program, then execute `fence.i`, so that the CPU does not run old instructions from its cache. QEMU hides a missing `fence.i`; real chips may not.
3. Set `sstatus.FS` to Initial, then clear `f0`–`f31` and `fcsr`. With `FS` off these instructions trap.
4. Enter user mode with `sret`.

When a program ends, unmap its area, execute `sfence.vma`, and only then give its memory back.

**Floating point.** User programs use hardware floating point from the start (F and D; ABI `lp64d` on RV64, `ilp32d` on RV32). Objects built with and without it do not link together, so a later change would mean building every program and library again. A chip without an FPU, such as the RP2350, needs its own build of the programs.

- The kernel is built without F and D, so the assembler refuses the instructions of step 3 in kernel code. Put only that routine between `.option push`, `.option arch, +d` and `.option pop`.
- Phase 1 has one user process and the kernel does not touch these registers, so a context switch need not save them. A second user process will need that.

### 4.2 System Call ABI (`ECALL`)

| Register | Role |
|---|---|
| `a7` | Function number, as `INT 0x30` in `.386` programs |
| `a0` | Argument: a value or a user pointer |
| `a1`, `a2` | More arguments, for functions from 250 |
| `a0` (out) | Result, with the `.386` conventions |
| Preserved | All registers except `a0` |

Numbers (the authority is [ROADMAP.md](ROADMAP.md) 3.3):

| Range | Use here |
|---|---|
| `0..229` | C-functions with their Digital Research numbers, including those above 49 (`104`, `105`, `108`, `141`, `142`, `150`, `163` …) |
| `230..241` | TurboDOS functions, as in `.386` |
| `242..248` | Ethernet frames, console sharing and comm channels of PC SMP. Not here: return `0xFFFF` |
| `250..255` | As planned for 1.5. Not in Phase 1 |
| `256..261` | `VFS_OPEN`, `VFS_READ`, `VFS_WRITE`, `VFS_SEEK`, `VFS_CLOSE`, `VFS_READDIR`/`STAT`. Reserved; Phase 2 |

Pointer fields inside parameter structures (`fcb_ptr`, `buf_ptr`) are `usize` / `uintptr_t` here. On RV64 this moves the fields behind them, so the structures are defined anew and not shared with `.386`.

### 4.3 Drives (`vfs.zig`)

`vfs.zig` sits between `osntry.zig` and the file systems, with a table of drives `A:` to `P:` filled from `DSKAST`: bit 7 set is a remote drive at the given node, bit 7 clear a local drive, `0xFF` no drive.

Phase 1 has only remote drives and only the FCB calls, with 8.3 names, exact file lengths (`236..239`) and directories (`232..235`), which `tdfsd` serves today.

**The `VFS_*` calls on a `tdfsd` drive**: since January 2027 `tdfsd` has the module `LONGNAME` for T-function 41, with normal 128-byte records (tdfsd `docs/link-protocol.md`). On an older `tdfsd` these calls return "not supported" (`-ENOTSUP`). They never shorten a name silently. Large transfers still wait for `FT_MSG2`, whose rules for ACK and retry are open.

OpenZFS in the kernel is out of scope. Put `tdfsd`'s directory on a ZFS dataset instead.

### 4.4 Network

**Link protocol (`link_v3.zig`)**, after `docs/link-protocol.md` in tdfsd, section "Ethernet":
- Frame: destination, source, `88 B5`, length (2 bytes, little endian), type, seq, payload, padded to 60 bytes. No byte stuffing and no CRC; those belong to the serial link.
- Types: `DATA` 1, `ACK` 2, `HELLO` 3, `PING` 4, `PONG` 5, `UNREACH` 6.
- One `DATA` frame at a time, sent again every 500 ms. After 6 sends without an ACK, report the peer as crashed. ACKs may travel in the seq byte of `DATA` (bits 5 to 7).
- Broadcast `HELLO` until tdfsd answers, then use its address. Ignore broadcasts from others.
- Take the node from tdfsd's `HELLO` before the first request goes out.
- A new boot id at every start. A changed boot id from tdfsd ends all waiting requests.

**Circuit receiver (`netmgr.zig`):** one process takes every message and gives replies to the process that waits for them. A crash report ends the waits for that node. A request from another machine is sent back as `NETMGR`'s `NOSVC` does: as a reply, continuation bit clear, `AL = 0xFF`. This holds until `NETSVC` exists.

**Messages (`netreq.zig`, `msgfmt.zig`)**, at most 184 bytes:

| Part | Bytes | Content |
|---|---:|---|
| Header | 11 | `MSGLEN`, `MSGDID`, `MSGPID`, `MSGSID`, `MSGOID`, `MSGOPR`, `MSGLVL`, `MSGFCD` |
| Registers | 8 | `AL`, `CL`, `CH`, `DL`, `DH`, `BL`, `BH`, user number and flags |
| FCB, optional | **37** | drive byte, 35 FCB bytes, compatibility flags |
| Record, optional | 128 | after the FCB part, or after the registers if there is none |

- The tables are `CP1FMT` (60 bytes) and `TDXFMT` (50 bytes) from `MSGFMT.A`.
- `MSGFCD` bit 0 marks the first message to a server, bit 1 the last one (T-function 0). The kernel keeps a list of the servers a process has contacted, as `NOTESV` does.
- Special replies, as in `GETREP`: 11 bytes is an abort, which ends the function. 20 bytes is a disk error report: ask the operator, send the answer back in a 12-byte reply, and wait again.
- A reply gives back 35 FCB bytes. The drive byte of the program's FCB stays as it was.

### 4.5 `.GEN` / `.PAR` System Generation

As in IIG2 and `pcsmp/OSSLAVES.{GEN,PAR}`:

- **`.GEN`** lists the modules. `build.zig` turns the names into build options, and modules that are not listed are not in the kernel. Phase 1 names: `ARCH_RV64`/`ARCH_RV32`, `PLAT_QEMU_VIRT`, `STDSLAVE`, `CONUART`, `CKTVIO`. An unknown name, or one that is planned but not built (`NETSVC`, `VFS_FAT32`), is an error.
- **`.PAR`** uses the usual syntax. Phase 1 names: `AUTUSR`, `COMPAT`, `SRHDRV`, `ATNCHR`, `DEFDID`, `NMBCKT`, `CKTAST`, `DSKAST`, `PTRAST`, `QUEAST`, plus `TPAMB`. An unknown name is an error. In `CKTAST`, the generic circuit-driver symbol `CKTDRA` (as in IIG2) binds to whichever circuit-A driver was selected in `.GEN` (e.g., `CKTVIO`).
- The settings go into an ELF section `.tdos_par` with a magic number and a version, in memory as well as in the file.
- `zig build par -- tdos-rv64.elf node2.par -o tdos-rv64-n2.elf` changes that section in a finished kernel, without a rebuild.

### 4.6 QEMU

```sh
# RV64. PORT is the udp port of the tdfsd that the test started.
qemu-system-riscv64 -machine virt -m 128 -nographic \
  -global virtio-mmio.force-legacy=false \
  -kernel zig-out/bin/tdos-rv64.elf \
  -netdev dgram,id=n0,local.type=inet,local.host=127.0.0.1,local.port=$LOCAL,remote.type=inet,remote.host=127.0.0.1,remote.port=$PORT \
  -device virtio-net-device,netdev=n0,mac=52:54:00:00:04:01

# RV32: qemu-system-riscv32, tdos-rv32.elf, mac=52:54:00:00:04:02
```

Debian and Ubuntu do not install the RV32 firmware where QEMU looks for it. If QEMU reports "Unable to find the RISC-V BIOS", install `opensbi` and add `-bios /usr/lib/riscv32-linux-gnu/opensbi/generic/fw_dynamic.bin`.

### 4.7 Program End and Abort

Every way out of a program (exit, fault, abort) goes through one path, as `WARMST` in `LCLUSR.A`.

**Where attention is checked:** as in `CONMGR.A`, at the start of every system call and while a program waits for console input. New here: also when the tick interrupts a program in user mode, so that an endless loop can be ended. All three run on the local user process's own kernel stack. Never check it while a network request waits for its reply, so that an abort leaves no request behind. That includes the operator's question about a server's disk error: its answer (retry, ignore or abort) goes back to the server first.

**On attention and `Ctrl-C`** (or an abort answer to a disk error):

1. Unwind the kernel stack to the entry of the system call or trap, as `ERRXIT` in `OSNTRY.A` does.
2. Cancel the do-file and the rest of the command line (`CLRCDC`), and `enterUser` returns "aborted".

In TurboDOS a program can catch the abort with T-function 8 (Set Abort Address). No system call number for it exists yet, in `.386` programs either, so Phase 1 programs can't. Keep a place for it between the two steps; a number is added to the table in the roadmap first.

**After every program end**, `cmdint.zig`:

1. Ends the program's print job (T-function 28).
2. Runs T-function 0. It sends the "last message of session" to every server the program used (`RSTFCN` in `NETREQ.A`), which closes its files and releases its locks. Freeing memory alone would leave them open in tdfsd.
3. Calls `mmuDestroyUser` and shows the prompt.

---

## 5. Phase 1: a Diskless RISC-V Slave

One branch and pull request per step, tested on RV64 and RV32.

**Tests never use the lab.** `tests/run_qemu.sh` starts its own `tdfsd` with temporary directories and free ports, as `tests/qemu_gate.py` in tdfsd does. The lab comes last, in step 1.7, by John's hand or with his yes.

| Step | Scope | Must pass on RV64 and RV32 |
|---|---|---|
| **1.1 Boot** | `build.zig`, `fetch-zig.sh`, `AGENTS.md`, `sys/*`, `sysgen_par.zig`, `hal.zig`, `arch/riscv` (boot, traps, CSRs, PLIC), UART, device tree | Boots under OpenSBI, reads `.tdos_par`, finds RAM and UART in the device tree, prints the sign-on, echoes typed characters by interrupt, counts 50 ticks a second. An unknown `.PAR` name stops the build |
| **1.2 Dispatcher** | `dspchr.zig`, `memmgr.zig`, `switch.S` | A test build runs several processes: semaphores wake in order, `delay` is right within one tick, a message passes between two processes, a poll routine signals once, and an idle machine sits in `wfi`. No stack overrun after 100,000 switches |
| **1.3 Link** | `virtio_net.zig`, `link_v3.zig` | `HELLO` and node from tdfsd; the link stays up for 5 minutes; it recovers after tdfsd restarts and after lost frames |
| **1.4 Network requests** | `netmgr.zig`, `msgfmt.zig`, `netreq.zig` | Lists the files of the test `A:` with search first and next. Message bytes for open, read, write and search equal a trace of a real 8086 slave (`tdfsd -t`), apart from addresses. A request from another node gets the `NOSVC` answer |
| **1.5 Command interpreter** | `vfs.zig`, `tdfsd_fs.zig`, `conmgr.zig`, `cmdint.zig`, `osntry.zig` | `0A}` prompt; `DIR`, `TYPE`, `DATE`, `DRIVE`, `USER`, `DELETE`, `RENAME`, `CD`, `MKDIR`, `RMDIR` (temporary, inside `cmdint.zig`); attention key and `Ctrl-C` |
| **1.6 Programs** | `mmu_sv39.zig`, `mmu_sv32.zig`, `elf_load.zig`, `ECALL` | `HELLO.R64` / `HELLO.R32` run from `A:` and return to `0A}`; a program that calculates with `double` prints the right result, and the next one starts with cleared floating point registers. A NULL access prints `scause`, `sepc` and `stval` and returns to `0A}`. A program in an endless loop keeps the link up for 3 minutes, and attention and `Ctrl-C` end it. They also end a program that waits for a key, and one that has a file open: afterwards tdfsd has no open file or lock of it left. Bad pointers in system calls are refused |
| **1.7 Library and stress test** | `user/libtdos/`, `stresrv.c`, `par` tool | `STRESRV` passes: arguments, create, write, read, seek, delete, `malloc`, T-function 41, fault recovery. A changed `.PAR` works without a rebuild. Then, with John's yes, optional lab machines `rv64-1` and `rv32-1`, started by hand, consoles on 2371 and 2372 |

**Stop for a review by John after step 1.6**, when the first program runs.

### User Commands

The commands inside `cmdint.zig` were a start, because `.CMD` files can't run on RISC-V and step 1.5 came before the program loader. They go away (section 0, point 4):

- **Each command becomes a program** built from one source for every CPU, on top of `user/libtdos/` (step 1.7). The details are in `docs/TURBODOS_ZIG_COMMANDS.md` of the TurboDOS-Zig repository, proposed in [its pull request 12](https://github.com/TurboDOS/TurboDOS-Zig/pull/12).
- **The User's Guide, chapter 5, decides** names, arguments, options, prompts and messages. Leave out options and features it doesn't have until the system works.
- **FAT handling is in the first version of each command:** paths in every command that takes a file name, and subdirectories, as `DIR` of 1.45 has them (`pcsmp/DIR.A`). Put it in `libtdos` once.
- **`/` is the only path separator** (John, 2026-12-30), as in Unix: in what the user types, and in what the prompt (`A/LETTERS}`) and the commands show. `\` always separates commands, as in release 1.43, so `CMDINT` needs no exception for `CD`, `MKDIR` and `RMDIR`. This holds for TurboDOS-Zig only; the 8086 and Z80 versions stay as they are for now.
  - The FATDIR functions of `FATMGR` and tdfsd accept `/`. Function 1 returns the current directory with `\`: change it to `/` before showing it.
  - Different from 1.45: type `CD /` and `CD /LETTERS`, not `CD \` and `CD \LETTERS`.
  - `CMDINT` of 1.43 allows `/` in a file name. The Zig commands can't name such a file on a CP/M disk.
- **`cmdint.zig` keeps what `CMDINT` does:** the prompt, a bare drive or user number (`B:`, `3:`), the command separator, finding the program on the current drive and then on `SRHDRV`, the Base Page, and the end of a program (section 4.7).
- **Remove a command from `cmdint.zig` only when its program has passed the same tests** on every CPU. Without its programs on `A:`, or without tdfsd, a slave then has no commands, like any diskless TurboDOS slave.

---

## 6. After Phase 1 (Context Only)

**Phase 2: local disks, services and real boards**
- Local disks, one pull request each: (a) `virtio_blk.zig`; (b) FAT32, reading; (c) file sharing and record locks (`FILLOK`), designed **before** writing; (d) FAT32, writing, checked with `fsck.fat`; (e) long names and the `VFS_*` calls; (f) `TURBODOS.PAR` on the boot disk. exFAT after that, if files over 4 GB are needed.
- `NETSVC` and `USRSUP` for incoming T-function 41 calls, then `ATTACH`.
- Several CPUs (`SBI HSM`, IPIs).
- `TCC.R64` from `TurboDOS/tinycc`, which has a RISC-V 64 code generator.
- Boards. Each needs its own `platform/` with link address, UART settings and network driver:

| Board | What differs from QEMU `virt` |
|---|---|
| VisionFive 2, Mars | RAM and OpenSBI at `0x40000000`, next stage at `0x40200000`. The SPL and U-Boot stages have raw partitions of their own; only the kernel is on FAT32 ([U-Boot documentation](https://concept-docs.readthedocs.io/en/stable/board/starfive/visionfive2.html)) |
| Milk-V Duo S | T-Head C906. Its page table entries have extra bits for memory types, which device pages need, and software must handle the accessed and dirty bits ([report from the original Duo](https://community.milkv.io/t/sv39-virtual-memory-translation-on-milk-v-duo/3490)). `mmu_sv39.zig` needs a hook per chip |
| RP2350 | No MMU: `mmu_flat.zig` and PMP |

Check both rows on the board itself before planning work on them.

**Phase 3: master, and `KER64`**
- `NETSVC` for files, `SPOOLR`, `QUEMGR`, and `FT_MSG2` once its rules are written in tdfsd.
- `KER64`, from the x86-64 port that exists already (`src/arch/x86_64/`, `src/platform/pc/`), as described in Phase 5 of [`PLAN_TURBODOS_1_5.md`](PLAN_TURBODOS_1_5.md). It uses `src/kernel/` unchanged.
- `.COM` and `.CMD` programs through `TZ80` and `EMU86` in user mode.

---

## 7. Rules for Implementing Agents

1. **Read first:** IIG1, IIG4 and IIG5, `NETREQ.A`, `NETMGR.A`, `MSGFMT.A`, `DSPCHR.A`, and `docs/link-protocol.md`. Name the chapters in the pull request. If the manuals and this plan disagree, tell John before you pick one.
2. **Keep the HAL boundary** (section 2).
3. **Reach user memory only with `copyFromUser` and `copyToUser`.** They accept `[0x1000, 0x2000)` and `[0x400000, 0x400000 + TPA)`, reject a range that wraps around, and set `sstatus.SUM` only for the copy.
4. **Build and test RV64 and RV32 in every pull request.**
5. **Leave `TurboDOS86`, `tdfsd` and the lab alone.** A bug found there gets its own pull request in that repository.
6. **Follow `AGENTS.md`:** a branch per subject, no build outputs in git, no merge without John's word.
7. **When the repository is created,** add it to "Related repositories" and to the nightly and stable table in the `AGENTS.md` of all TurboDOS repositories.

---

## 8. What Changed in the Review (2026-12-30)

- Added: the process model and step 1.2, interrupts, kernel stacks and context switching.
- Corrected: the FCB part of a message (37 bytes, was 36), the abort and disk error replies, node assignment, the Zig rules, the code model, the memory table, virtio version 2, command names.
- Moved: FAT32, long names and the `VFS_*` calls from Phase 1 to Phase 2.
- Split: network and dispatcher work into separate steps, so step numbers differ from the first version.
- Changed later the same day: the user commands are programs on disk, not part of `CMDINT`, and `/` is the only path separator (John).
- Tested so far, with small programs only: the Zig rules in section 1, that kernels at these addresses start on RV64 and RV32 in QEMU 8.2.2, and that clearing `f0` and `fcsr` there works with `FS` on and traps with it off (step 3 of section 4.1).
