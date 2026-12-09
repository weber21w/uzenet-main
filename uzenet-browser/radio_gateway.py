"""Bound the transparent browser path to Radio's Room commands and tunnels."""
class RadioCommands:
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
            elif tag == 0x20 and not self.identified:
                size = 14
                if len(self.pending) < size: break
                if self.pending[:9] != b'\x20UZRADIO1' or self.pending[9:14] != b'\x26\x00\x00\x35\x00':
                    raise ValueError('Invalid Radio identity')
                self.identified = True
            elif tag in (0xf1, 0xf5) and self.identified:
                if len(self.pending) < 2: break
                if not 1 <= self.pending[1] <= 87: raise ValueError('Invalid Radio frame')
                size = 2 + self.pending[1]
            else:
                raise ValueError('Unsupported Radio command')
            if len(self.pending) < size: break
            out.extend(self.pending[:size])
            del self.pending[:size]
        return bytes(out)
