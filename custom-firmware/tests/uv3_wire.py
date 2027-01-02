"""What the end-to-end tests need to know about UzeNet (UV3) packets.

Written from the layout in include/un_relay.h, not by calling the C code, so
that a test never checks the C code against itself:

  [0] 0xC0 | peer << 4 | lane flags   [1] 1 if voice follows
  [2:6] first four match bytes        [6:10] sequence number
  then type, length, data records, then 16 bytes of HMAC-SHA256.
"""
import hashlib, hmac, socket, struct

PACKET_MIN, PACKET_MAX = 28, 256
FROM_SERVER, DIRECT, MESSAGE = 1, 2, 4          # lane flags
ERROR, INPUT, INPUT_DIRECT, FRAME, FETCH = 0x09, 0x10, 0x11, 0x12, 0x13


def wire(buffer, length):
    """The packet a probe_*_next call wrote; those calls return its length."""
    assert PACKET_MIN <= length <= PACKET_MAX, length
    return buffer.raw[:length]


def record(packet):
    """Type and data of the first record."""
    return packet[10], packet[12:12+packet[11]]


def is_input(packet):
    return not packet[0] & MESSAGE and packet[10] in (INPUT, INPUT_DIRECT)


def address(six):
    """IPv4[4] and little-endian port[2], as the client reports a destination."""
    return socket.inet_ntoa(six[:4]), struct.unpack('<H', six[4:6])[0]


def domain(packet):
    """HMAC domain of a packet without voice: every lane has its own."""
    flags, peer = packet[0] & 15, packet[0] >> 4 & 3
    if flags & DIRECT:
        return (8 if flags & MESSAGE else 2) + peer
    return (6 if flags & MESSAGE else 0) + (flags & FROM_SERVER)


def tag(key, packet_domain, body):
    return hmac.new(key, bytes([packet_domain])+body, hashlib.sha256).digest()[:16]


def seal(ticket, kind, sequence, data=b'', flags=0, packet_domain=None):
    """A packet signed with the ticket's key, for deliberate abuse of the server."""
    body = bytes([0xC0 | ticket[22] << 4 | flags, 0])+ticket[10:14]+struct.pack('<I', sequence)
    body += bytes([kind, len(data)])+data
    return body+tag(ticket[32:64], domain(body) if packet_domain is None else packet_domain, body)
