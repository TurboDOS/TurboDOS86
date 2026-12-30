# TurboDOS 1.5 Architecture & Implementation Plan (64-Bit x86-64 SMP Extension)

> **Master Index:** Part of the [TurboDOS Evolution Roadmap](ROADMAP.md) — see `ROADMAP.md` for overall sequencing, shared `vslave`/`MON64`/`FT_MSG2` invariants, memory map, and agent rules.

**Target Codebase:** this repository (`pcsmp/`, `tools/tlink86/`, `tools/libc64/`, `tools/zig64/`, `tools/fasm386/`)  
**Lab Integration:** `~/src/turbodos-lab` on John's machine  
**Audience:** Written for **human architects** (vision, trade-offs, decisions) and **autonomous coding agents** (exact memory maps, headers, ABI tables, subagent task boundaries, and QEMU verification criteria).

---

## 1. Vision: What Is TurboDOS 1.5?

**TurboDOS 1.43** (1986, Software 2000) pioneered heterogeneous multi-processor networking—mixing Z80, 8086, and 68000 boards across one shared file/print network.  
**TurboDOS 1.43-SMP** brought that architecture onto modern x86 PCs: a 16-bit BSP master + hardware-isolated AP cores running 16-bit V86 slaves (`OSSLAVES.SYS`), MS-DOS `.EXE` (`TPC3`), and flat 32-bit `.386` Ring-3 binaries (`MON32` + `LOD386.A`).

**TurboDOS 1.5** extends PC SMP to **native 64-bit x86-64 Long Mode (`.X64`)** while preserving 100% backward compatibility with the entire stack below it:

| Node / CPU Capability | CLI Auto-Search Order (`CMDINT38`) | Private Flat RAM per AP | Native Toolchains |
|---|---|---|---|
| **64-bit x86-64 AP** (`CPUID LM=1`) | **`.X64` → `.386` → `.CMD` → `.EXE`** | **16 MB – 256 MB+** (64-bit Ring-3, SSE2, 2 MB pages) | Host `gcc`, `clang`, `zig x86_64`, `rustc`, `fasm use64`, `tlink86` |
| **32-bit 386/486/Pentium AP** | **`.386` → `.CMD` → `.EXE`** | 2 MB (32-bit Ring-3, x87) | `gcc -m32`, `zig x86`, `FASM.386`, `tlink86` |
| **16-bit BSP / 8086–286 Slave** | **`.CMD` → `.EXE`** | 640 KB real mode | `TASM`, `TLINK`, `TLINK86.CMD`, Open Watcom |
| **Z80 / Z180 Slave** | **`.COM`** | 64 KB banked | `M80`/`L80`, `ZMAC`, `TZ80` |

**Why 64-bit matters:**
- Breaks the **2 MB `.386` TPA ceiling** and the **4 GB 32-bit physical ceiling** (`E820` high memory).
- Unlocks **zero-multilib modern toolchains** (`gcc`, `clang`, `zig -target x86_64-freestanding` including Zig's non-LLVM self-hosted `x86_64` backend, `rustc --target x86_64-unknown-none`, `fasm use64`) and native **SSE2** floating point + 64-bit integer arithmetic.
- Enables large workloads that cannot fit in 2 MB: **TinyCC x64**, **LuaJIT x64**, **QuickJS**, **SQLite 3** with real caches, **SSHv2**, **lwIP TCP/IP**, and even **self-hosted modern compilers**.

---

## 2. The Hardware Rule That Shapes Everything

On x86-64, **Virtual-8086 mode (`EFLAGS.VM = 1`) does not exist in 64-bit Long Mode (`EFER.LMA = 1`).**

TurboDOS 1.5 handles this via **two complementary modes** (implement Mode 1 first; add Mode 2 as an optional high-throughput service-core mode):

### Mode 1: Dynamic `MON32` ↔ `MON64` Switching Per AP *(Phase 1–4 Default)*
Every AP normally runs in **32-bit Legacy Protected Mode** hosting V86 `OSSLAVES.SYS` (`0A}` prompt) and `.386` binaries. When a `.X64` program is launched:
1. `LOD386`/`LOD64` loads the **`M64`** binary into AP `k`'s 64-bit TPA (e.g., 16–64 MB above `0x04000000`).
2. `MON32` runs the ~1 µs Intel/AMD transition from identity-mapped `0x00100000` into **64-bit Long Mode** (`CR0.PG=0` → `CR4.PAE|OSFXSR|OSXMMEXCPT` → load 64-bit `PML4` → `WRMSR EFER.LME=1` → `CR0.PG=1` → far jump to `L=1` code selector → `IRETQ` into **64-bit Ring-3**).
3. On **`INT 0x30`** (or **`SYSCALL`**):
   - Fast calls (`M_ALLOC`, `P_DELAY`, console/Ethernet/IPC rings) execute **directly in 64-bit Ring-0** with zero mode switch.
   - BDOS/TurboDOS file & network calls (`0..241`) copy the small parameter struct/FCB/DMA into the bounce area, switch back to 32-bit Legacy Mode (~1 µs), run `OSSLAVES.SYS` in V86, and jump straight back to 64-bit Ring-3.
4. On **`P_TERM` (`0`)** or any 64-bit exception (`#DE`, `#UD`, `#GP`, `#PF`, `#XF`): `MON64` prints full 64-bit `RIP`/`RSP`/`CR2`/error code, cleanly exits Long Mode back to V86, and returns to `0A}` without affecting the BSP or other APs.

### Mode 2: Dedicated Pure-64-Bit AP Cores (`OSSLAVE6.SYS` / `OSSLAV64`) *(Phase 5 Optional)*
On 4+ core machines, selected APs (or `vslave` slots configured with suffix `'6'` in `CKTSMPM`'s `SSTCS_` table, downloaded via `NETSVC:SVDNLD`) boot straight into **permanent 64-bit Long Mode** (zero V86, zero mode switching!), speaking the exact same **`CKTSMP` packet ring + `CONSMP` console ring** directly to the master—creating a true heterogeneous 16-bit + 32-bit + 64-bit TurboDOS SMP network.

---

## 3. Agent Advisory Guide: Decisions to Align With the User First

Before starting implementation, an agent should confirm these **5 decisions** with the user:

1. **Default 64-Bit TPA Size Per AP:**
   - Recommended: **Auto-scaled from BIOS `E820`**, defaulting to **16 MB per AP** on 256–512 MB VMs (or **64 MB per AP** on ≥ 1 GB RAM), with a **4 MB minimum** fallback on 128 MB VMs.
2. **Syscall Mechanism (`INT 0x30` vs `SYSCALL`):**
   - Recommended: Support **both** using the exact same register ABI (`RAX = func`, `RDI = info`, return in `RAX`):
     - `INT 0x30` (100% consistent with `.386`, trivial in C/Zig/FASM), AND
     - `SYSCALL`/`SYSRET` (`IA32_LSTAR` / `STAR` / `FMASK`) for ultra-fast Ring-0 hypercalls (`M_ALLOC`, `NET_RX/TX`, `CON_IO`).
3. **Executable Extension Name:**
   - Recommended: **`.X64`** (fits 8.3 cleanly, unambiguous next to `.386`, `.CMD`, `.EXE`, `.COM`). Alternative: `.64`.
4. **Target QEMU Command & Real Hardware Floor:**
   - `qemu-system-x86_64 -machine pc -smp 4 -m 256` (replaces `qemu-system-i386` for 1.5 testing; still boots legacy BIOS/SYSLINUX/PXE identically!).
   - Must still degrade gracefully on 32-bit-only `qemu-system-i386` / real 386–Pentium hardware (`CPUID LM=0` → behaves identically to 1.43-SMP).
5. **Version Banner & Compatibility:**
   - Report **TurboDOS 1.5** (`BDOS_S_OSVER` = `0x2002` for 64-bit mode, `0x2001` for `.386` mode; `TDOS_NODE_INFO.version = 0x15` or keep `0x14` for legacy 16-bit tools if strict compatibility is required—confirm with user!).
6. **Delivery Order vs. `PLAN_MULTITASKING_TCPIP.md` (`vslave`) & Implementation Language:**
   - Confirm whether `PLAN_MULTITASKING_TCPIP.md` Steps 1–4 (and/or Step 6 `vslave`) land first, and follow the same small-PR workflow (small PRs to `main`, each approved by John, gated by the Step 1 repeatable multi-AP test, with zero behavioral change on machines that do not run `.X64`).
   - **Recommended 64-bit Kernel & SDK Language — Zig 0.17.1, pinned via `fetch-zig.sh` (John, 2026-12-30).** `KER64` is the x86-64 target of the shared core in [`PLAN_TURBODOS_ZIG.md`](PLAN_TURBODOS_ZIG.md); its rules for Zig 0.17.1 apply here too. Keep the ~450-line `MON64` mode-switch/trap trampoline in NASM, and write new 64-bit kernel modules (`KER64`), `BOOTX64.EFI`, and modern utilities in **Zig `-OReleaseSafe`** (bounds checks, optionals, mandatory error unions, `packed struct(u64)` hardware layouts, and C interop (`zig cc` and `extern fn`; `@cImport` is gone since 0.17) with existing `tdfsd`/`lwIP`/`libc64` C code for a zero-friction slow roll). Use a tiny generic `SpinLock(T)` + fixed-pool allocators for SMP lock discipline.

---

## 4. TurboDOS 1.5 Technical Specification

### 4.1 Boot-Time Discovery (`pcsmp/blobs.asm` — Works for Both PXE & FAT16!)
Because `SMPMAIN` runs in real/unreal mode with BIOS intact on **both** PXE (`bootsmp.0`) and SYSLINUX (`TDOSBOOT.BIN`) boots, add two leaf routines to `pcsmp/blobs.asm`:
1. **`CHKLM`:** Check `EFLAGS.ID` (bit 21) → `CPUID 0x80000000` ≥ `0x80000001` → `CPUID 0x80000001` `EDX` bit 29 (`LM`) and `CPUID 0x1` `EDX` bit 26 (`SSE2`). Store capability flags in `IPC_PHYS + 0x0A` (`bit 0 = has_lm`, `bit 1 = has_sse2`, `bit 2 = has_1gpage`).
2. **`GETE820`:** Call BIOS `INT 15h AX=E820h` (`EDX = 'SMAP'`) to find the largest usable `type == 1` RAM region above `0x04000000` (64 MB, cleanly above the `0x01000000..0x02600000` 32-bit TPA region and `VSERSMP` queues at `0x00D00000`!). Partition it into equal 2 MB–aligned 64-bit TPA pools for active virtual slaves (`tpa64_base` (u64), `tpa64_size` (u64) stored at `IPC_PHYS + 0xB400` for slots `1..11`, or in the extended `vslave` table once `vslave` lifts the slave count past 11).
   - *Note on `SMPMAIN.SYS` size budget:* `SMPMAIN.SYS` was **5,120 / 8,192 bytes** on 2026-12-22 (3 KB free). `PLAN_MULTITASKING_TCPIP.md` Step 1c (built) moved `OSSLAVES.SYS` to file-server download (`NETSVC:SVDNLD`), so the hardcoded 8 KB `SMPMAIN` and 24 KB `OSSLAVES` bundle ceilings are gone; `SMPMAIN.SYS` may have 57,344 bytes now (giving `vslave` + `CHKLM`/`GETE820` + `MON64` ample space without fixed splice gymnastics).

### 4.2 64-Bit Executable Format (`M64` v1 Header, 64 Bytes)
Mirrors `M386` v1 so `LOD386`/`LOD64` and `tlink86` share almost identical logic:

| Offset | Size | Field | Description |
|---:|---:|---|---|
| `0x00` | 4 | `magic` | ASCII `"M64\0"` (`0x0034364D`) |
| `0x04` | 1 | `version` | Format version (`1`) |
| `0x05` | 1 | `hdr_size` | Header size in bytes (`64`) |
| `0x06` | 2 | `flags` | `bit 0`: requires SSE2 (default `1`), `bit 1`: privileged service |
| `0x08` | 8 | `load_off` | Virtual load offset inside 64-bit TPA (standard: `0x0000000000400100` or `0x0000000000001000`) |
| `0x10` | 8 | `img_size` | Initialized bytes on disk (`.text._start` + `.text` + `.rodata` + `.data`) |
| `0x18` | 8 | `bss_size` | Zero-initialized `.bss` length (zeroed by `MON64` before entry) |
| `0x20` | 8 | `entry_off` | Initial `RIP` (standard: `_start`) |
| `0x28` | 8 | `min_kb` | Minimum TPA required in KB (e.g., `4096` = 4 MB) |
| `0x30` | 8 | `stack_kb` | Requested stack size in KB (`0` = default `256 KB`) |
| `0x38` | 8 | `reserved` | Zero-filled (`0`) |

### 4.3 64-Bit Ring-3 Virtual Address Space (Canonical Low-Half Flat Model)
Unlike 32-bit segments (which used base `0x00400000`), x86-64 forces `CS`/`DS`/`ES`/`SS` segment bases to **0**. Use a clean, fixed canonical virtual layout per AP via 4-level paging (`PML4` → `PDPT` → `PD` with **2 MB pages**, plus one `PT` with 4 KB pages for the first 2 MB, which holds the guard page, the base page and the supervisor-only trampoline at `0x100000`):

| Virtual Address Range | Size | Mapping / Purpose |
|---|---|---|
| `0x0000_0000_0000_0000` – `0x0000_0000_0000_0FFF` | 4 KB | **Unmapped NULL guard page** (catches NULL pointer dereferences immediately via `#PF`!) |
| `0x0000_0000_0000_1000` – `0x0000_0000_0000_10FF` | 256 B | **CP/M-64 Base Page** (`+0x5C` `FCB1`, `+0x6C` `FCB2`, `+0x80` `TAIL_LEN`, `+0x81` `TAIL` — also mapped at fixed helper symbol `__tdos_basepage`) |
| `0x0000_0000_0040_0000` – `0x0000_0000_0040_0000 + TPA - 1` | 16–256 MB+ | **64-bit Ring-3 TPA** (2 MB large pages, User R/W/X): code at `0x400000`, `.rodata`, `.data`, `.bss`, dynamic heap (`_end .. heap_top`), and top-of-TPA stack (`RSP = 0x400000 + TPA - 16`) |
| `0xFFFF_8000_0000_0000+` (Ring-0 only) | Identity / High | `MON64` Ring-0 monitor, `0x00070000` IPC block, `LAPIC` (`0xFEE00000`), and physical RAM direct map (Supervisor-only, inaccessible from Ring-3) |

> **Why `0x00400000` load base is genius:** Standard `gcc`/`clang`/`zig`/`rustc` `-mcmodel=small` (the default x86-64 code model!) assumes all static code/data live below 2 GB (`0x00000000..0x7FFFFFFF`)—putting the 64-bit TPA at `0x00400000` means **every x86-64 compiler works with default small-model codegen (`-fno-pic -fno-pie`) and zero extra memory-model flags!**

### 4.4 64-Bit System Call ABI (`INT 0x30` & `SYSCALL`)
- **Input:** `RAX` = function number (`0..255`, 100% superset of `.386` ABI!), `RDI` = 64-bit scalar or Ring-3 pointer (also accept `RDX` alias if desired, or standardize on System V `RDI`, `RSI`, `RDX` for multi-arg 64-bit extensions!).
- **Output:** `RAX` = return value (`0` / `0xFF` / `0xFFFF` matching `.386` conventions; negative/error or 64-bit pointer for `M_ALLOC`).
- **Preserved:** `RBX`, `RBP`, `R12`–`R15`, `RSP`, and `XMM0`–`XMM15` (via `FXSAVE`/`FXRSTOR` when switching to V86!).
- **New 64-Bit Extended Functions (`250..255`):**
  - `250` (`TDOS64_MEM_INFO`): returns `{ tpa_base(u64), tpa_size(u64), heap_start(u64), stack_top(u64), phys_free(u64) }`.
  - `251` (`TDOS64_MALLOC_PAGES`): grow Ring-3 TPA dynamically in 2 MB increments (`RDI = num_pages` → returns base VA or `0`)!
  - `252` (`TDOS64_BULK_IO`): fast multi-kilobyte file read/write loop handled inside `MON64`/`LOD64` (reducing 64↔32 mode switches by 32× on large files!).
  - `253` (`TDOS64_GET_TICKS`): monotonic 64-bit 20 ms uptime counter reading shared `global_ticks` directly in Ring-0 (zero mode switch, zero drift even when a virtual slave is descheduled!).
  - `254` (`TDOS64_SPAWN`): TurboDOS-native process spawn (`posix_spawn` / `system` / `popen`) — launches a child `.X64`/`.386`/`.CMD` with argv and optional stdin/stdout redirection either synchronously on the current slave or asynchronously on a spare AP / `vslave` slot (extending TurboDOS's multiprocessor `BATCH`-on-spare-AP model for parallel builds like `make -j` without requiring COW `fork()`).
  - `255` (`TDOS64_WAIT`): blocks until a spawned child job (`pid`/slot handle, or any child) exits and returns its exit status.

### 4.5 Alignment With `PLAN_MULTITASKING_TCPIP.md` (`vslave` CPU Sharing, Wake-ups & Reset)

To ensure TurboDOS 1.5 and `PLAN_MULTITASKING_TCPIP.md` (Steps 1–6) compose cleanly without rewriting the monitor twice, **both plans share five concrete contracts**:

1. **Unified Extended Per-vslave Control Block (`0x00E20000 + v * 0x8000` for `v = 1..11`, or `E820`-allocated 32 KB/vslave array for `v > 11`):** *(proposal; `ROADMAP.md` 3.2 has the whole map)*
   - `PLAN_MULTITASKING_TCPIP.md` notes that `struct_base + 0x2AA0..0x2FFF` is the Ring-0 stack and must **never** be overlapped by FPU or scheduler state, and `0x110000 + k*0x4000` hits the `0x140000` IP RX ring at `k = 12`.
   - Placing all new per-vslave state in an extended 32 KB/vslave block keeps `struct_base` untouched and leaves room to go past 11 slaves (how far the BSP's server processes and message buffers allow is unproven):
     - `+0x0000..+0x3FFF` (16 KB): 64-bit `PML4` + `PDPT` + `PD` (2 MB pages) + `PT` (4 KB pages for the first 2 MB)
     - `+0x4000..+0x41FF` (512 B, 16-byte aligned): **`FXSAVE` / `FXRSTOR`** buffer (covers *both* `.386` x87 and `.X64` SSE2!)
     - `+0x4200..+0x43FF` (512 B): `vslave` scheduler metadata (`state`, `mode` ∈ `{V86, R3_32, R3_64, PURE64}`, `owner_pcpu`, `last_tick`, `wake_pending`, `reset_req`, `R64_SAVE` 21 qwords)
     - `+0x4400..+0x4FFF` (3 KB): `TSS64`, 64-bit GDT, and Ring-0 scratch; the rest is free
   - Shared by all slaves at `0x00E10000`: the high-half tables (`PDPT` + 4 `PD`, 20 KB, for the low 4 GB) and the 64-bit IDT (256 × 16 bytes = 4 KB, which does not fit in the per-vslave block's 3 KB).
2. **Mode-Aware `vslave` Context Switching:**
   - When multiple virtual slaves share one physical AP core, a single core may run a `.X64` vslave (`mode = R3_64` or `PURE64`) alongside V86/Telnet/`.386` vslaves (`mode = V86` / `R3_32`).
   - Same-mode switches (`V86↔R3_32` or `R3_64↔R3_64`) perform a fast `CR3` switch; cross-mode switches (`R3_64↔V86/R3_32`) pass through the ~1 µs identity-mapped `0x100000` bridge.
   - On 4-CPU machines (1 BSP + 3 physical APs), `vslave` lets `TCPIP`, `BATCH`, local `Alt-F1..F11` consoles, and headless Telnet sessions all share physical APs (once `vslave` moves per-vslave IPC/`CONSMP` rings and `v >= 12` RAM into extended memory via BSP unreal mode), and a `PURE64` service slave (`TCPIP.X64`) no longer consumes an entire physical CPU core.
3. **Per-vslave Wake-up IPIs (`wake_pending[v]` + `wake_isr64`):**
   - `PLAN_MULTITASKING_TCPIP.md` uses wake-up IPIs on `main` (BSP ↔ AP wake for IPC/Ethernet frames). Under `vslave`, the BSP sets a per-vslave `wake_pending[v]` bit in IPC before sending the IPI to the pCPU owning `v`.
   - **Both** `MON32`'s IDT (`wake_isr`) **and** `MON64`'s 64-bit IDT (`wake_isr64`) must handle that wake vector (send LAPIC EOI and mark any `HALTED` vslave with `wake_pending[v]` as `RUNNABLE`) so a `.X64` task never drops wake-ups intended for a sleeping sibling vslave on the same core.
4. **Reset and Slave OS Download (`PLAN_MULTITASKING_TCPIP.md` Step 1):**
   - **One slave per CPU:** `CKTSMPM` stops the AP with hardware `INIT`, reports the crash to TurboDOS (`AL=-1, DX=0x0200+v` → `NETMGR` runs `CRASH`/`FNRESET` → `MSGLEN=0`) and starts it again. `INIT` also ends Long Mode, whatever the AP was doing. Clear `v`'s 32/64-bit TPA before the restart.
   - **Several slaves on one CPU:** `INIT` would kill them all, so `reset_req[v]` plus a wake IPI resets one, and `MON32`/`MON64` leaves Long Mode cleanly if `v` was in `.X64`. Today V86 code can switch interrupts off and block this. `PLAN_MULTITASKING_TCPIP.md` 6a (V86 at `IOPL=0`) removes that problem first; `INIT` stays as the last resort.
   - **Download (Step 1c, built):** `CKTSMPM` drops the `DLCSMP` stub at `0010:0000` in `v`'s slice with `v`'s suffix byte from `SSTCSB` (`'S'` → `OSSLAVES.SYS`, `'6'` → `OSSLAVE6.SYS`), and `v` loads its OS from `A:` via `NETSVC:SVDNLD`. There is no copy in memory. This allows OS updates without a reboot and different 16-bit/64-bit slaves on one machine; the file's version must match the monitor.
5. **Global Monotonic Clock (`global_ticks`):**
   - Increment a single 64-bit `global_ticks` (50 Hz) counter in IPC so descheduled V86 vslaves can catch up missed ticks on resume and `.X64` (`TDOS64_GET_TICKS`) never drifts.

### 4.6 Shared Big Message v2 (`FT_MSG2`) Transport Across Ethernet & 64-Bit SMP
- Adopt the exact same **24-byte Big Message v2 header** (`FT_MSG2 = 0x07`, `LK_HF_BIGMSG = 0x10`, defined in `PLAN_TPCRDR_DOS_FILESERVER.md` Phase 3) across **both** Ethernet (`1,024 B` data / `1,480 B` max per frame) and 64-bit SMP shared-memory rings (**`4,096 B` slots at `0x00E80000`**, 4 per direction and slave):
  - `0x01xx` Bulk File/VFS (`OP_BULK_READ`/`WRITE`/`DIR_BATCH` with 32-bit server handles — no 36-byte FCBs or 128-byte RMW edge hacks on hot paths!)
  - `0x02xx` LFN (`INT 21h 71xxh` ops)
  - `0x03xx` Sockets / TCP/IP (`SOCK_SEND`/`SOCK_RECV` up to 1,408 B/packet)
  - `0x04xx` Auth / Admin / Cross-Node RPC
- The 32-bit system gets large messages first, at another address (`PLAN_MULTITASKING_TCPIP.md` 1d). Use the same descriptors, feature bits and session numbers here, and read base, size and count of the buffers from the IPC block instead of fixing `0x00E80000` in the code.
- Legacy Z80, SC126, and 16-bit V86 `OSSLAVES.SYS` nodes keep speaking classic 184-byte `FT_DATA` messages transparently; `KER64` translates them at the edge.

---

## 5. Phased Implementation Plan

### Phase 1: Boot Discovery, `MON64` Core & `M64` Loader (`pcsmp/`)
1. **`pcsmp/blobs.asm`:** Add `CHKLM` (`CPUID`) and `GETE820` (`INT 15h AX=E820h`), writing `has_lm`, `tpa64_base`, and `tpa64_size` into the IPC block.
2. **`pcsmp/mon64.asm` (linked alongside `mon32.asm` at `0x00102000`, or loaded at `0x00104000`):**
   - Per-vslave 64-bit page tables + 512-byte `FXSAVE` + `TSS64`/GDT placed in the extended control block `0x00E20000 + v*0x8000`, IDT and high-half tables shared at `0x00E10000` (Section 4.5, never overlapping `struct_base + 0x2AA0..0x2FFF` Ring-0 stack!).
   - 64-bit GDT (`08=KCODE64`, `10=KDATA64`, `18=UCODE32_COMPAT`, `20=UDATA64`, `28=UCODE64`, `30=TSS64` 16-byte descriptor), 64-bit IDT (256 × 16-byte gates, including `wake_isr64` for BSP wake-up IPIs!), and `TSS64` (`RSP0` + `IST1` for `#DF`).
   - Enable `CR4.OSFXSR | OSXMMEXCPT` (SSE2) + `FNINIT` + `LDMXCSR 0x1F80`.
   - Implement `MON32` → `MON64` entry (`AX = 0xC400` `EXEC64_START`), `MON64` → `MON32` V86 bounce (`INT 0x30` thunk), `COPY64_IN` / `COPY64_OUT` / `MEM64_ZERO` (`0xC401..0xC403`), software per-vslave reset check (`reset_req[v]`), and full 64-bit exception trap screen.
3. **`pcsmp/CMDINT38.A` & `pcsmp/LOD386.A`:**
   - Add `CHK64#` (reads `has_lm` from IPC header).
   - Extend `CMDINT38.A` search order: `.X64` → `.386` → `.CMD` → `.EXE` when `CHK64# != 0` (print `64-bit execution not supported` if a user explicitly types `PROG.X64` on a 32-bit CPU).
   - Add `LOD64` path in `LOD386.A` (or separate `LOD64.A` — since Step 1c the old 24,576 B bundle cap is gone).
   - **Bonus Loader Speedup:** Use CP/M **`BDOS 44` (`F_MULTISEC`, 16 records = 2 KB per read)** in both `LOD386` and `LOD64` so loading 500 KB–2 MB `.X64` binaries takes milliseconds!

**Phase 1 Verification:**
- Boot `qemu-system-x86_64 -machine pc -smp 4 -m 256` and confirm `CHKLM = 1`, `E820` detects ~192 MB usable RAM above 64 MB, and all legacy 16-bit `.CMD` + 32-bit `STRES386.386` tests still pass 100%.
- Assemble a 100-byte `HELLO64.X64` (with `fasm use64` or `nasm -f bin`) that executes `SSE2` math (`mulsd xmm0, xmm1`), calls `INT 0x30` (`C_WRITE` + `P_TERM`), and returns cleanly to `0A}`.
- Trigger an intentional NULL dereference (`mov rax, [0]`) in a `.X64` test and verify `MON64` catches `#PF` with `CR2=0`, prints the 64-bit register dump, and cleanly recovers `0A}` without disturbing BSP or AP2.

---

### Phase 2: `tlink86` ELF64 Support (`tools/tlink86/`)
- Add `link_m64()` to [tools/tlink86/tlink86.c](../../tools/tlink86/tlink86.c) (~250 lines, zero libc dependency):
  - Detect `.X64` output extension + `ELF64` (`EI_CLASS = 2`, `e_machine = EM_X86_64 = 62`).
  - Dynamic section tables, `SHT_RELA` (note: x86-64 uses **`SHT_RELA` type 4** with explicit `r_addend`, unlike i386's `SHT_REL` type 9!), and iterative Unix `.a` static archive linking!
  - Relocations to support:
    - `R_X86_64_NONE` (`0`)
    - `R_X86_64_64` (`1`): `*(u64*)loc = S + A`
    - `R_X86_64_PC32` (`2`) / `R_X86_64_PLT32` (`4`): `*(s32*)loc = (s32)(S + A - P)`
    - `R_X86_64_32` (`10`): `*(u32*)loc = (u32)(S + A)`
    - `R_X86_64_32S` (`11`): `*(s32*)loc = (s32)(S + A)`
    - `R_X86_64_REX_GOTPCRELX` (`42`) / `GOTPCRELX` (`41`) relaxation (or compile with `-fno-pic -fno-pie`).
  - Synthesize `__bss_start`, `_end`, and `__tdos_basepage = 0x1000`, and emit the 64-byte `M64` header.
  - Self-host: compile `TLINK86.X64` itself so a 64-bit AP can natively link multi-megabyte `.X64` binaries!

**Phase 2 Verification:**
- Link a multi-object + `.a` archive `ELF64` test with host `tlink86 -o TEST64.X64 ...` and verify with `TLINK86.X64` natively inside TurboDOS 1.5!

---

### Phase 3: 64-Bit Runtimes & SDKs (`tools/libc64/`, `tools/zig64/`, `tools/fasm64/`)
1. **`tools/libc64/` (`crt0_64.o`, `libc64.a`, shared 8.3 `include/`):**
   - Reuse 90% of `tools/libc386/src/*.c` directly (`malloc.c` updated for 64-bit heap up to `tpa_top - stack_size`, `string.c`, `ctype.c`, `stdlib.c`, `io.c`, `stdio.c`; drop `div64.c` since x86-64 has native 64-bit `div`!).
   - Write `crt0_64.s` (`.text._start`, zero BSS, align `RSP` 16-byte per System V ABI, call `__libc_init_and_run`), `setjmp_64.s` (`rbx, rbp, r12-r15, rsp, rip`), and `tdos64.h` (`int $0x30` inline asm with `RAX`, `RDI`).
   - Add minimal `libm` (`sqrt`/`fabs`/`floor`/`ceil`/`sin`/`cos`/`pow`/`log`/`exp`), `time.h` (`BDOS 105`), and `spawn.h` (`posix_spawn`, `system`, `waitpid` over `TDOS64_SPAWN`/`WAIT`) so **Lua 5.4**, **MicroPython**, **Wasm3**, **`make`**, and **TinyCC x64** compile cleanly right on top of `libc64.a`!
2. **`tools/zig64/` (`tdos64.zig` + `hello64.zig` + `build.sh`):**
   - Port `tdos386.zig` to `-target x86_64-freestanding -mcmodel=small -fno-PIC -fno-PIE -fno-stack-check` (taking advantage of Zig's native `x86_64` backend!).
   - Verify with the pinned Zig version + `tlink86` → `HELLO64.X64` running on AP1!
3. **`tools/fasm64/` (`FASM64.X64`):**
   - Adapt `tools/fasm386/fasm.asm` + `system.inc` (or upstream FASM `source/Linux/x64/`) to native 64-bit `FASM64.X64` with multi-megabyte assembly memory!

**Phase 3 Verification:**
- Build & run **`STRES64.X64`** (64-bit port of `pcsmp/tests/stress386.c` + 16 MB TPA integrity test + SSE2 float test + `T-41` RPC + 3-AP concurrent SMP run) on `qemu-system-x86_64` → 100% PASS!

---

### Phase 4: Flagship 64-Bit Applications & Self-Hosting Showcase
With 16–256 MB per AP + `libc64.a` + SSE2, bring up showcase 64-bit native apps on `A:`:
1. **`LUA.X64`** (Lua 5.4 + `tdos` module, ~220 KB, multi-MB heap) — fast win & interactive network scripting shell.
2. **`TCC.X64`** (TinyCC x86-64) + **`TLINK86.X64`** — **100% native self-hosted 64-bit C99 compiler & linker** right at `0A}` (with enough RAM to compile TinyCC itself natively inside TurboDOS 1.5, and `TDOS64_SPAWN`/`WAIT` enabling driver/build orchestration like `make -j` across spare APs!).
3. **`WASM3.X64`** (Wasm3 + WASI + `"tdos"` imports) — run Rust / TinyGo / Zig / C++ `.wasm` apps with 16+ MB Wasm linear memory.
4. *(Stretch)* **Self-hosted Zig non-LLVM `x86_64` compiler** (once paired with `tdfsd` LFN/path APIs from `PLAN_TPCRDR_DOS_FILESERVER.md`!).

---

### Phase 5 (TurboDOS 2.0 Slow-Roll): Pure 64-Bit Zig Kernel (`KER64`), `EMU86.X64` & UEFI Boot
`KER64` is not a kernel of its own: it is the x86-64 target of the portable core in `TurboDOS-Zig` (John, 2026-12-30). See [`PLAN_TURBODOS_ZIG.md`](PLAN_TURBODOS_ZIG.md) for its process model, HAL and layout. The file names below stand for modules of that core.

Once Phases 1–4 are proven, migrate the 16-bit TASM master kernel to it one module at a time using the strangler-fig pattern (zero big-bang rewrite):
1. **Boot `KER64` on AP 1 first (16-bit BSP as thin BIOS I/O proxy):** BSP continues booting via BIOS/PXE/SYSLINUX (`DSKBIO`, `CKTUND`, `CONVC`) and forwards raw sectors/frames/keys to `KER64` over IPC—no day-1 hardware drivers required!
2. **Migrate master modules one PR at a time into Zig (`-OReleaseSafe`):**
   - `FATMGR.A` → `fatmgr64.zig` (multi-MB FAT/dir cache, `MAXOF = 512+`, VFAT LFN, zero 61 KB BSP ceiling).
   - `FILMGR`/`NETSVC`/`TPCSUP`/`MPMSUP`/`QUEMGR` → 64-bit Zig/C (reusing battle-tested `tdfsd/src/fs.c`, `prt.c`, `node.c` compiled with `zig cc` initially, then replacing module-by-module), speaking **Big Message v2** natively!
   - `.386` binaries run **natively in hardware 32-bit Compatibility Mode (`L=0, D=1`)** inside `KER64`—zero leaving Long Mode!
3. **Replace BIOS proxies with native 64-bit Zig drivers:** `virtio-blk` / AHCI / NVMe storage; `virtio-net` / `e1000e` / RTL8139 + lwIP TCP/IP; framebuffer / PS/2 / serial / Telnet consoles.
4. **Full POSIX Process & Multitasking Layer (inside `KER64`):** Once `KER64` owns 64-bit paging and replaces the 16-bit BSP/IPC bottleneck, add a preemptive SMP task scheduler, per-process FD tables + in-memory anonymous `pipe()`, **kernel threads (`clone` / `pthread`)** sharing a `PML4` across physical cores, and **4 KB Copy-on-Write `fork()` + `execve()` + `waitpid()`** — unlocking unmodified POSIX shells (`dash`/`busybox`), `GNU make`, `dropbear`/`openssh`, and multithreaded C/Zig/Rust services alongside classic TurboDOS slaves.
5. **Promote `KER64` to CPU 0 (BSP) + `EMU86.X64` + `BOOTX64.EFI`:**
   - Run legacy 16-bit `.CMD` (`TASM`, `TLINK`, `PACKAGE`) and MS-DOS `.EXE`/`TPC3` inside an isolated Ring-3 **`EMU86.X64`** runner (built from `emu2-cpm86-TurboDOS`, running 10–50× original 8086 speed) + **`TZ80.X64`** for `.COM`.
   - Add a ~200-line **`BOOTX64.EFI`** (`zig build-exe -target x86_64-uefi`) alongside `TDOSBOOT.BIN` / `bootsmp.0` so one 64-bit TurboDOS kernel boots natively on both Legacy BIOS and modern UEFI-only PCs!

---

## 6. Subagent Execution Split (Lowest Model Required)

| Phase | Subagent Task | Recommended Model | Owned Files |
|---|---|---|---|
| **1A** | `CHKLM` + `GETE820` in `blobs.asm` + `F_MULTISEC` speedup in `LOD386.A` | `flash` | `pcsmp/blobs.asm`, `pcsmp/LOD386.A` |
| **1B** | `pcsmp/mon64.asm` (4-level paging, 64-bit GDT/IDT/TSS, SSE2, 32↔64 trampoline, fault handler) | `pro` *(x86-64 paging/mode-switch precision)* | `pcsmp/mon64.asm`, `pcsmp/mon32.asm`, `pcsmp/mksmpmain.py` |
| **1C** | `CMDINT38.A` `.X64`→`.386`→`.CMD`→`.EXE` dispatch + `LOD64` | `flash` | `pcsmp/CMDINT38.A`, `pcsmp/LOD386.A` |
| **2** | `tlink86` `ELF64` (`SHT_RELA`, `.a` archives, `M64` header) + `TLINK86.X64` | `flash` | `tools/tlink86/tlink86.c`, `tools/tlink86/Makefile` |
| **3A** | `tools/libc64/` (`crt0_64.s`, `setjmp_64.s`, `tdos64.h`, `libc64.a`, minimal `libm`/`time.h`) | `flash` | `tools/libc64/*` |
| **3B** | `tools/zig64/` (`tdos64.zig`, `hello64.zig`, `build.sh`, `PROGRAMMERS_GUIDE.md`) | `flash` | `tools/zig64/*` |
| **3C** | `STRES64.X64` + QEMU `qemu-system-x86_64` verification harness | `flash` | `pcsmp/tests/stress64.c`, `pcsmp/tests/build.sh` |
| **4** | `LUA.X64`, `TCC.X64`, `WASM3.X64`, docs + Live Demo ISO/IMG update | `flash` | `tools/lua64/`, `tools/tcc64/`, `tools/wasm3/`, `live-demo/` |

---

## 7. Critical Risks & Guardrails for Implementing Agents

1. **System V x86-64 Stack Alignment (`RSP % 16 == 8` on function entry):** GCC/Clang/Zig SSE2 instructions (`movaps`) immediately `#GP` if `RSP` is misaligned by 8 bytes! `crt0_64.s` MUST ensure `RSP % 16 == 0` right before `call main` (so `main` sees `RSP % 16 == 8`).
2. **SSE2 & `FXSAVE` Across V86 Bounces:** Always set `CR4.OSFXSR = 1` + `CR4.OSXMMEXCPT = 1` before Ring-3 entry, and save/restore `XMM0..XMM15` (512-byte 16-byte-aligned `FXSAVE` buffer per AP) across any `MON64` → `MON32`/V86 bounce!
3. **Zero-Regressions on 32-Bit Hardware (`qemu-system-i386`):** Every change in `blobs.asm`, `mon32.asm`, and `CMDINT38.A` must be tested on **both** `qemu-system-i386` (confirming `has_lm == 0`, `.386`/`.CMD`/`.EXE` unaffected, `PROG.X64` prints `64-bit execution not supported`) **and** `qemu-system-x86_64`!
4. **Canonical Low-Half Validation:** In `MON64` `INT 0x30` / `SYSCALL`, always validate that every Ring-3 pointer argument falls strictly within `[0x1000, 0x1100)` (Base Page) or `[0x400000, 0x400000 + tpa_size)` before dereferencing in Ring-0—never let a buggy `.X64` app read/write `0xFFFF_8000...` kernel memory!
5. **16-Bit Binary Size Budgets & Memory Map Hygiene:** Run `pcsmp/build.sh` size checks after every kernel edit (masters `<= 61440 B`; `SMPMAIN <= 57344 B`, because it runs at `0x60000`, below the AP start code at `0x6F000`; `OSSLAVES <= 131072 B`); keep `TASM` symbols `<= 6` characters in all `pcsmp/*.A` files; keep the `0x70000` IPC block and `0x140000..0x16FFFF` IP RX ring collision-free (allocating `v > 11` vslave rings/tables/RAM in extended memory via `E820`, independent of `NMBSVC`).
6. **Gating Test & Small-PR Discipline:** Every PR must pass the multi-AP stress and reset test (`smptest.py`) from `PLAN_MULTITASKING_TCPIP.md` on both `qemu-system-i386` and `qemu-system-x86_64`, changing nothing on machines that do not run `.X64`.
