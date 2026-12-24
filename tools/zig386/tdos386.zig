//! Freestanding Zig SDK for TurboDOS 86 `.386` (CP/M-386 Ring-3 flat 32-bit mode).
//! Compatible with Zig 0.13 and 0.14 on target `x86-freestanding` (`-mcpu=i386`).
//!
//! ABI:
//!   INT 0x30 with EAX = BDOS/TurboDOS function number (0..241),
//!   EDX = scalar parameter or flat 32-bit TPA pointer.
//!   Returns result in EAX.

const std = @import("std");
const builtin = @import("builtin");

// ---------------------------------------------------------------------------
// Calling convention compatibility (Zig 0.13 uses `.C`, Zig 0.14+ uses `.c`)
// ---------------------------------------------------------------------------

const has_lower_c = blk: {
    for (std.meta.fields(std.builtin.CallingConvention)) |f| {
        if (std.mem.eql(u8, f.name, "c")) break :blk true;
    }
    break :blk false;
};

pub const c_callconv: std.builtin.CallingConvention = if (has_lower_c) .c else .C;

// ---------------------------------------------------------------------------
// Standard CP/M & Concurrent DOS 386 BDOS function numbers (0..228)
// ---------------------------------------------------------------------------

pub const P_TERM: u8 = 0; // Exit to WARMST (does not return)
pub const C_READ: u8 = 1; // Read console character (echoed) -> AL
pub const C_WRITE: u8 = 2; // Write console character in DL
pub const A_READ: u8 = 3; // Read auxiliary character -> AL
pub const A_WRITE: u8 = 4; // Write auxiliary character in DL
pub const L_WRITE: u8 = 5; // Write list/printer character in DL
pub const C_RAWIO: u8 = 6; // Direct console I/O (0xFF=in, 0xFE=stat, else out)
pub const C_WRITESTR: u8 = 9; // Write '$'-terminated string at EDX
pub const C_READSTR: u8 = 10; // Buffered console read into [maxlen, retlen, ...]
pub const C_STAT: u8 = 11; // Console status (0=none, non-zero=ready)
pub const S_BDOSVER: u8 = 12; // BDOS version (0x2022 = CP/M-386 / 2.2)
pub const DRV_ALLRESET: u8 = 13; // Reset all disk drives
pub const DRV_SET: u8 = 14; // Select drive 0..15 (A:..P:)
pub const F_OPEN: u8 = 15; // Open file via 36-byte FCB at EDX
pub const F_CLOSE: u8 = 16; // Close file via 36-byte FCB at EDX
pub const F_SFIRST: u8 = 17; // Search for first matching directory entry
pub const F_SNEXT: u8 = 18; // Search for next matching directory entry
pub const F_DELETE: u8 = 19; // Delete file(s) matching FCB at EDX
pub const F_READ: u8 = 20; // Sequential read 128-byte record to DMA
pub const F_WRITE: u8 = 21; // Sequential write 128-byte record from DMA
pub const F_MAKE: u8 = 22; // Create file via 36-byte FCB at EDX
pub const F_RENAME: u8 = 23; // Rename file (+0 old FCB, +16 new FCB)
pub const DRV_LOGINVEC: u8 = 24; // Return 16-bit login vector
pub const DRV_GET: u8 = 25; // Return current default drive (0..15)
pub const F_DMAOFF: u8 = 26; // Set 32-bit TPA DMA address (default 0x0080)
pub const DRV_SETRO: u8 = 28; // Set current drive read-only
pub const DRV_ROVEC: u8 = 29; // Return 16-bit read-only drive vector
pub const F_ATTRIB: u8 = 30; // Set file attributes (F1'=R/O, F2'=SYS, F3'=ARC)
pub const DRV_DPB: u8 = 31; // Copy 16-byte DPB to buffer at EDX
pub const F_USERNUM: u8 = 32; // Get (0xFF) or set (0..31) user number
pub const F_READRAND: u8 = 33; // Random read 128-byte record (R0..R2) to DMA
pub const F_WRITERAND: u8 = 34; // Random write 128-byte record (R0..R2) from DMA
pub const F_SIZE: u8 = 35; // Compute file size in 128-byte records (R0..R2)
pub const F_RANDREC: u8 = 36; // Set random record field from sequential pos
pub const DRV_RESET: u8 = 37; // Reset drives in 16-bit mask
pub const F_WRITEZF: u8 = 40; // Write random with zero fill
pub const F_LOCK: u8 = 42; // C-42: Lock record at FCB R0..R2
pub const F_UNLOCK: u8 = 43; // C-43: Unlock record at FCB R0..R2
pub const DRV_SPACE: u8 = 46; // C-46: 24-bit free 128B records -> DMA[0..2]
pub const T_SET: u8 = 104; // T-9: Set system date/time (CdosDateTime *)
pub const T_GET: u8 = 105; // T-10: Get system date/time (CdosDateTime *)
pub const P_CODE: u8 = 108; // Get (0xFFFF) or set program return code
pub const P_DELAY: u8 = 141; // T-2: Delay in ticks (~50 Hz on APs; 0=yield)
pub const P_DISPATCH: u8 = 142; // T-2: Voluntary dispatcher yield
pub const P_CLI: u8 = 150; // T-18: Queue ASCIIZ command line (or 0 to cancel)
pub const S_OSVER: u8 = 163; // OS version word (0x2001 = CP/M-386)
pub const CON_CLEAR: u8 = 221; // Clear console screen (ANSI)
pub const MEM_LAYOUT: u8 = 228; // Fill 36-byte cpm_memlayout structure

// C-header-style aliases matching tdos386.h
pub const BDOS_F_LOCK: u8 = F_LOCK;
pub const BDOS_F_UNLOCK: u8 = F_UNLOCK;
pub const BDOS_DRV_SPACE: u8 = DRV_SPACE;
pub const BDOS_T_SET: u8 = T_SET;
pub const BDOS_T_GET: u8 = T_GET;
pub const BDOS_P_CODE: u8 = P_CODE;
pub const BDOS_P_DELAY: u8 = P_DELAY;
pub const BDOS_P_DISPATCH: u8 = P_DISPATCH;
pub const BDOS_P_CLI: u8 = P_CLI;
pub const BDOS_S_OSVER: u8 = S_OSVER;
pub const BDOS_CON_CLEAR: u8 = CON_CLEAR;
pub const BDOS_MEM_LAYOUT: u8 = MEM_LAYOUT;

// ---------------------------------------------------------------------------
// TurboDOS-386 extended function numbers (230..241, matching tdos386.h)
// ---------------------------------------------------------------------------

pub const TDOS_NODE_INFO: u8 = 230; // T-12: EDX = *TdosNodeInfo -> 0 ok / 0xFFFF err
pub const TDOS_ALLOC_INFO: u8 = 231; // T-19: EDX = *TdosAllocInfo -> 0 ok / 0xFFFF err
pub const TDOS_CHDIR: u8 = 232; // T-41 FATDIR BL=0: EDX = ASCIIZ path -> 0 ok
pub const TDOS_GETCWD: u8 = 233; // T-41 FATDIR BL=1: EDX = *TdosCwd -> 0 ok
pub const TDOS_MKDIR: u8 = 234; // T-41 FATDIR BL=3: EDX = ASCIIZ path -> 0 ok
pub const TDOS_RMDIR: u8 = 235; // T-41 FATDIR BL=4: EDX = ASCIIZ path -> 0 ok
pub const TDOS_OPEN_LEN: u8 = 236; // T-44: Open file; CR=1 RO else RW; out CR..R2=len
pub const TDOS_MAKE_LEN: u8 = 237; // T-45: Create file with 32-bit byte length = 0
pub const TDOS_SET_LEN: u8 = 238; // T-48: Set 32-bit byte length from FCB[32..35]
pub const TDOS_GET_LEN: u8 = 239; // T-49: Read 32-bit byte length into FCB[32..35]
pub const TDOS_LOCK_RANGE: u8 = 240; // T-46/47: EDX = *TdosLockRange -> AL (0 ok)
pub const TDOS_USER_FUNC: u8 = 241; // T-41: EDX = *TdosRpcReq (local or remote RPC)

// T-41 routing byte (TdosRpcReq.route_ch)
pub const TDOS_ROUTE_LOCAL: u8 = 0x00;
pub const TDOS_ROUTE_NODE: u8 = 0xFE;
pub const TDOS_ROUTE_SERVER: u8 = 0xFF;

pub inline fn routeDrive(drv: u4) u8 {
    return 0x10 | @as(u8, drv);
}

pub inline fn routePrinter(ptr: u4) u8 {
    return 0x20 | @as(u8, ptr);
}

pub inline fn routeQueue(que: u4) u8 {
    return 0x30 | @as(u8, que);
}

// ---------------------------------------------------------------------------
// INT 0x30 System Call Primitive
// ---------------------------------------------------------------------------

/// Stands in for `INT 0x30` in host tests (`tdos386_test.zig`); unused otherwise.
pub var test_bdos: ?*const fn (u8, u32) u32 = null;

/// Execute a Ring-3 `INT 0x30` BDOS/TurboDOS call with `EAX = func`, `EDX = info`.
pub inline fn bdos(func: u8, info: u32) u32 {
    if (builtin.is_test) return test_bdos.?(func, info);
    return asm volatile ("int $0x30"
        : [ret] "={eax}" (-> u32)
        : [func] "{eax}" (@as(u32, func)),
          [info] "{edx}" (info)
        : "memory", "cc"
    );
}

/// Terminate the current `.386` program cleanly via `P_TERM` (`BDOS 0`).
pub fn exit() noreturn {
    _ = bdos(P_TERM, 0);
    while (true) {
        _ = bdos(P_TERM, 0);
    }
}

// ---------------------------------------------------------------------------
// ABI Data Structures (matching tdos386.h byte-for-byte)
// ---------------------------------------------------------------------------

/// Standard 36-byte CP/M / TurboDOS File Control Block.
pub const Fcb = extern struct {
    dr: u8 = 0, // +0: 0=default, 1..16=A:..P:
    name: [8]u8 = [_]u8{' '} ** 8, // +1..8: space-padded uppercase filename
    ext: [3]u8 = [_]u8{' '} ** 3, // +9..11: space-padded uppercase extension
    ex: u8 = 0, // +12: extent
    s1: u8 = 0, // +13: reserved
    s2: u8 = 0, // +14: extent high
    rc: u8 = 0, // +15: record count
    d: [16]u8 = [_]u8{0} ** 16, // +16..31: allocation map
    cr: u8 = 0, // +32: current record / byte 0 of 32-bit len
    r0: u8 = 0, // +33: random record low / byte 1 of 32-bit len
    r1: u8 = 0, // +34: random record mid / byte 2 of 32-bit len
    r2: u8 = 0, // +35: random record high / byte 3 of 32-bit len

    /// Parse an optional `X:` drive prefix and 8.3 filename into a clean FCB.
    /// Longer names and the wildcards `?` and `*` are `error.InvalidFilename`.
    pub fn init(path: []const u8) error{InvalidFilename}!Fcb {
        var fcb: Fcb = .{};
        var p = path;
        if (p.len >= 2 and p[1] == ':') {
            const d = toUpper(p[0]);
            if (d < 'A' or d > 'P') return error.InvalidFilename;
            fcb.dr = (d - 'A') + 1;
            p = p[2..];
        }
        if (p.len == 0) return error.InvalidFilename;

        var name_len: usize = 0;
        var i: usize = 0;
        while (i < p.len and p[i] != '.') : (i += 1) {
            if (!isNameChar(p[i]) or name_len == 8) return error.InvalidFilename;
            fcb.name[name_len] = toUpper(p[i]);
            name_len += 1;
        }
        if (name_len == 0) return error.InvalidFilename;

        if (i < p.len and p[i] == '.') {
            i += 1;
            var ext_len: usize = 0;
            while (i < p.len) : (i += 1) {
                if (!isNameChar(p[i]) or p[i] == '.' or ext_len == 3) return error.InvalidFilename;
                fcb.ext[ext_len] = toUpper(p[i]);
                ext_len += 1;
            }
        }
        return fcb;
    }

    pub fn setRandomRecord(self: *Fcb, rec: u32) void {
        self.r0 = @truncate(rec);
        self.r1 = @truncate(rec >> 8);
        self.r2 = @truncate(rec >> 16);
    }

    pub fn getRandomRecord(self: *const Fcb) u32 {
        return @as(u32, self.r0) | (@as(u32, self.r1) << 8) | (@as(u32, self.r2) << 16);
    }

    pub fn setByteLen(self: *Fcb, len: u32) void {
        self.cr = @truncate(len);
        self.r0 = @truncate(len >> 8);
        self.r1 = @truncate(len >> 16);
        self.r2 = @truncate(len >> 24);
    }

    pub fn getByteLen(self: *const Fcb) u32 {
        return @as(u32, self.cr) |
            (@as(u32, self.r0) << 8) |
            (@as(u32, self.r1) << 16) |
            (@as(u32, self.r2) << 24);
    }
};

/// 5-byte binary CP/M date/time structure (`T_GET` / `T_SET`).
/// Uses `align(1)` on `days` inside `extern struct` so `@sizeOf` is exactly 5 bytes.
pub const CdosDateTime = extern struct {
    days: u16 align(1) = 0, // +0: CP/M days since 31-Dec-1977 (1 = 1-Jan-1978)
    hour: u8 = 0, // +2: binary hours 0..23
    min: u8 = 0, // +3: binary minutes 0..59
    sec: u8 = 0, // +4: binary seconds 0..59
};

/// 8-byte TurboDOS node info (`TDOS_NODE_INFO` = 230).
pub const TdosNodeInfo = extern struct {
    origin: u16 = 0, // +0: TurboDOS origin number, 0 since 1.44
    unit: u16 = 0, // +2: TurboDOS unit number, 0 since 1.44
    version: u8 = 0, // +4: OS version (e.g. 0x14 = 1.4x)
    priv: u8 = 0, // +5: privilege flags (0x80 = privileged)
    rsvd: u16 = 0, // +6: reserved
};

/// 8-byte TurboDOS drive allocation info (`TDOS_ALLOC_INFO` = 231).
pub const TdosAllocInfo = extern struct {
    drv: u8 = 0xFF, // +0: in 0..15 (0xFF=current), out resolved 0..15
    blksiz: u8 = 0, // +1: block size code
    dirblks: u8 = 0, // +2: directory blocks
    rsvd: u8 = 0, // +3: reserved
    total_blks: u16 = 0, // +4: total allocation blocks
    free_blks: u16 = 0, // +6: free allocation blocks (0xFFFF if unknown)
};

/// 128-byte working directory response (`TDOS_GETCWD` = 233).
pub const TdosCwd = extern struct {
    drv: u8 = 0, // +0: in 0=default/1..16=A..P, out 1..16=A..P
    rsvd: [3]u8 = .{ 0, 0, 0 }, // +1..3
    path: [124]u8 = [_]u8{0} ** 124, // +4: NUL-terminated path
};

/// 16-byte byte-range lock request (`TDOS_LOCK_RANGE` = 240).
pub const TdosLockRange = extern struct {
    fcb_ptr: u32 = 0, // +0: Ring-3 pointer to opened 36-byte FCB
    offset: u32 = 0, // +4: 32-bit byte offset
    length: u32 = 0, // +8: 32-bit byte length
    unlock: u32 = 0, // +12: 0 = lock (T-46), non-zero = unlock (T-47)
};

/// 20-byte `T-41` user-defined function RPC descriptor (`TDOS_USER_FUNC` = 241).
pub const TdosRpcReq = extern struct {
    route_ch: u8 = 0, // +0: CH routing byte (TDOS_ROUTE_*)
    func_bl: u8 = 0, // +1: BL function # (0 = lookup 8B module name in buf)
    arg_bh: u8 = 0, // +2: BH extra user argument
    rsvd: u8 = 0, // +3: reserved
    dx: u16 = 0, // +4: DX input (or 16-bit node addr if route_ch==0xFE)
    ax_out: u16 = 0, // +6: returned AX
    bx_out: u16 = 0, // +8: returned BX
    cx_out: u16 = 0, // +10: returned CX
    dx_out: u16 = 0, // +12: returned DX
    rsvd2: u16 = 0, // +14: reserved
    buf_ptr: u32 = 0, // +16: optional Ring-3 ptr to 128-byte buffer (0=none)
};

comptime {
    std.debug.assert(@sizeOf(Fcb) == 36);
    std.debug.assert(@offsetOf(Fcb, "cr") == 32);
    std.debug.assert(@offsetOf(Fcb, "r0") == 33);
    std.debug.assert(@offsetOf(Fcb, "r1") == 34);
    std.debug.assert(@offsetOf(Fcb, "r2") == 35);

    std.debug.assert(@sizeOf(CdosDateTime) == 5);
    std.debug.assert(@offsetOf(CdosDateTime, "days") == 0);
    std.debug.assert(@offsetOf(CdosDateTime, "hour") == 2);
    std.debug.assert(@offsetOf(CdosDateTime, "min") == 3);
    std.debug.assert(@offsetOf(CdosDateTime, "sec") == 4);

    std.debug.assert(@sizeOf(TdosNodeInfo) == 8);
    std.debug.assert(@sizeOf(TdosAllocInfo) == 8);
    std.debug.assert(@sizeOf(TdosCwd) == 128);
    std.debug.assert(@sizeOf(TdosLockRange) == 16);
    std.debug.assert(@sizeOf(TdosRpcReq) == 20);
    std.debug.assert(@offsetOf(TdosRpcReq, "dx") == 4);
    std.debug.assert(@offsetOf(TdosRpcReq, "ax_out") == 6);
    std.debug.assert(@offsetOf(TdosRpcReq, "buf_ptr") == 16);
}

// ---------------------------------------------------------------------------
// Console I/O & GenericWriter
// ---------------------------------------------------------------------------

/// Write a single byte to the console, expanding `\n` to `\r\n`.
pub fn putChar(c: u8) void {
    if (c == '\n') _ = bdos(C_WRITE, '\r');
    _ = bdos(C_WRITE, c);
}

/// Write a byte slice to the console, expanding `\n` to `\r\n`.
pub fn writeStr(s: []const u8) void {
    for (s) |c| {
        putChar(c);
    }
}

pub const ConsoleWriteError = error{};
pub const ConsoleWriter = std.io.GenericWriter(void, ConsoleWriteError, consoleWriteFn);

fn consoleWriteFn(_: void, bytes: []const u8) ConsoleWriteError!usize {
    writeStr(bytes);
    return bytes.len;
}

/// Return a `std.io.GenericWriter` targeting the TurboDOS console.
pub fn consoleWriter() ConsoleWriter {
    return .{ .context = {} };
}

// ---------------------------------------------------------------------------
// Base Page Command Tail (TPA 0x0080) & Argument Iterator
// ---------------------------------------------------------------------------

/// Return the raw command tail slice from CP/M-386 Base Page (`0x0080` length, `0x0081..` text).
/// Note: `0x0080..0x00FF` is also the default BDOS DMA buffer until `F_DMAOFF` is changed;
/// read or copy `cmdTail()` before issuing raw BDOS calls that use the default DMA.
pub fn cmdTail() []const u8 {
    const bp: [*]const volatile u8 = @ptrFromInt(0x00000080);
    const len: usize = @min(@as(usize, bp[0]), 125);
    const tail: [*]const u8 = @ptrFromInt(0x00000081);
    return tail[0..len];
}

/// Zero-allocation whitespace-splitting iterator over the CP/M-386 command tail.
pub const ArgIterator = struct {
    buf: []const u8,
    pos: usize = 0,

    pub fn init() ArgIterator {
        return .{ .buf = cmdTail() };
    }

    pub fn fromSlice(tail: []const u8) ArgIterator {
        return .{ .buf = tail };
    }

    pub fn next(self: *ArgIterator) ?[]const u8 {
        while (self.pos < self.buf.len and (self.buf[self.pos] == ' ' or self.buf[self.pos] == '\t')) {
            self.pos += 1;
        }
        if (self.pos >= self.buf.len) return null;
        const start = self.pos;
        while (self.pos < self.buf.len and self.buf[self.pos] != ' ' and self.buf[self.pos] != '\t') {
            self.pos += 1;
        }
        return self.buf[start..self.pos];
    }
};

// ---------------------------------------------------------------------------
// Linker BSS / Heap Helpers & Entry-Point Mixin
// ---------------------------------------------------------------------------

/// Symbols synthesized by `tlink86` marking the `.bss` range inside the 2 MB TPA.
pub extern var __bss_start: u8;
pub extern var _end: u8;

/// Top of free application heap below the 64 KB Ring-3 stack (`0x001F0000..0x001FFFF0`).
pub const HEAP_TOP: usize = 0x001E8000;

/// Zero-initialize `[__bss_start .. _end)` using volatile stores.
pub fn zeroBss() void {
    const start = @intFromPtr(&__bss_start);
    const end = @intFromPtr(&_end);
    if (end <= start) return;
    const ptr: [*]volatile u8 = @ptrFromInt(start);
    var i: usize = 0;
    const len = end - start;
    while (i < len) : (i += 1) {
        ptr[i] = 0;
    }
}

/// Return the free TPA slice `[_end .. 0x001E8000)` suitable for `std.heap.FixedBufferAllocator`.
pub fn heapSlice() []u8 {
    const start = @intFromPtr(&_end);
    if (start >= HEAP_TOP) {
        const empty: [*]u8 = @ptrFromInt(HEAP_TOP);
        return empty[0..0];
    }
    const ptr: [*]u8 = @ptrFromInt(start);
    return ptr[0..(HEAP_TOP - start)];
}

/// Export `_start` in `.text._start`, zero BSS, run `mainFn()`, and exit via `P_TERM`.
/// Invoke from a top-level `comptime` block: `comptime { tdos.exportStart(main); }`.
pub fn exportStart(comptime mainFn: anytype) void {
    const S = struct {
        export fn _start() linksection(".text._start") callconv(c_callconv) noreturn {
            zeroBss();
            if (@TypeOf(mainFn) == fn () void) {
                mainFn();
                exit();
            } else if (@TypeOf(mainFn) == fn () noreturn) {
                mainFn();
            } else {
                mainFn() catch |err| {
                    writeStr("Unhandled error: ");
                    writeStr(@errorName(err));
                    putChar('\n');
                };
                exit();
            }
        }

        // Freestanding memory intrinsics in case LLVM lowers `std` slice ops to libc calls.
        export fn memcpy(dst: [*]u8, src: [*]const u8, n: usize) callconv(c_callconv) [*]u8 {
            const vd: [*]volatile u8 = dst;
            var i: usize = 0;
            while (i < n) : (i += 1) {
                vd[i] = src[i];
            }
            return dst;
        }

        export fn memset(dst: [*]u8, c: c_int, n: usize) callconv(c_callconv) [*]u8 {
            const vd: [*]volatile u8 = dst;
            const b: u8 = @truncate(@as(c_uint, @bitCast(c)));
            var i: usize = 0;
            while (i < n) : (i += 1) {
                vd[i] = b;
            }
            return dst;
        }

        export fn memmove(dst: [*]u8, src: [*]const u8, n: usize) callconv(c_callconv) [*]u8 {
            const vd: [*]volatile u8 = dst;
            const d_addr = @intFromPtr(dst);
            const s_addr = @intFromPtr(src);
            if (d_addr < s_addr) {
                var i: usize = 0;
                while (i < n) : (i += 1) {
                    vd[i] = src[i];
                }
            } else if (d_addr > s_addr) {
                var i: usize = n;
                while (i > 0) {
                    i -= 1;
                    vd[i] = src[i];
                }
            }
            return dst;
        }
    };
    _ = &S._start;
    _ = &S.memcpy;
    _ = &S.memset;
    _ = &S.memmove;
}

// ---------------------------------------------------------------------------
// High-Level System Queries & Helpers
// ---------------------------------------------------------------------------

pub fn getBdosVersion() u16 {
    return @truncate(bdos(S_BDOSVER, 0));
}

pub fn getOsVersion() u16 {
    return @truncate(bdos(S_OSVER, 0));
}

pub fn getCurrentDrive() u8 {
    return @truncate(bdos(DRV_GET, 0));
}

pub fn getNodeInfo() ?TdosNodeInfo {
    var info: TdosNodeInfo = .{};
    if ((bdos(TDOS_NODE_INFO, @intFromPtr(&info)) & 0xFFFF) != 0) return null;
    return info;
}

pub fn getAllocInfo(drv: u8) ?TdosAllocInfo {
    var info: TdosAllocInfo = .{ .drv = drv };
    if ((bdos(TDOS_ALLOC_INFO, @intFromPtr(&info)) & 0xFFFF) != 0) return null;
    return info;
}

pub fn getTime() ?CdosDateTime {
    var dt: CdosDateTime = .{};
    if ((bdos(T_GET, @intFromPtr(&dt)) & 0xFFFF) != 0) return null;
    return dt;
}

pub fn setTime(dt: *const CdosDateTime) bool {
    return (bdos(T_SET, @intFromPtr(dt)) & 0xFFFF) == 0;
}

pub fn delay(ticks: u16) void {
    _ = bdos(P_DELAY, ticks);
}

pub fn yield() void {
    _ = bdos(P_DISPATCH, 0);
}

pub fn chdir(path_z: [*:0]const u8) bool {
    return (bdos(TDOS_CHDIR, @intFromPtr(path_z)) & 0xFF) == 0;
}

pub fn mkdir(path_z: [*:0]const u8) bool {
    return (bdos(TDOS_MKDIR, @intFromPtr(path_z)) & 0xFF) == 0;
}

pub fn rmdir(path_z: [*:0]const u8) bool {
    return (bdos(TDOS_RMDIR, @intFromPtr(path_z)) & 0xFF) == 0;
}

pub fn getcwd(drv: u8) ?TdosCwd {
    var cwd: TdosCwd = .{ .drv = drv };
    if ((bdos(TDOS_GETCWD, @intFromPtr(&cwd)) & 0xFF) != 0) return null;
    return cwd;
}

// ---------------------------------------------------------------------------
// Byte-Exact File Wrapper (Random I/O + TDOS_SET_LEN/TDOS_GET_LEN + F_SIZE)
// ---------------------------------------------------------------------------

pub const FileError = error{
    InvalidFilename,
    CreateFailed,
    OpenFailed,
    NotOpen,
    ReadOnly,
    ReadError,
    WriteError,
    CloseFailed,
    DeleteFailed,
};

/// Byte-exact file handle backed by CP/M random record I/O (`F_READRAND`/`F_WRITERAND`)
/// and TurboDOS `TDOS_SET_LEN` (238) / `TDOS_GET_LEN` (239) with `F_SIZE` (35) fallback.
pub const File = struct {
    fcb: Fcb = .{},
    dma: [128]u8 = [_]u8{0} ** 128,
    pos: u32 = 0,
    byte_len: u32 = 0,
    is_open: bool = false,
    writable: bool = false,
    dirty_len: bool = false,
    exact_len_supported: bool = false,

    /// Create (or overwrite) a file in read/write mode with initial length 0.
    pub fn create(path: []const u8) FileError!File {
        var del_fcb = try Fcb.init(path);
        _ = bdos(F_DELETE, @intFromPtr(&del_fcb));

        var file: File = .{};
        file.fcb = try Fcb.init(path);

        if ((bdos(TDOS_MAKE_LEN, @intFromPtr(&file.fcb)) & 0xFF) == 0) {
            file.fcb.cr = 0;
            file.is_open = true;
            file.writable = true;
            file.dirty_len = true;
            file.exact_len_supported = true;
            return file;
        }

        // Fallback to standard CP/M F_MAKE
        file.fcb = try Fcb.init(path);
        if ((bdos(F_MAKE, @intFromPtr(&file.fcb)) & 0xFF) == 0xFF) {
            return error.CreateFailed;
        }
        file.fcb.cr = 0;
        file.is_open = true;
        file.writable = true;
        return file;
    }

    /// Open an existing file in read/write mode.
    pub fn open(path: []const u8) FileError!File {
        return openInternal(path, false);
    }

    /// Open an existing file in read-only mode.
    pub fn openReadOnly(path: []const u8) FileError!File {
        return openInternal(path, true);
    }

    fn openInternal(path: []const u8, read_only: bool) FileError!File {
        var file: File = .{};
        file.fcb = try Fcb.init(path);
        file.fcb.cr = if (read_only) 1 else 0;

        if ((bdos(TDOS_OPEN_LEN, @intFromPtr(&file.fcb)) & 0xFF) == 0) {
            file.byte_len = file.fcb.getByteLen();
            file.fcb.cr = 0;
            file.is_open = true;
            file.writable = !read_only;
            file.exact_len_supported = true;
            return file;
        }

        // Fallback to standard CP/M F_OPEN + TDOS_GET_LEN / F_SIZE
        file.fcb = try Fcb.init(path);
        if ((bdos(F_OPEN, @intFromPtr(&file.fcb)) & 0xFF) == 0xFF) {
            return error.OpenFailed;
        }
        file.fcb.cr = 0;
        file.is_open = true;
        file.writable = !read_only;
        _ = file.refreshSize() catch {
            _ = bdos(F_CLOSE, @intFromPtr(&file.fcb));
            return error.OpenFailed;
        };
        return file;
    }

    /// Length from `F_SIZE`, refined by `TDOS_GET_LEN`. Drives without exact
    /// lengths can answer the latter with uninitialized bytes, so it counts only
    /// if it ends in the last 128-byte record. FATMGR's `F_SIZE` keeps only the
    /// low 16 bits of the record count for files of 8 MB and more.
    fn refreshSize(self: *File) FileError!u32 {
        var sz_fcb = self.fcb;
        sz_fcb.cr = 0;
        sz_fcb.setRandomRecord(0);
        if ((bdos(F_SIZE, @intFromPtr(&sz_fcb)) & 0xFF) != 0) return error.ReadError;
        const recs = sz_fcb.getRandomRecord();
        const max: u32 = recs *| 128;

        var tmp = self.fcb;
        tmp.setByteLen(0);
        if ((bdos(TDOS_GET_LEN, @intFromPtr(&tmp)) & 0xFF) == 0) {
            const len = tmp.getByteLen();
            const need = (len >> 7) + @intFromBool((len & 127) != 0);
            if (need == recs or (need > 0xFFFF and (need & 0xFFFF) == recs)) {
                self.byte_len = len;
                self.exact_len_supported = true;
                return len;
            }
        }
        self.byte_len = max;
        return max;
    }

    /// Read record `rec` into `dma`. A never-written record (result 1 or 4)
    /// reads as zeros.
    fn readRecord(self: *File, rec: u32) FileError!void {
        self.fcb.setRandomRecord(rec);
        switch (bdos(F_READRAND, @intFromPtr(&self.fcb)) & 0xFF) {
            0 => {},
            1, 4 => zeroBytes(&self.dma),
            else => return error.ReadError,
        }
    }

    /// Return the exact file length in bytes (queries `TDOS_GET_LEN` with `F_SIZE` fallback).
    pub fn size(self: *File) FileError!u32 {
        if (!self.is_open) return error.NotOpen;
        if (self.dirty_len) return self.byte_len;
        return self.refreshSize();
    }

    /// Seek to an absolute 32-bit byte offset.
    pub fn seek(self: *File, offset: u32) FileError!void {
        if (!self.is_open) return error.NotOpen;
        self.pos = offset;
    }

    pub fn tell(self: *const File) u32 {
        return self.pos;
    }

    /// Read up to `buf.len` bytes starting at the current file offset.
    pub fn read(self: *File, buf: []u8) FileError!usize {
        if (!self.is_open) return error.NotOpen;
        if (buf.len == 0 or self.pos >= self.byte_len) return 0;

        const avail: usize = @intCast(self.byte_len - self.pos);
        const to_read: usize = @min(buf.len, avail);
        _ = bdos(F_DMAOFF, @intFromPtr(&self.dma));

        var done: usize = 0;
        while (done < to_read) {
            const rec: u32 = self.pos >> 7;
            const rec_off: usize = @intCast(self.pos & 127);
            const chunk: usize = @min(to_read - done, 128 - rec_off);

            try self.readRecord(rec);
            copyBytes(buf[done .. done + chunk], self.dma[rec_off .. rec_off + chunk]);
            done += chunk;
            self.pos += @intCast(chunk);
        }
        return done;
    }

    /// Write `data` starting at the current file offset (performing read-modify-write on partial records).
    pub fn write(self: *File, data: []const u8) FileError!usize {
        if (!self.is_open) return error.NotOpen;
        if (!self.writable) return error.ReadOnly;
        if (data.len == 0) return 0;

        _ = bdos(F_DMAOFF, @intFromPtr(&self.dma));

        var done: usize = 0;
        while (done < data.len) {
            const rec: u32 = self.pos >> 7;
            const rec_off: usize = @intCast(self.pos & 127);
            const chunk: usize = @min(data.len - done, 128 - rec_off);

            if (rec_off != 0 or chunk < 128) {
                if ((rec << 7) < self.byte_len) {
                    try self.readRecord(rec);
                } else {
                    zeroBytes(&self.dma);
                }
            }
            copyBytes(self.dma[rec_off .. rec_off + chunk], data[done .. done + chunk]);

            self.fcb.setRandomRecord(rec);
            if ((bdos(F_WRITERAND, @intFromPtr(&self.fcb)) & 0xFF) != 0) {
                return error.WriteError;
            }
            done += chunk;
            self.pos += @intCast(chunk);
            if (self.pos > self.byte_len) {
                self.byte_len = self.pos;
                self.dirty_len = true;
            }
        }
        return done;
    }

    /// Write all bytes in `data`.
    pub fn writeAll(self: *File, data: []const u8) FileError!void {
        var off: usize = 0;
        while (off < data.len) {
            const n = try self.write(data[off..]);
            if (n == 0) return error.WriteError;
            off += n;
        }
    }

    /// Lock or unlock a byte range via `TDOS_LOCK_RANGE` (240).
    pub fn lockRange(self: *File, offset: u32, length: u32, unlock: bool) bool {
        if (!self.is_open) return false;
        var req: TdosLockRange = .{
            .fcb_ptr = @intFromPtr(&self.fcb),
            .offset = offset,
            .length = length,
            .unlock = if (unlock) 1 else 0,
        };
        return (bdos(TDOS_LOCK_RANGE, @intFromPtr(&req)) & 0xFF) == 0;
    }

    /// Commit exact byte length (`TDOS_SET_LEN` 238, if modified) and close the file (`F_CLOSE`).
    /// `error.CloseFailed` if either fails; a drive without exact lengths may
    /// refuse the commit without error. The handle is closed in all cases.
    pub fn close(self: *File) FileError!void {
        if (!self.is_open) return;
        var commit_failed = false;
        if (self.writable and self.dirty_len) {
            self.fcb.setByteLen(self.byte_len);
            if ((bdos(TDOS_SET_LEN, @intFromPtr(&self.fcb)) & 0xFF) == 0) {
                self.exact_len_supported = true;
            } else {
                commit_failed = self.exact_len_supported;
            }
            self.dirty_len = false;
        }
        const rc = bdos(F_CLOSE, @intFromPtr(&self.fcb)) & 0xFF;
        self.is_open = false;
        if (rc == 0xFF or commit_failed) return error.CloseFailed;
    }

    /// Delete a file by CP/M 8.3 name via `F_DELETE`.
    pub fn delete(path: []const u8) FileError!void {
        var fcb = try Fcb.init(path);
        if ((bdos(F_DELETE, @intFromPtr(&fcb)) & 0xFF) == 0xFF) {
            return error.DeleteFailed;
        }
    }
};

// ---------------------------------------------------------------------------
// TurboDOS T-41 User-Defined Function RPC (Function 241)
// ---------------------------------------------------------------------------

/// Invoke `TDOS_USER_FUNC` (241) with a caller-populated `TdosRpcReq`.
pub fn userFuncRaw(req: *TdosRpcReq) u16 {
    return @truncate(bdos(TDOS_USER_FUNC, @intFromPtr(req)));
}

/// Invoke a `T-41` User-Defined Function on a target node (`0` = local, `0xFFFF` = default server,
/// or explicit 16-bit network node address such as `0x0200` BSP / `0x0202` AP2).
pub fn userFunc(dest_node: u16, tfunc: u8, arg_bh: u8, buf: ?*[128]u8) TdosRpcReq {
    const route = if (dest_node == 0)
        TDOS_ROUTE_LOCAL
    else if (dest_node == 0xFFFF)
        TDOS_ROUTE_SERVER
    else
        TDOS_ROUTE_NODE;
    const dx_in: u16 = if (route == TDOS_ROUTE_NODE) dest_node else 0;
    return userFuncRouted(route, tfunc, arg_bh, dx_in, buf);
}

/// Invoke a `T-41` User-Defined Function with an explicit `route_ch` (`TDOS_ROUTE_*`) and `dx_in`.
pub fn userFuncRouted(
    route_ch: u8,
    tfunc: u8,
    arg_bh: u8,
    dx_in: u16,
    buf: ?*[128]u8,
) TdosRpcReq {
    var req: TdosRpcReq = .{
        .route_ch = route_ch,
        .func_bl = tfunc,
        .arg_bh = arg_bh,
        .dx = dx_in,
        .buf_ptr = if (buf) |b| @intFromPtr(b) else 0,
    };
    _ = bdos(TDOS_USER_FUNC, @intFromPtr(&req));
    return req;
}

/// Look up an 8-byte space-padded `USRSUP` module name (`func_bl = 0`), returning its base
/// function number (`1..255`), or `0` if the module is not registered on the target node.
pub fn lookupUserModule(dest_node: u16, name8: *const [8]u8) u8 {
    var buf: [128]u8 = [_]u8{0} ** 128;
    copyBytes(buf[0..8], name8);
    const req = userFunc(dest_node, 0, 0, &buf);
    if (req.ax_out == 0xFFFF) return 0;
    return @truncate(req.ax_out);
}

// ---------------------------------------------------------------------------
// Internal Byte Utilities
// ---------------------------------------------------------------------------

fn isNameChar(c: u8) bool {
    return switch (c) {
        '/', '\\', '?', '*' => false,
        else => true,
    };
}

fn toUpper(c: u8) u8 {
    return if (c >= 'a' and c <= 'z') c - 32 else c;
}

fn zeroBytes(dst: []u8) void {
    for (dst) |*b| b.* = 0;
}

fn copyBytes(dst: []u8, src: []const u8) void {
    for (dst, src) |*d, s| d.* = s;
}
