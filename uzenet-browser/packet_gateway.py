"""Session-bound UDP authentication for the local browser firmware endpoint.

WebSocket records use zero MAC fields and a redacted ticket. Only this gateway
holds the Room traffic key. The connected UDP socket has one fixed destination.
"""
import hashlib
import hmac


class PacketGateway:
    def __init__(self):
        self.request = self.ticket = None
        self.key = None

    def control(self, packet):
        if self.request is not None or len(packet) != 25 or packet[0] != 0x79 or packet[1] not in (6, 7, 8, 9, 10, 11):
            raise ValueError("Invalid match request")
        width = packet[20]
        lobby = packet[1] in (8, 10, 11)
        dropin = packet[1] == 9
        if dropin:
            if packet[18] != 1 or not ((packet[19] == 2 and width == 17) or
                                      (packet[19] == 4 and 17 <= width <= 20)):
                raise ValueError("Invalid drop-in configuration")
        elif ((lobby and (packet[18:20] != bytes([1, 4]) or width not in ((49, 50, 51, 52) if packet[1] == 10 else (34,) if packet[1] == 11 else (33,)))) or
                (not lobby and (not 1 <= packet[18] <= packet[19] <= 4 or packet[19] < 2
                or width not in (1, 2, 3, 4, 129, 130) or (packet[1] == 7) != bool(width & 128)))):
            raise ValueError("Invalid match configuration")
        self.request = packet
        return packet

    def accept_ticket(self, ticket):
        if (self.request is None or len(ticket) != 68 or ticket[:4] != b"UNCT"
                or ticket[4] != self.request[1] or ticket[6:10] != self.request[21:25]):
            raise ValueError("Unexpected match ticket")
        self.ticket = ticket
        if not ticket[5]:
            self.key = ticket[32:64]
        return ticket[:32] + bytes(32) + ticket[64:]

    def valid(self, packet, outgoing):
        if self.key is None or len(packet) < 48 or len(packet) > 72 or packet[:4] != b"UNR2":
            return False
        kind = packet[4]
        lobby = self.ticket[4] in (8, 9, 10, 11)
        dropin = self.ticket[4] == 9
        recovery = (self.ticket[4] == 8 and self.request[2:10] == b'RCF1SNP2'
                    and self.request[14:18] == b'RC\x01\x00')
        arena_state = (not outgoing and kind == 0x90 and self.ticket[4] == 8
                       and self.request[2:21] == b'JNBBOT01' + bytes([76,0,0,0])
                       + b'JB\x02\x00' + bytes([1,4,33]))
        allowed = range(1, 15 if dropin else 14 if lobby else 13) if outgoing else range(0x81, 0x8d if lobby else 0x8c)
        if not arena_state and not (recovery and kind == (15 if outgoing else 0x8d)) and (kind not in allowed or (outgoing and (kind == 8 or (dropin and kind == 13)))):
            return False
        wide = kind in (3, 0x84) and (packet[23] & 63) > 2
        payload = 16 if wide else 8
        if (len(packet) != 40 + payload * (1 + (packet[23] >> 6)) or packet[5] != self.ticket[22]
                or packet[6:14] != self.ticket[10:18] or (packet[23] & 63) != self.ticket[25]):
            return False
        if kind in (11, 0x8a):
            return len(packet) == 72
        if kind in (12, 0x8b):
            return len(packet) == 48
        if arena_state:
            return len(packet) == 56 and packet[23] == 65 and packet[22] == 0
        if len(packet) > 48:
            return kind in (3, 0x84) and (self.ticket[4] == 7 or
                (self.ticket[4] in (6, 9, 10) and wide and packet[23] >> 6 == 0))
        return True

    def seal(self, packet):
        if not self.valid(packet, True) or packet[-16:] != bytes(16):
            raise ValueError("Invalid browser packet")
        domain = 6 if packet[4] in (11, 12) else 0
        tag = hmac.digest(self.key, bytes([domain]) + packet[:-16], hashlib.sha256)[:16]
        return packet[:-16] + tag

    def receive(self, packet):
        if not self.valid(packet, False):
            return None
        domain = 7 if packet[4] in (0x8a, 0x8b) else 1
        expected = hmac.digest(self.key, bytes([domain]) + packet[:-16], hashlib.sha256)[:16]
        if not hmac.compare_digest(packet[-16:], expected):
            return None
        return packet[:-16] + bytes(16)
