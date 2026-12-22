//! Host tests of the FCB and `File` code against a one-file mock of `INT 0x30`.
//! Run: zig test -target x86-linux tdos386_test.zig   (32-bit, as on TurboDOS)

const std = @import("std");
const tdos = @import("tdos386.zig");
const expect = std.testing.expect;
const expectEqual = std.testing.expectEqual;
const expectError = std.testing.expectError;

const Mock = struct {
    data: [512]u8 = [_]u8{'x'} ** 512,
    len: u32 = 0,
    exact: bool = true,
    garbage: u32 = 0xDEADBEEF, // TDOS_GET_LEN answer when not exact
    read_rc: u32 = 0,
    set_len_rc: u32 = 0,
    close_rc: u32 = 0,
    size_rc: u32 = 0,
    writes: u32 = 0,
    deletes: u32 = 0,
    closes: u32 = 0,
    dma: usize = 0,
};
var m: Mock = .{};

fn call(func: u8, info: u32) u32 {
    const fcb: *tdos.Fcb = if (func == tdos.F_DMAOFF) undefined else @ptrFromInt(info);
    switch (func) {
        tdos.F_DMAOFF => m.dma = info,
        // Make the plain open/create paths run.
        tdos.TDOS_OPEN_LEN, tdos.TDOS_MAKE_LEN => return if (m.exact and func == tdos.TDOS_MAKE_LEN) 0 else 0xFFFF,
        tdos.F_OPEN => return 0,
        tdos.F_MAKE => m.len = 0,
        tdos.F_DELETE => m.deletes += 1,
        tdos.F_SIZE => {
            fcb.setRandomRecord(((m.len + 127) / 128) & 0xFFFF); // as FATMGR
            return m.size_rc;
        },
        tdos.TDOS_GET_LEN => fcb.setByteLen(if (m.exact) m.len else m.garbage),
        tdos.TDOS_SET_LEN => return m.set_len_rc,
        tdos.F_READRAND => {
            const dma: *[128]u8 = @ptrFromInt(m.dma);
            if (m.read_rc != 0) {
                @memset(dma, 0x55);
                return m.read_rc;
            }
            const off = fcb.getRandomRecord() * 128;
            @memcpy(dma, m.data[off..][0..128]);
        },
        tdos.F_WRITERAND => {
            const dma: *[128]u8 = @ptrFromInt(m.dma);
            const off = fcb.getRandomRecord() * 128;
            @memcpy(m.data[off..][0..128], dma);
            m.writes += 1;
        },
        tdos.F_CLOSE => {
            m.closes += 1;
            return m.close_rc;
        },
        else => unreachable,
    }
    return 0;
}

fn reset(mock: Mock) void {
    m = mock;
    tdos.test_bdos = &call;
}

test "Fcb.init accepts 8.3 and rejects longer names and wildcards" {
    const f = try tdos.Fcb.init("b:abcdefgh.txt");
    try expectEqual(@as(u8, 2), f.dr);
    try std.testing.expectEqualStrings("ABCDEFGH", &f.name);
    try std.testing.expectEqualStrings("TXT", &f.ext);
    _ = try tdos.Fcb.init("A.");
    for ([_][]const u8{ "abcdefghi", "a.text", "a.b.c", "a?.txt", "*.txt", "a.*", "a.t?t", "d/a", "d\\a", ".txt", "" }) |bad| {
        try expectError(error.InvalidFilename, tdos.Fcb.init(bad));
    }
}

test "delete with a wildcard never reaches F_DELETE" {
    reset(.{});
    try expectError(error.InvalidFilename, tdos.File.delete("*.*"));
    try expectError(error.InvalidFilename, tdos.File.create("A?.TXT"));
    try expectEqual(@as(u32, 0), m.deletes);
}

test "TDOS_GET_LEN is taken only inside the last record" {
    reset(.{ .len = 200 });
    var f = try tdos.File.open("A");
    try expectEqual(@as(u32, 200), f.byte_len);
    for ([_]u32{ 0, 1, 128, 257, 0xFFFFFFFF, 0xDEADBEEF }) |g| {
        reset(.{ .len = 200, .exact = false, .garbage = g });
        f = try tdos.File.open("A");
        try expectEqual(@as(u32, 256), f.byte_len);
        try expect(!f.exact_len_supported);
    }
    reset(.{ .len = 0, .exact = false, .garbage = 7 });
    f = try tdos.File.open("A");
    try expectEqual(@as(u32, 0), f.byte_len);
}

test "exact length of a file over 8 MB survives a 16-bit F_SIZE" {
    reset(.{ .len = 9_000_001 });
    const f = try tdos.File.open("A");
    try expectEqual(@as(u32, 9_000_001), f.byte_len);
}

test "open fails when F_SIZE fails" {
    reset(.{ .size_rc = 0xFF });
    try expectError(error.OpenFailed, tdos.File.open("A"));
    try expectEqual(@as(u32, 1), m.closes);
}

test "read: errors are reported, holes read as zeros" {
    reset(.{ .len = 200 });
    var f = try tdos.File.open("A");
    var buf: [200]u8 = undefined;
    for ([_]u32{ 1, 4 }) |rc| {
        m.read_rc = rc;
        try f.seek(0);
        try expectEqual(@as(usize, 200), try f.read(&buf));
        try expect(std.mem.allEqual(u8, &buf, 0));
    }
    for ([_]u32{ 0xFF, 6, 0xFFFF }) |rc| {
        m.read_rc = rc;
        try f.seek(0);
        try expectError(error.ReadError, f.read(&buf));
    }
}

test "write never writes back a record it failed to read" {
    reset(.{ .len = 200 });
    var f = try tdos.File.open("A");
    m.read_rc = 0xFF;
    try f.seek(5);
    try expectError(error.ReadError, f.write("yz"));
    try expectEqual(@as(u32, 0), m.writes);
    try expect(std.mem.allEqual(u8, &m.data, 'x'));
}

test "write over a hole zero-fills the rest of the record" {
    reset(.{ .len = 200 });
    var f = try tdos.File.open("A");
    m.read_rc = 1;
    try f.seek(1);
    _ = try f.write("y");
    try std.testing.expectEqualSlices(u8, &.{ 0, 'y', 0 }, m.data[0..3]);
}

test "close reports a failed length commit only where lengths are exact" {
    reset(.{ .set_len_rc = 0xFF });
    var f = try tdos.File.create("A");
    _ = try f.write("abc");
    try expectError(error.CloseFailed, f.close());
    try expectEqual(@as(u32, 1), m.closes);
    try expect(!f.is_open);

    reset(.{ .exact = false, .set_len_rc = 0xFF });
    f = try tdos.File.create("A");
    _ = try f.write("abc");
    try f.close();

    reset(.{ .close_rc = 0xFF });
    f = try tdos.File.create("A");
    try expectError(error.CloseFailed, f.close());
}
