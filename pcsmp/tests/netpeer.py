"""netpeer.py - a host on the VM's private Ethernet, for smptest.py.

QEMU sends every frame of that network to our UDP port (PEER in run-serial.sh).
No privileges, and nothing leaves 127.0.0.1.
"""
import queue, socket, struct, threading, time

IPV4, ARP = 0x0800, 0x0806
BCAST = b'\xff' * 6

class Peer:
    mac = bytes.fromhex('020054440001')

    def __init__(self, port):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1 << 20)
        self.sock.bind(('127.0.0.1', port))
        self.port, self.qemu, self.got = port, ('127.0.0.1', port - 1), queue.Queue()
        threading.Thread(target=self.read, daemon=True).start()

    def read(self):
        """Read all the time: the traffic of the VM and tdfsd (0x88B5) comes here
        too, and would fill the socket and push out what is for us."""
        while True:
            f = self.sock.recv(2048)
            if f[:6] in (self.mac, BCAST) and f[6:12] != self.mac and f[12:14] != b'\x88\xb5': self.got.put(f)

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
