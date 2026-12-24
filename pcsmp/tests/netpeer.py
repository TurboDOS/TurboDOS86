"""netpeer.py - a host on the VM's private Ethernet, for smptest.py.

QEMU sends every frame of that network to our UDP port (PEER in run-serial.sh).
No privileges, and nothing leaves 127.0.0.1.
"""
import queue, random, socket, struct, threading, time

IPV4, ARP = 0x0800, 0x0806
BCAST = b'\xff' * 6

class Peer:
    mac = bytes.fromhex('020054440001')

    def __init__(self, port):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1 << 20)
        self.sock.bind(('127.0.0.1', port))
        self.port, self.qemu, self.got = port, ('127.0.0.1', port - 1), queue.Queue()
        self.tcp, self.arp_for = {}, None       # connections by our port; for them: answer ARP for this address
        self.behind = None
        threading.Thread(target=self.read, daemon=True).start()

    def read(self):
        """Read all the time: the traffic of the VM and tdfsd (0x88B5) comes here
        too, and would fill the socket and push out what is for us."""
        while True:
            f = self.sock.recv(2048)
            if self.behind and f[:6] != self.mac and f[12:14] != b'\x88\xb5': self.behind.sendto(f, self.behind_qemu)
            # TCP: for that connection only. Not in other tests: their frames have
            # random contents, some of which look like TCP
            if self.arp_for and f[12:14] == b'\x08\0' and f[23] == 6 and f[:6] == self.mac:
                c = self.tcp.get(struct.unpack('>H', f[36:38])[0])
                if c: c.got.put(f)
                continue
            if self.arp_for and f[12:14] == b'\x08\x06' and f[20:22] == b'\0\1' and f[38:42] == quad(self.arp_for):
                self.send(f[6:12], ARP, f[14:20] + b'\0\2' + self.mac + quad(self.arp_for) + f[22:32])
                continue
            if f[:6] in (self.mac, BCAST) and f[6:12] != self.mac and f[12:14] != b'\x88\xb5': self.got.put(f)

    def bridge(self, port):
        """Pass frames between the network and QEMU's user network, which sends
        to this UDP port (TELNET_PEER in run-serial.sh), but none of ours."""
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1 << 20)
        s.bind(('127.0.0.1', port))
        def back():
            while True: self.sock.sendto(s.recv(2048), self.qemu)
        self.behind_qemu, self.behind = ('127.0.0.1', port - 1), s
        threading.Thread(target=back, daemon=True).start()

    def lost(self):
        """Frames that the kernel dropped because we did not read in time."""
        for line in open('/proc/net/udp'):
            w = line.split()
            if w[1].endswith(f':{self.port:04X}'): return int(w[-1])

    def send(self, dst, kind, data):
        self.sock.sendto((dst + self.mac + struct.pack('>H', kind) + data).ljust(60, b'\0'), self.qemu)

    def frames(self, seconds):
        """Frames to us or to everyone that come within this time."""
        end = time.time() + seconds
        while True:
            try: yield self.got.get(timeout=max(0.0001, end - time.time()))
            except queue.Empty: return

    def drain(self):
        for _ in self.frames(0): pass

def checksum(data):
    """The Internet checksum (RFC 1071)."""
    data += b'\0' * (len(data) % 2)
    n = sum(struct.unpack(f'>{len(data) // 2}H', data))
    while n >> 16: n = (n & 0xFFFF) + (n >> 16)
    return n ^ 0xFFFF

def quad(ip): return socket.inet_aton(ip)

class IPPeer(Peer):
    """The same host with an IPv4 address. It answers ARP requests while it
    waits for frames, and sends ICMP echo requests."""
    def __init__(self, port, ip):
        super().__init__(port)
        self.ip, self.ident = ip, 0

    def packets(self, seconds):
        for f in self.frames(seconds):
            if f[12:14] == b'\x08\x06' and f[20:22] == b'\0\1' and f[38:42] == quad(self.ip):
                self.send(f[6:12], ARP, f[14:20] + b'\0\2' + self.mac + quad(self.ip) + f[22:32])
            else: yield f

    def who_has(self, ip, seconds=1):
        """The MAC addresses that answer an ARP request for ip."""
        self.send(BCAST, ARP, b'\0\1\x08\0\x06\x04\0\1' + self.mac + quad(self.ip) + bytes(6) + quad(ip))
        return [f[22:28] for f in self.packets(seconds)
                if f[12:14] == b'\x08\x06' and f[20:22] == b'\0\2' and f[28:32] == quad(ip) and f[6:12] == f[22:28]]

    def echo_request(self, mac, ip, seq, data, bad=None, gap=0):
        """bad: 'icmp' or 'ip' = wrong checksum, 'length' = longer than the
        frame. Data that does not fit is sent in fragments, gap seconds apart."""
        icmp = struct.pack('>BBHHH', 8, 0, 0, self.ident, seq) + data
        c = checksum(icmp) ^ (0x0101 if bad == 'icmp' else 0)
        icmp = icmp[:2] + struct.pack('>H', c) + icmp[4:]
        for at in range(0, len(icmp), 1480):
            part, more = icmp[at:at + 1480], at + 1480 < len(icmp)
            if at and gap: time.sleep(gap)
            size = 20 + len(part) + (100 if bad == 'length' else 0)
            h = struct.pack('>BBHHHBBH', 0x45, 0, size, self.ident + seq & 0xFFFF, more << 13 | at >> 3, 64, 1, 0) + quad(self.ip) + quad(ip)
            c = checksum(h) ^ (0x0101 if bad == 'ip' else 0)
            self.send(mac, IPV4, h[:10] + struct.pack('>H', c) + h[12:] + part)

    def echo_reply(self, mac, ip, seq, data, seconds):
        """'' once the right answer has come, or what was wrong."""
        parts, total = {}, None
        for f in self.packets(seconds):
            if f[12:14] != b'\x08\0': continue
            h, size = f[14:34], struct.unpack('>H', f[16:18])[0]
            if f[6:12] != mac or h[12:16] != quad(ip) or h[16:20] != quad(self.ip) or h[9] != 1: return 'answer from or to a wrong address'
            if h[0] != 0x45 or checksum(h) or size > len(f) - 14: return 'bad IP header'
            flags = struct.unpack('>H', h[6:8])[0]
            at = (flags & 0x1FFF) * 8
            parts[at] = f[34:14 + size]
            if not flags & 0x2000: total = at + size - 20
            icmp = b''.join(parts[k] for k in sorted(parts))
            if total is None or len(icmp) != total: continue
            kind, code, _, ident, n = struct.unpack('>BBHHH', icmp[:8])
            if (ident, n) != (self.ident, seq): parts, total = {}, None; continue       # a late one
            if (kind, code) != (0, 0) or checksum(icmp): return f'ICMP type {kind}, bad checksum or code'
            return '' if icmp[8:] == data else 'other data'
        return 'no answer'

    def ping(self, mac, ip, count, size, make_data, timeout=2, gap=0):
        """Round-trip times in ms, and the faults."""
        self.ident = (self.ident + 1) & 0x7FFF
        times, bad = [], []
        for seq in range(count):
            data = make_data(size)
            t = time.time()
            self.echo_request(mac, ip, seq, data, gap=gap)
            r = self.echo_reply(mac, ip, seq, data, timeout)
            if r: bad.append(f'{seq}: {r}')
            else: times.append((time.time() - t) * 1000)
        return sorted(times), bad

FIN, SYN, RST, PSH, ACK = 1, 2, 4, 8, 16

class TCP:
    """One TCP connection made by hand, for what a normal client cannot do:
    choose the segments and the window, or vanish. In order only; the network
    here loses nothing."""
    ports = iter(range(20000, 60000))

    def __init__(self, peer, mac, ip, port=23, window=8192):
        self.peer, self.mac, self.ip, self.port, self.window = peer, mac, ip, port, window
        self.me, self.seq, self.ack = next(self.ports), random.getrandbits(32), 0
        self.got, self.closed, self.data = queue.Queue(), '', b''
        self.taken = self.seq                   # what the other side has acknowledged
        peer.tcp[self.me] = self

    def segment(self, flags, data=b'', bad=False, options=b'', seq=None):
        h = struct.pack('>HHIIBBHHH', self.me, self.port, (self.seq if seq is None else seq) & 0xFFFFFFFF, self.ack,
                        (20 + len(options)) // 4 << 4, flags, self.window, 0, 0) + options
        pseudo = quad(self.peer.ip) + quad(self.ip) + struct.pack('>BBH', 0, 6, len(h) + len(data))
        c = checksum(pseudo + h + data) ^ (0x0101 if bad else 0)
        body = h[:16] + struct.pack('>H', c) + h[18:] + data
        i = struct.pack('>BBHHHBBH', 0x45, 0, 20 + len(body), random.getrandbits(16), 0, 64, 6, 0) + quad(self.peer.ip) + quad(self.ip)
        self.peer.send(self.mac, IPV4, i[:10] + struct.pack('>H', checksum(i)) + i[12:] + body)

    def connect(self, seconds=5):
        self.segment(SYN, options=b'\x02\x04\x05\xb4')
        try: f = self.got.get(timeout=seconds)
        except queue.Empty: return 'no answer'
        t = f[34:]
        if t[13] & RST: return 'refused'
        if t[13] & (SYN | ACK) != SYN | ACK: return f'flags {t[13]:02x}'
        self.seq = self.taken = (self.seq + 1) & 0xFFFFFFFF
        self.ack = struct.unpack('>I', t[4:8])[0] + 1 & 0xFFFFFFFF
        self.segment(ACK)
        return ''

    def send(self, data, size=1460):
        """In segments of this size"""
        for i in range(0, len(data), size):
            part = data[i:i + size]
            self.segment(ACK | PSH, part)
            self.seq = (self.seq + len(part)) & 0xFFFFFFFF

    def recv(self, seconds):
        """What comes within this time, or '' at once when it is over; acknowledged"""
        end, out = time.time() + seconds, b''
        while not self.closed:
            try: f = self.got.get(timeout=max(0.0001, end - time.time()))
            except queue.Empty: break
            size = struct.unpack('>H', f[16:18])[0]
            t = f[34:14 + size]
            data, seq = t[(t[12] >> 4) * 4:], struct.unpack('>I', t[4:8])[0]
            if t[13] & RST: self.closed = 'reset'; break
            if t[13] & ACK: self.taken = struct.unpack('>I', t[8:12])[0]
            if data and self.window == 0: self.segment(ACK); continue      # a window probe
            if seq == self.ack and data:
                out += data; self.ack = (self.ack + len(data)) & 0xFFFFFFFF
            if t[13] & FIN and seq + len(data) & 0xFFFFFFFF == self.ack:
                self.ack = (self.ack + 1) & 0xFFFFFFFF; self.closed = 'closed'
            if data or t[13] & FIN: self.segment(ACK)
        return out

    def reset(self):
        """The other side ignores a reset that is not at the next byte it expects, and what
        we sent beyond its window did not count. So follow its acknowledgements."""
        for i in range(10):
            at = self.taken
            self.segment(RST | ACK)
            if at != self.seq: self.segment(RST | ACK, seq=at)
            self.recv(0.02)
            if self.closed or self.taken == at: break
        self.vanish()

    def vanish(self): self.peer.tcp.pop(self.me, None)
