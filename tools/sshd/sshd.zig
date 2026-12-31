//! `SSHD {port} {HOSTKEY.SYS}`: an SSH server for TurboDOS-Zig, on port 22 if none is
//! given. Users log on with their password from `USERID.SYS` or with a key from
//! `AUTHKEYS.SYS`, and get a session of their own. `ssh.c` has the protocol (wolfSSH), and
//! `src/user/remote/server.zig` of TurboDOS-Zig what this shares with `TELNETD`.

const std = @import("std");
const tdos = @import("libtdos");
const remote = @import("remote");
const authkeys = @import("authkeys.zig");
const hostkey = @import("hostkey.zig");

const io = tdos.io;
const logon = tdos.logon;
const socket = tdos.socket;
const Socket = socket.Socket;

const DEFAULT_PORT = 22;
/// After a wrong password, in milliseconds.
const PAUSE = 1000;
/// From connecting until the keys are agreed on, in milliseconds.
const KEY_TIME = 20_000;

/// What comes from the network is checked. A fault ends the program with this message in
/// its log, and the service manager starts it again.
pub const panic = std.debug.FullPanic(onPanic);

fn onPanic(message: []const u8, _: ?usize) noreturn {
    @branchHint(.cold);
    io.writeStr("SSHD: internal error: ");
    io.writeLine(message);
    _ = tdos.sys.pCode(2);
    tdos.sys.exit();
}

/// `ssh.h`.
const c = struct {
    const Ssh = opaque {};
    const NOTHING = 0;
    const SOME = 1;
    const WAIT = 0;
    const YES = 1;
    const NO = 2;
    const AGAIN = -1;
    const CLOSED = -2;

    extern fn ssh_host_key(seed: *const [32]u8, public: *const [32]u8) c_int;
    extern fn ssh_new(link: *Link) ?*Ssh;
    extern fn ssh_free(ssh: ?*Ssh) void;
    extern fn ssh_step(ssh: *Ssh) c_int;
    extern fn ssh_keyed(ssh: *const Ssh) c_int;
    extern fn ssh_shell(ssh: *const Ssh) c_int;
    extern fn ssh_window(ssh: *Ssh, cols: *c_uint, rows: *c_uint) c_int;
    extern fn ssh_read(ssh: *Ssh, to: [*]u8, len: c_uint) c_uint;
    extern fn ssh_write(ssh: *Ssh, from: [*]const u8, len: c_uint) c_uint;
    extern fn ssh_sending(ssh: *const Ssh) c_int;
    extern fn ssh_exit(ssh: *Ssh, status: c_int) void;
    extern fn ssh_disconnect(ssh: *Ssh) void;
};

const KEYS = "AUTHKEYSSYS";

/// `USERID.SYS` or `AUTHKEYS.SYS`, only while somebody logs on.
var file_buf: [16384]u8 = undefined;

/// The last key exchange of somebody who had not logged on. The next one waits twice as
/// long as it took, so that strangers can't keep us busy all the time.
var exchange_end: u32 = 0;
var exchange_pause: u32 = 0;

const Link = struct {
    pub const NAME = "SSHD";
    pub const TITLE = "SSH";

    s: Socket,
    ssh: *c.Ssh,
    since: u32,
    state: enum {
        /// Before the first key exchange.
        new,
        keyed,
        /// The last words are on their way.
        finishing,
        /// There is nothing more to do but send `out`.
        over,
    },
    /// `ssh_step` had something to do the last time.
    more: bool,
    /// When a password was wrong. The client hears it `PAUSE` later.
    wrong_since: ?u32,
    /// Who has logged on. With a key only when `proven`.
    user: ?tdos.users.User,
    proven: bool,
    /// For `User.command`, whose text is in `file_buf`, and to type it.
    command: [128]u8,
    first_keys: [136]u8,
    cols: u16,
    rows: u16,
    /// For the user, not yet in packets.
    text: [remote.TEXT + 128]u8,
    text_len: usize,
    /// Packets for the network.
    out: [8192]u8,
    out_at: usize,
    out_len: usize,

    pub fn start(self: *Link, s: Socket) !void {
        self.s = s;
        self.since = remote.now();
        self.state = .new;
        self.more = true;
        self.wrong_since = null;
        self.user = null;
        self.proven = false;
        self.cols = 80;
        self.rows = 24;
        self.text_len = 0;
        self.out_at = 0;
        self.out_len = 0;
        self.ssh = c.ssh_new(self) orelse return error.NoMemory;
    }

    pub fn stop(self: *Link) void {
        c.ssh_free(self.ssh);
        std.crypto.secureZero(u8, &self.text);
        std.crypto.secureZero(u8, &self.first_keys);
    }

    /// Before its version a server may send other lines, and some clients show them.
    pub fn refuse(s: Socket) void {
        _ = s.send(remote.BUSY[2..], 0) catch {};
    }

    pub fn newSession(self: *Link) ?remote.NewSession {
        if (self.state != .keyed or c.ssh_shell(self.ssh) == 0) return null;
        const user = if (self.user) |*u| u else return null;
        if (!self.proven) return null;
        _ = self.takeSize();
        if (logon.findLog()) |where| {
            var now: tdos.sys.TdosTime = .{};
            _ = tdos.sys.tGet(&now);
            // Without the line in the log nobody gets in.
            if (!logon.append(where, &logon.entry(now, &user.name, user.number, true, "SSH"))) {
                io.writeLine("SSHD: cannot write SYSLOG.SYS");
                self.say("Unable to log on\r\n");
                self.finish();
                return null;
            }
        }
        var w: std.Io.Writer = .fixed(&self.first_keys);
        if (user.drive) |d| w.print("{c}:\r", .{'A' + @as(u8, d)}) catch unreachable;
        if (user.command.len > 0) w.print("{s}\r", .{user.command}) catch unreachable;
        return .{
            .options = .{
                .user = .{ .number = user.number, .privileged = user.privileged },
                .name = &user.name,
                .cols = self.cols,
                .rows = self.rows,
            },
            .first_keys = w.buffered(),
        };
    }

    fn mayExchange(self: *const Link) bool {
        return self.state != .new or remote.passed(exchange_end) >= exchange_pause;
    }

    fn isWaiting(self: *const Link) bool {
        return if (self.wrong_since) |t| remote.passed(t) < PAUSE else false;
    }

    pub fn wants(self: *const Link, _: bool) tdos.wait.Events {
        if (self.state == .over) return .{ .writable = true };
        if (self.isWaiting() or !self.mayExchange()) return .{ .writable = self.out_len > 0 };
        // More to do: a socket that can take something ends the wait at once.
        // While it has something to send, SSH takes nothing.
        const sending = c.ssh_sending(self.ssh) != 0;
        return .{ .readable = !self.more and !sending, .writable = self.out_len > 0 or self.more or sending };
    }

    pub fn canSay(self: *const Link) bool {
        return self.text_len == 0 and (self.state == .new or self.state == .keyed) and self.out_len < self.out.len / 2;
    }

    pub fn say(self: *Link, text: []const u8) void {
        const n = @min(text.len, self.text.len - self.text_len);
        @memcpy(self.text[self.text_len..][0..n], text[0..n]);
        self.text_len += n;
    }

    pub fn finish(self: *Link) void {
        if (self.state == .over) return;
        if (c.ssh_shell(self.ssh) != 0) {
            self.state = .finishing;
        } else {
            c.ssh_disconnect(self.ssh);
            self.state = .over;
        }
    }

    pub fn finished(self: *const Link) bool {
        return self.state == .over and self.out_len == 0;
    }

    fn flush(self: *Link) socket.Error!bool {
        if (self.out_len == 0) return false;
        const n = self.s.send(self.out[self.out_at..][0..self.out_len], 0) catch |err|
            return if (err == error.Again) false else err;
        self.out_at += n;
        self.out_len -= n;
        if (self.out_len == 0) self.out_at = 0;
        return true;
    }

    pub fn pump(self: *Link) socket.Error!bool {
        var some = try self.flush();
        if (self.state == .over) return if (self.out_len == 0) error.Reset else some;
        if (self.state == .new and remote.passed(self.since) > KEY_TIME) return error.Reset;
        if (!self.isWaiting() and self.mayExchange()) {
            const since = remote.now();
            const r = c.ssh_step(self.ssh);
            self.more = r == c.SOME;
            some = some or self.more;
            if (self.state == .new and c.ssh_keyed(self.ssh) != 0) {
                self.state = .keyed;
                exchange_end = remote.now();
                exchange_pause = 2 * (exchange_end -% since);
            }
            if (r != c.SOME and r != c.NOTHING) self.state = .over;
        }
        if (self.text_len > 0 and self.state != .over) {
            const n = c.ssh_write(self.ssh, &self.text, @intCast(self.text_len));
            self.text_len -= n;
            std.mem.copyForwards(u8, self.text[0..self.text_len], self.text[n..][0..self.text_len]);
            some = some or n > 0;
        }
        // Then the client closes the connection.
        if (self.state == .finishing and self.text_len == 0 and c.ssh_sending(self.ssh) == 0) c.ssh_exit(self.ssh, 0);
        return try self.flush() or some;
    }

    pub fn keys(self: *Link, buf: []u8, some: *bool) socket.Error!usize {
        const n = c.ssh_read(self.ssh, buf.ptr, @intCast(buf.len));
        // The client may send more now.
        if (n > 0) {
            some.* = true;
            self.more = true;
        }
        return n;
    }

    pub fn takeSize(self: *Link) ?remote.Size {
        var cols: c_uint = 0;
        var rows: c_uint = 0;
        if (c.ssh_window(self.ssh, &cols, &rows) == 0) return null;
        // A client without a window says 0.
        if (cols > 0 and cols <= 1000) self.cols = @intCast(cols);
        if (rows > 0 and rows <= 1000) self.rows = @intCast(rows);
        return .{ .cols = self.cols, .rows = self.rows };
    }

    /// The user is right. Whether that is enough depends on `proven`.
    fn accept(self: *Link, user: tdos.users.User, proven: bool) void {
        var u = user;
        const n = @min(u.command.len, self.command.len);
        @memcpy(self.command[0..n], u.command[0..n]);
        u.command = self.command[0..n];
        self.user = u;
        self.proven = proven;
    }
};

/// Nonsense from ssh.c or from the client doesn't get this far, but no user id is so long.
fn nameOf(user: [*]const u8, len: c_uint) ?[]const u8 {
    return if (len == 0 or len > 32) null else user[0..len];
}

export fn sshd_password(link: *Link, user: [*]const u8, user_len: c_uint, password: [*]const u8, len: c_uint) c_int {
    if (link.wrong_since) |t| {
        if (remote.passed(t) < PAUSE) return c.WAIT;
        link.wrong_since = null;
        return c.NO;
    }
    link.user = null;
    if (nameOf(user, user_len)) |name| if (len <= 128) {
        defer std.crypto.secureZero(u8, &file_buf);
        if (logon.readUsers(&file_buf)) |text| {
            const result = tdos.users.check(text, name, password[0..len]);
            // Nobody gets in from the network without a password.
            const found = tdos.users.find(text, name);
            if (result == .ok and found != null and found.?.has_password) {
                link.accept(result.ok, true);
                return c.YES;
            }
        } else io.writeLine("SSHD: cannot read USERID.SYS");
    };
    link.wrong_since = remote.now();
    return c.WAIT;
}

export fn sshd_key(link: *Link, user: [*]const u8, user_len: c_uint, key: *const [32]u8) c_int {
    link.user = null;
    const name = nameOf(user, user_len) orelse return c.NO;
    defer std.crypto.secureZero(u8, &file_buf);
    // Only beside USERID.SYS: more people may be able to write in library 0.
    const where = logon.findFile(logon.USERS) orelse return c.NO;
    if (!authkeys.has(logon.readFile(where, KEYS, &file_buf) orelse return c.NO, name, key)) return c.NO;
    const found = tdos.users.find(logon.readFile(where, logon.USERS, &file_buf) orelse return c.NO, name) orelse return c.NO;
    link.accept(found.user, false);
    return c.YES;
}

export fn sshd_signature(link: *Link, right: c_int) void {
    link.proven = right != 0 and link.user != null;
    if (!link.proven) link.user = null;
}

export fn sshd_receive(link: *Link, to: [*]u8, len: c_uint) c_int {
    const n = link.s.receive(to[0..@min(len, 8192)], 0) catch |err| return if (err == error.Again) c.AGAIN else c.CLOSED;
    return if (n == 0) c.CLOSED else @intCast(n);
}

export fn sshd_send(link: *Link, from: [*]const u8, len: c_uint) c_int {
    if (link.out_at > 0) {
        std.mem.copyForwards(u8, link.out[0..link.out_len], link.out[link.out_at..][0..link.out_len]);
        link.out_at = 0;
    }
    const n = @min(len, link.out.len - link.out_len);
    if (n == 0) return c.AGAIN;
    @memcpy(link.out[link.out_len..][0..n], from[0..n]);
    link.out_len += n;
    return @intCast(n);
}

export fn sshd_random(to: [*]u8, len: c_uint) c_int {
    tdos.random.fill(to[0..len]) catch return -1;
    return 0;
}

/// The name of a file as in an FCB. Null: it isn't one, or it has a drive or a directory.
fn fcbName(name: []const u8) ?[11]u8 {
    var out: [11]u8 = @splat(' ');
    const dot = std.mem.indexOfScalar(u8, name, '.') orelse name.len;
    const ext = name[@min(dot + 1, name.len)..];
    if (dot == 0 or dot > 8 or ext.len > 3) return null;
    _ = std.ascii.upperString(out[0..8], name[0..dot]);
    _ = std.ascii.upperString(out[8..11], ext);
    for (name, 0..) |ch, i| if (i != dot and !std.ascii.isAlphanumeric(ch) and ch != '-' and ch != '_') return null;
    return out;
}

/// The host key from the file, or a new one. It is never replaced: to the clients that
/// would look like another machine, which pretends to be this one.
fn loadHostKey(file: *const [11]u8, name: []const u8) ?hostkey.Pair {
    var buf: [hostkey.MAX_TEXT]u8 = undefined;
    defer std.crypto.secureZero(u8, &buf);
    // Beside USERID.SYS, where no other user can read it.
    const where = logon.findFile(logon.USERS) orelse {
        io.writeLine("SSHD: cannot read USERID.SYS");
        return null;
    };
    if (where != 0) {
        if (logon.fileExists(0, KEYS)) io.writeLine("SSHD: AUTHKEYS.SYS in library 0 doesn't count. Move it to USERID.SYS.");
        if (logon.fileExists(0, file)) {
            io.writeFmt("SSHD: the host key {s} is in library 0. Move it to USERID.SYS.\r\n", .{name});
            return null;
        }
    }
    if (logon.fileExists(where, file)) {
        const text = logon.readFile(where, file, &buf) orelse {
            io.writeFmt("SSHD: cannot read the host key {s}\r\n", .{name});
            return null;
        };
        return hostkey.parse(text) catch |err| {
            io.writeFmt("SSHD: cannot use the host key {s}: {s}\r\n", .{ name, hostkey.describe(err) });
            io.writeLine("It stays as it is. Repair it, or delete it for a new key.");
            return null;
        };
    }
    var random: [36]u8 = undefined;
    defer std.crypto.secureZero(u8, &random);
    tdos.random.fill(&random) catch unreachable; // it has just worked
    const pair = hostkey.Pair.make(random[0..32].*) catch return null;
    const text = hostkey.format(&pair, std.mem.readInt(u32, random[32..36], .little), &buf);
    if (!logon.createFile(where, file, "SSHD    $$$", text)) {
        io.writeFmt("SSHD: cannot write the host key {s}\r\n", .{name});
        return null;
    }
    io.writeFmt("SSHD: made a new host key {s}\r\n", .{name});
    return pair;
}

fn usage() usize {
    io.writeLine("Usage: SSHD {port} {host key file}");
    return 1;
}

export fn main() callconv(.c) usize {
    var tail_buf: [127]u8 = undefined;
    var rest = tdos.args.readTail(&tail_buf);
    var port: u16 = DEFAULT_PORT;
    var name: []const u8 = "HOSTKEY.SYS";
    var arg = tdos.args.nextToken(&rest);
    if (arg) |a| if (std.fmt.parseInt(u16, a, 10)) |n| {
        port = n;
        arg = tdos.args.nextToken(&rest);
    } else |err| if (err == error.Overflow) return usage();
    if (arg) |a| name = a;
    const file = fcbName(name) orelse return usage();
    if (port == 0 or tdos.args.nextToken(&rest) != null) return usage();

    var first: [1]u8 = undefined;
    tdos.random.fill(&first) catch {
        io.writeLine("SSHD: there are no random numbers. SSH isn't safe without them.");
        return 1;
    };
    var pair = loadHostKey(&file, name) orelse return 1;
    const ok = c.ssh_host_key(&pair.seed, &pair.public) != 0;
    pair.wipe();
    if (!ok) {
        io.writeLine("SSHD: cannot start wolfSSH");
        return 1;
    }
    io.writeFmt("SSHD: host key {s} (ED25519)\r\n", .{&hostkey.fingerprint(&pair.public)});
    return remote.Server(Link).run(port);
}
