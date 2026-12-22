//! Example TurboDOS 86 `.386` application using `tdos386.zig`.
//! Demonstrates console printing, OS/node queries, Base Page CLI args,
//! FixedBufferAllocator over `tdos.heapSlice()`, and byte-exact file I/O.

const std = @import("std");
const tdos = @import("tdos386.zig");

comptime {
    tdos.exportStart(main);
}

fn fail(out: tdos.ConsoleWriter, reason: []const u8) void {
    out.print("ZIG386_DEMO:FAIL {s}\n", .{reason}) catch {};
}

fn main() void {
    const out = tdos.consoleWriter();

    out.print("TurboDOS 86 Zig .386 SDK Demo\n", .{}) catch {};

    const bdos_ver = tdos.getBdosVersion();
    const os_ver = tdos.getOsVersion();
    out.print("BDOS ver: 0x{X:0>4}, OS ver: 0x{X:0>4}\n", .{ bdos_ver, os_ver }) catch {};

    if (tdos.getNodeInfo()) |ni| {
        out.print("Node: origin=0x{X:0>4} unit=0x{X:0>4} ver=0x{X:0>2} priv=0x{X:0>2}\n", .{
            ni.origin,
            ni.unit,
            ni.version,
            ni.priv,
        }) catch {};
    } else {
        fail(out, "node_info");
        return;
    }

    // Read command-line arguments from Base Page 0x0080
    out.print("Args:", .{}) catch {};
    var args = tdos.ArgIterator.init();
    var argc: usize = 0;
    while (args.next()) |arg| : (argc += 1) {
        out.print(" [{d}]=\"{s}\"", .{ argc, arg }) catch {};
    }
    if (argc == 0) {
        out.print(" (none)", .{}) catch {};
    }
    out.print("\n", .{}) catch {};

    // Initialize FixedBufferAllocator over free TPA heap [_end .. 0x001E8000)
    const heap = tdos.heapSlice();
    out.print("TPA heap: {d} bytes free\n", .{heap.len}) catch {};
    var fba = std.heap.FixedBufferAllocator.init(heap);
    const alloc = fba.allocator();

    const payload = "Zig-386 exact 37-byte file payload!\r\n";
    comptime {
        std.debug.assert(payload.len == 37);
    }

    const read_buf = alloc.alloc(u8, 128) catch {
        fail(out, "alloc");
        return;
    };
    defer alloc.free(read_buf);

    const test_name = "ZIGTEST.TXT";

    // 1. Create and write odd-length (37-byte) file
    {
        var wf = tdos.File.create(test_name) catch {
            fail(out, "create");
            return;
        };
        wf.writeAll(payload) catch {
            wf.close() catch {};
            fail(out, "write");
            return;
        };
        wf.close() catch {
            fail(out, "close_wr");
            return;
        };
    }

    // 2. Reopen, verify exact byte length and contents
    {
        var rf = tdos.File.open(test_name) catch {
            fail(out, "open");
            return;
        };
        const file_size = rf.size() catch {
            rf.close() catch {};
            fail(out, "size");
            return;
        };
        if (file_size != payload.len) {
            out.print("Expected {d} bytes, got {d}\n", .{ payload.len, file_size }) catch {};
            rf.close() catch {};
            tdos.File.delete(test_name) catch {};
            fail(out, "size_mismatch");
            return;
        }

        const n = rf.read(read_buf) catch {
            rf.close() catch {};
            fail(out, "read");
            return;
        };
        rf.close() catch {
            fail(out, "close_rd");
            return;
        };

        if (n != payload.len) {
            out.print("Expected read {d} bytes, got {d}\n", .{ payload.len, n }) catch {};
            tdos.File.delete(test_name) catch {};
            fail(out, "read_len");
            return;
        }
        if (!std.mem.eql(u8, read_buf[0..n], payload)) {
            tdos.File.delete(test_name) catch {};
            fail(out, "content_mismatch");
            return;
        }
    }

    // 3. Delete temporary test file
    tdos.File.delete(test_name) catch {
        fail(out, "delete");
        return;
    };

    out.print("ZIG386_DEMO:PASS\n", .{}) catch {};
}
