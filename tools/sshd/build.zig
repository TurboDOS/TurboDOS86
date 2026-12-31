//! Builds SSHD.R64, SSHD.R32 and SSHD.X64 for TurboDOS-Zig. See README.md.
//!
//!     zig build -Dturbodos=/path/to/TurboDOS-Zig

const std = @import("std");

const Cpu = struct { ext: []const u8, query: std.Target.Query };

fn query(arch: std.Target.Cpu.Arch, model: *const std.Target.Cpu.Model) std.Target.Query {
    return .{ .cpu_arch = arch, .os_tag = .freestanding, .abi = .none, .cpu_model = .{ .explicit = model } };
}

/// The same as in build.zig of TurboDOS-Zig.
const CPUS = [_]Cpu{
    .{ .ext = "R64", .query = query(.riscv64, &std.Target.riscv.cpu.baseline_rv64) },
    .{ .ext = "R32", .query = query(.riscv32, &std.Target.riscv.cpu.baseline_rv32) },
    .{ .ext = "X64", .query = query(.x86_64, &std.Target.x86.cpu.x86_64) },
};

/// As in ../tcpip386/Makefile.
const CRYPT = [_][]const u8{
    "aes",       "asn",    "coding",     "curve25519", "ed25519",  "fe_operations", "ge_operations",
    "hash",      "hmac",   "kdf",        "memory",     "random",   "sha256",        "sha512",
    "signature", "sp_int", "wc_encrypt", "wc_port",    "wolfmath",
};
const WOLFSSH = [_][]const u8{ "internal", "io", "log", "misc", "ossh", "port", "ssh" };
const C_FLAGS = [_][]const u8{ "-std=gnu99", "-ffreestanding", "-fno-builtin", "-fno-strict-aliasing", "-DWOLFSSL_USER_SETTINGS" };
/// Not ours: no warnings, and no traps for what C leaves undefined.
const WOLF_FLAGS = C_FLAGS ++ .{ "-w", "-fno-sanitize=undefined" };

pub fn build(b: *std.Build) void {
    const tree = b.option(std.Build.LazyPath, "turbodos", "The source tree of TurboDOS-Zig (../../../TurboDOS-Zig)") orelse b.path("../../../TurboDOS-Zig");
    const wolf = b.option(std.Build.LazyPath, "wolf", "The sources that ../tcpip386/fetch-wolf.sh has fetched") orelse b.path("wolf-source");
    const wolfssl = wolf.path(b, "wolfssl");
    const wolfssh = wolf.path(b, "wolfssh");

    for (CPUS) |cpu| {
        const target = b.resolveTargetQuery(cpu.query);
        const x64 = cpu.query.cpu_arch == .x86_64;
        const libtdos = b.createModule(.{
            .root_source_file = tree.path(b, "src/user/libtdos/libtdos.zig"),
            .target = target,
            .optimize = .ReleaseSafe,
        });
        const remote = b.createModule(.{
            .root_source_file = tree.path(b, "src/user/remote/server.zig"),
            .target = target,
            .optimize = .ReleaseSafe,
            .imports = &.{.{ .name = "libtdos", .module = libtdos }},
        });
        const mod = b.createModule(.{
            .root_source_file = b.path("sshd.zig"),
            .target = target,
            .optimize = .ReleaseSafe,
            .strip = true,
            .imports = &.{ .{ .name = "libtdos", .module = libtdos }, .{ .name = "remote", .module = remote } },
        });
        for ([_]std.Build.LazyPath{
            b.path("wolf"), b.path("../tcpip386/wolf"), tree.path(b, "src/user/libtdos/include"),
            wolfssl,        wolfssh,                    tree.path(b, "src/arch/riscv"),
        }) |dir| mod.addIncludePath(dir);
        mod.addAssemblyFile(tree.path(b, if (x64) "src/user/x86_64/crt0.S" else "src/user/crt0.S"));
        mod.addCSourceFile(.{ .file = b.path("ssh.c"), .flags = &(C_FLAGS ++ .{ "-Wall", "-Wextra", "-Werror" }) });
        for ([_][]const u8{ "string", "ctype", "malloc" }) |name|
            mod.addCSourceFile(.{ .file = tree.path(b, b.fmt("src/user/libtdos/c/{s}.c", .{name})), .flags = &C_FLAGS });
        for (CRYPT) |name|
            mod.addCSourceFile(.{ .file = wolfssl.path(b, b.fmt("wolfcrypt/src/{s}.c", .{name})), .flags = &WOLF_FLAGS });
        for (WOLFSSH) |name|
            mod.addCSourceFile(.{ .file = wolfssh.path(b, b.fmt("src/{s}.c", .{name})), .flags = &WOLF_FLAGS });
        const exe = b.addExecutable(.{ .name = b.fmt("SSHD.{s}", .{cpu.ext}), .root_module = mod });
        exe.setLinkerScript(tree.path(b, if (x64) "src/user/x86_64/user.ld" else "src/user/user.ld"));
        exe.link_gc_sections = true;
        b.installArtifact(exe);
    }

    const tests = b.addTest(.{ .root_module = b.createModule(.{ .root_source_file = b.path("authkeys.zig"), .target = b.graph.host }) });
    b.step("test", "Test the files of keys on this machine").dependOn(&b.addRunArtifact(tests).step);
}
