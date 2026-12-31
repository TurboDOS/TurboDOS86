//! The Ed25519 host key of SSHD, in a private key file as OpenSSH writes it
//! ("openssh-key-v1", without a passphrase). So `ssh-keygen` can look at ours, and make
//! one for us:
//!
//!     ssh-keygen -t ed25519 -N "" -C "" -f HOSTKEY.SYS

const std = @import("std");
const Ed25519 = std.crypto.sign.Ed25519;
const base64 = std.base64.standard;

pub const KEY = 32;
/// Room for the longest file, with a comment.
pub const MAX_TEXT = 1024;

pub const Pair = struct {
    seed: [KEY]u8,
    public: [KEY]u8,

    pub fn make(seed: [KEY]u8) error{Unusable}!Pair {
        const pair = Ed25519.KeyPair.generateDeterministic(seed) catch return error.Unusable;
        return .{ .seed = seed, .public = pair.public_key.toBytes() };
    }

    pub fn wipe(self: *Pair) void {
        std.crypto.secureZero(u8, &self.seed);
    }
};

pub const Error = error{
    /// Damaged, or something else.
    NotAKey,
    HasPassphrase,
    NotEd25519,
};

pub fn describe(err: Error) []const u8 {
    return switch (err) {
        error.NotAKey => "it is damaged or not an OpenSSH private key",
        error.HasPassphrase => "it has a passphrase",
        error.NotEd25519 => "it is not an Ed25519 key",
    };
}

const BEGIN = "-----BEGIN OPENSSH PRIVATE KEY-----";
const END = "-----END OPENSSH PRIVATE KEY-----";
const MAGIC = "openssh-key-v1\x00";
const TYPE = "ssh-ed25519";
const PUBLIC_BLOB = 4 + TYPE.len + 4 + KEY;

pub fn publicBlob(public: *const [KEY]u8) [PUBLIC_BLOB]u8 {
    var blob: [PUBLIC_BLOB]u8 = undefined;
    var w: std.Io.Writer = .fixed(&blob);
    putString(&w, TYPE) catch unreachable;
    putString(&w, public) catch unreachable;
    return blob;
}

/// The public key in a blob, or null when it is of another type.
pub fn publicOf(blob: []const u8) ?[KEY]u8 {
    if (blob.len != PUBLIC_BLOB) return null;
    const public = blob[PUBLIC_BLOB - KEY ..][0..KEY];
    return if (std.mem.eql(u8, blob, &publicBlob(public))) public.* else null;
}

pub const FINGERPRINT = "SHA256:".len + base64.Encoder.calcSize(32) - 1;

/// As `ssh-keygen -l` and the clients show it.
pub fn fingerprint(public: *const [KEY]u8) [FINGERPRINT]u8 {
    var digest: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(&publicBlob(public), &digest, .{});
    var out: [FINGERPRINT]u8 = undefined;
    out[0..7].* = "SHA256:".*;
    _ = std.base64.standard_no_pad.Encoder.encode(out[7..], &digest);
    return out;
}

const Reader = struct {
    rest: []const u8,

    fn bytes(self: *Reader, n: usize) Error![]const u8 {
        if (n > self.rest.len) return error.NotAKey;
        defer self.rest = self.rest[n..];
        return self.rest[0..n];
    }

    fn number(self: *Reader) Error!u32 {
        return std.mem.readInt(u32, (try self.bytes(4))[0..4], .big);
    }

    fn string(self: *Reader) Error![]const u8 {
        return self.bytes(try self.number());
    }

    fn expect(self: *Reader, what: []const u8) Error!void {
        if (!std.mem.eql(u8, try self.string(), what)) return error.NotAKey;
    }
};

pub fn parse(text: []const u8) Error!Pair {
    if (!std.mem.startsWith(u8, text, BEGIN)) return error.NotAKey;
    const end = std.mem.indexOf(u8, text, END) orelse return error.NotAKey;
    if (std.mem.trim(u8, text[end + END.len ..], "\r\n\x1a").len != 0) return error.NotAKey;
    var blob: [MAX_TEXT]u8 = undefined;
    defer std.crypto.secureZero(u8, &blob);
    const decoder = std.base64.standard.decoderWithIgnore("\r\n");
    const len = decoder.decode(&blob, text[BEGIN.len..end]) catch return error.NotAKey;

    var r: Reader = .{ .rest = blob[0..len] };
    if (!std.mem.eql(u8, try r.bytes(MAGIC.len), MAGIC)) return error.NotAKey;
    if (!std.mem.eql(u8, try r.string(), "none")) return error.HasPassphrase;
    try r.expect("none");
    try r.expect("");
    if (try r.number() != 1) return error.NotAKey;
    const public = publicOf(try r.string()) orelse return error.NotEd25519;
    var in: Reader = .{ .rest = try r.string() };
    if (r.rest.len != 0 or try in.number() != try in.number()) return error.NotAKey;
    try in.expect(TYPE);
    try in.expect(&public);
    const both = try in.string();
    if (both.len != 2 * KEY or !std.mem.eql(u8, both[KEY..], &public)) return error.NotAKey;
    _ = try in.string(); // the comment
    for (in.rest, 1..) |c, i| if (c != @as(u8, @truncate(i))) return error.NotAKey;

    // Do the halves belong together?
    const pair = Pair.make(both[0..KEY].*) catch return error.NotAKey;
    if (!std.mem.eql(u8, &pair.public, &public)) return error.NotAKey;
    return pair;
}

fn putString(w: *std.Io.Writer, s: []const u8) !void {
    try w.writeInt(u32, @intCast(s.len), .big);
    try w.writeAll(s);
}

/// The text of the file. `check` is any random number.
pub fn format(pair: *const Pair, check: u32, out: *[MAX_TEXT]u8) []const u8 {
    return write(pair, check, out) catch unreachable; // there is always room
}

fn write(pair: *const Pair, check: u32, out: *[MAX_TEXT]u8) ![]const u8 {
    var blob: [512]u8 = undefined;
    defer std.crypto.secureZero(u8, &blob);
    var w: std.Io.Writer = .fixed(&blob);
    try w.writeAll(MAGIC);
    try putString(&w, "none");
    try putString(&w, "none");
    try putString(&w, "");
    try w.writeInt(u32, 1, .big);
    try putString(&w, &publicBlob(&pair.public));
    const length_at = w.end;
    try w.writeInt(u32, 0, .big);
    const private_at = w.end;
    try w.writeInt(u32, check, .big);
    try w.writeInt(u32, check, .big);
    try w.writeAll(&publicBlob(&pair.public));
    try w.writeInt(u32, 2 * KEY, .big);
    try w.writeAll(&pair.seed);
    try w.writeAll(&pair.public);
    try putString(&w, ""); // no comment
    var pad: u8 = 1;
    while ((w.end - private_at) % 8 != 0) : (pad += 1) try w.writeByte(pad);
    std.mem.writeInt(u32, blob[length_at..][0..4], @intCast(w.end - private_at), .big);

    var code: [base64.Encoder.calcSize(512)]u8 = undefined;
    defer std.crypto.secureZero(u8, &code);
    var rest = base64.Encoder.encode(&code, w.buffered());
    var text: std.Io.Writer = .fixed(out);
    try text.writeAll(BEGIN ++ "\n");
    while (rest.len > 0) {
        const n = @min(70, rest.len);
        try text.print("{s}\n", .{rest[0..n]});
        rest = rest[n..];
    }
    try text.writeAll(END ++ "\n");
    return text.buffered();
}

test "a key comes back as it was" {
    const t = std.testing;
    const pair = try Pair.make(@splat(7));
    var buf: [MAX_TEXT]u8 = undefined;
    const text = format(&pair, 0x12345678, &buf);
    try t.expectEqual(pair, try parse(text));
    // As a file with whole records, or one that went through an editor.
    var other: [2 * MAX_TEXT]u8 = undefined;
    const crlf = try std.fmt.bufPrint(&other, "{s}\r\n\x1a\x1a", .{text});
    try t.expectEqual(pair, try parse(crlf));
}

test "no damaged file is taken" {
    const t = std.testing;
    const pair = try Pair.make(@splat(7));
    var buf: [MAX_TEXT]u8 = undefined;
    const text = format(&pair, 0x12345678, &buf);
    for (0..text.len) |n| try t.expect(std.meta.isError(parse(text[0..n])) or n == text.len - 1);
    for (0..text.len - 1) |i| {
        var bad: [MAX_TEXT]u8 = buf;
        bad[i] = if (bad[i] == 'A') 'B' else 'A';
        try t.expect(std.meta.isError(parse(bad[0..text.len])));
    }
    try t.expectError(error.NotAKey, parse(""));
}
