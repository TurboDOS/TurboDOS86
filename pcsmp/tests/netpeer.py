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
