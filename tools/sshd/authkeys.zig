//! `AUTHKEYS.SYS`: who may log on over SSH with a key. As in TCPIPS.386, each line has a
//! user id and then a public key as `ssh-keygen` writes it into its `.pub` file:
//!
//!     userid ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAA... comment
//!
//! A user may have several lines. Empty lines and those that start with # or ; do not
//! count. Only Ed25519 keys work, and options before the key do not, so a line with
//! something else there is ignored. The user must also be in `USERID.SYS`.

const std = @import("std");
const hostkey = @import("hostkey.zig");

const Line = struct { user: []const u8, key: [hostkey.KEY]u8 };

fn parse(line: []const u8) ?Line {
    var words = std.mem.tokenizeAny(u8, line, " \t\r");
    const user = words.next() orelse return null;
    if (user[0] == '#' or user[0] == ';') return null;
    if (!std.mem.eql(u8, words.next() orelse return null, "ssh-ed25519")) return null;
    const code = words.next() orelse return null;
    const decoder = std.base64.standard.Decoder;
    var blob: [64]u8 = undefined;
    const len = decoder.calcSizeForSlice(code) catch return null;
    if (len > blob.len) return null;
    decoder.decode(blob[0..len], code) catch return null;
    return .{ .user = user, .key = hostkey.publicOf(blob[0..len]) orelse return null };
}

/// Is `key` one of this user's? Capitals in the user id don't matter.
pub fn has(text: []const u8, user: []const u8, key: *const [hostkey.KEY]u8) bool {
    var found = false;
    // To the end, so that the time tells nothing.
    var lines = std.mem.splitScalar(u8, text, '\n');
    while (lines.next()) |raw| {
        const line = parse(raw) orelse continue;
        if (std.ascii.eqlIgnoreCase(line.user, user) and std.mem.eql(u8, &line.key, key)) found = true;
    }
    return found;
}

test "only the right key of the right user" {
    const t = std.testing;
    var pair = try hostkey.Pair.make(@splat(7));
    var other = try hostkey.Pair.make(@splat(8));
    var code: [68]u8 = undefined;
    _ = std.base64.standard.Encoder.encode(&code, &hostkey.publicBlob(&pair.public));
    var buf: [512]u8 = undefined;
    const text = try std.fmt.bufPrint(&buf, "# keys\r\n\r\nJoe ssh-ed25519 {s} joe@home\r\n;ann ssh-ed25519 {s}\r\n" ++
        "bob ssh-rsa {s}\r\ncarl ssh-ed25519 {s}\r\ndan ssh-ed25519\r\n eve\tssh-ed25519  {s}", .{ code, code, code, code[0..67], code });
    try t.expect(has(text, "JOE", &pair.public));
    try t.expect(has(text, "eve", &pair.public));
    try t.expect(!has(text, "JOE", &other.public));
    for ([_][]const u8{ "", "#", ";ann", "ann", "bob", "carl", "dan", "jo", "joe " }) |user| {
        try t.expect(!has(text, user, &pair.public));
    }
}
