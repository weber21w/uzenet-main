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
                (not lobby and (not 0 <= packet[18] <= packet[19] <= 4 or packet[19] < 2
                or width not in (1, 2, 3, 4, 129, 130, 131, 132) or (packet[1] == 7) != bool(width & 128)))):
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

    def _valid_v3(self, packet, outgoing):
        n = len(packet)
        if self.key is None or n < 28 or n > 256 or (packet[0] & 0xC0) != 0xC0:
            return None
        flags = packet[0] & 0x0F
        peer = (packet[0] >> 4) & 3
        if (flags & 0x02) or bool(flags & 0x01) != (not outgoing):
            return None
        if (flags & 0x04) and (flags & 0x08):
            return None
        if (packet[1] & 0xFE) != 0:
            return None
        if peer != self.ticket[22] or packet[2:6] != self.ticket[10:14]:
            return None
        if packet[6:10] == b"\x00\x00\x00\x00":
            return None

        lobby = self.ticket[4] in (8, 9, 10, 11)
        dropin = self.ticket[4] == 9
        recovery = (self.ticket[4] == 8 and self.request[2:10] == b'RCF1SNP2'
                    and self.request[14:18] == b'RC\x01\x00')
        arena_ok = (not outgoing and self.ticket[4] == 8
                    and self.request[2:21] == b'JNBBOT01' + bytes([76,0,0,0])
                    + b'JB\x02\x00' + bytes([1,4,33]))
        width = self.ticket[25]
        voice_only = bool(flags & 0x08)
        oob = bool(flags & 0x04)

        spectator = (self.ticket[23] == 0)
        if outgoing and spectator and (voice_only or oob):
            return None
        pos = 10
        body = n - 16
        has_primary = False
        has_voice = False
        while pos < body:
            if pos + 2 > body:
                return None
            rt = packet[pos]
            rl = packet[pos + 1]
            pos += 2
            if pos + rl > body:
                return None
            data = packet[pos:pos + rl]
            pos += rl
            if rt == 0x30:  # UV3_REC_VOICE
                if (outgoing and spectator) or has_voice or oob or rl < 7 or rl > 151:
                    return None
                has_voice = True
                continue
            if voice_only or has_primary:
                return None
            has_primary = True
            if oob:
                if rt == 0x20:
                    if rl < 13 or rl > 37:
                        return None
                elif rt == 0x21:
                    if rl != 13:
                        return None
                else:
                    return None
            elif outgoing:
                if rt == 0x01:
                    if rl != 1 or data[0] != width: return None
                elif rt == 0x03:
                    if rl != 8: return None
                elif rt in (0x06, 0x07):
                    if rl != 0: return None
                elif rt == 0x13:
                    if rl != 4: return None
                elif spectator:
                    return None
                elif rt == 0x10:  # UV3_REC_INPUT (0x11 INPUT_DIRECT forbidden from browser)
                    if rl < 14 or rl > 38: return None
                    w = data[5]
                    if (w & 63) != width: return None
                    stride = 16 if width > 2 else 8
                    if rl != 6 + stride * (1 + (w >> 6)): return None
                    if (w >> 6) and self.ticket[4] != 7: return None
                elif rt == 0x14:
                    if rl != 4: return None
                elif rt in (0x16, 0x17):
                    if rl != 13: return None
                elif rt == 0x22:
                    if not lobby or dropin or rl != 12: return None
                elif rt == 0x24:
                    if not dropin or rl != 5: return None
                elif rt == 0x25:
                    if not recovery or rl != 8: return None
                else:
                    return None
            else:
                if rt == 0x02:
                    if rl != 8: return None
                elif rt in (0x04, 0x05, 0x08):
                    if rl != 0: return None
                elif rt == 0x09:
                    if rl != 5: return None
                elif rt == 0x12:  # UV3_REC_FRAME
                    if rl < 14 or rl > 38: return None
                    w = data[5]
                    if (w & 63) != width: return None
                    stride = 16 if width > 2 else 8
                    if rl != 6 + stride * (1 + (w >> 6)): return None
                    if (w >> 6) and self.ticket[4] != 7: return None
                elif rt == 0x15:
                    if rl != 4: return None
                elif rt in (0x16, 0x17):
                    if rl != 13: return None
                elif rt == 0x23:
                    if not lobby or rl != 12: return None
                elif rt == 0x26:
                    if not recovery or rl != 8: return None
                elif rt == 0x27:
                    if not arena_ok or rl != 20: return None
                else:
                    return None

        if voice_only:
            if not has_voice or has_primary:
                return None
        elif not has_primary:
            return None
        if has_voice != bool(packet[1] & 0x01):
            return None

        if voice_only:
            return 12 if outgoing else 13
        if oob:
            return 6 if outgoing else 7
        return 0 if outgoing else 1

    def valid(self, packet, outgoing):
        return self._valid_v3(packet, outgoing) is not None

    def seal(self, packet):
        domain = self._valid_v3(packet, True)
        if domain is None or packet[-16:] != bytes(16):
            raise ValueError("Invalid browser packet")
        tag = hmac.digest(self.key, bytes([domain]) + packet[:-16], hashlib.sha256)[:16]
        return packet[:-16] + tag

    def receive(self, packet):
        domain = self._valid_v3(packet, False)
        if domain is None:
            return None
        expected = hmac.digest(self.key, bytes([domain]) + packet[:-16], hashlib.sha256)[:16]
        if not hmac.compare_digest(packet[-16:], expected):
            return None
        return packet[:-16] + bytes(16)
