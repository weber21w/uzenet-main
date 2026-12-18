"""Bound the website emulator to the browser ROM and its Room channel."""
import struct


class UzewebCommands:
    IDENTITY = b'\x20UZWEB001\x26\0\0\x35\0'

    def __init__(self):
        self.pending = bytearray()
        self.identified = False

    def feed(self, data):
        self.pending.extend(data)
        out = bytearray()
        while self.pending:
            tag = self.pending[0]
            if tag == 0x37:
                size = 1
            elif tag == 0x20:
                size = len(self.IDENTITY)
                if len(self.pending) < size:
                    break
                if self.pending[:size] != self.IDENTITY:
                    raise ValueError('Invalid browser ROM identity')
                self.identified = True
            elif tag == 0xfb and self.identified:
                if len(self.pending) < 2:
                    break
                length = self.pending[1]
                if length not in (11, 14):
                    raise ValueError('Invalid browser frame length')
                size = length + 2
                if len(self.pending) < size:
                    break
                version, kind = self.pending[2:4]
                if version != 2 or (kind, length) not in ((0x20, 14), (0x21, 11)):
                    raise ValueError('Invalid browser request')
                if kind == 0x21:
                    event = self.pending[10]
                    argument = struct.unpack_from('<H', self.pending, 11)[0]
                    if event > 18 or (event == 11 and not 32 <= argument <= 126):
                        raise ValueError('Invalid browser input')
                    if event in (17,18) and argument>=64*28:
                        raise ValueError('Invalid browser pointer')
                    if event==16 and argument not in (6,8,9,11,12,13,26,27,28,29,30,31) and not 32<=argument<=126:
                        raise ValueError('Invalid browser key')
            else:
                raise ValueError('Unsupported browser command')
            out.extend(self.pending[:size])
            del self.pending[:size]
        return bytes(out)
