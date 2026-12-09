"""Bound the transparent browser path to ConnectFour's Room commands and tunnels."""
class ConnectFourCommands:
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
                if self.pending[:9] != b'\x20FNCONN41' or self.pending[9:14] != b'\x26\x00\x00\x35\x00':
                    raise ValueError('Invalid ConnectFour identity')
                self.identified = True
            elif tag == 0xf8 and self.identified:
                if len(self.pending) < 2: break
                if self.pending[1] != 7: raise ValueError('Invalid ConnectFour frame')
                size = 2 + self.pending[1]
            else:
                raise ValueError('Unsupported ConnectFour command')
            if len(self.pending) < size: break
            if tag == 0xf8 and self.pending[2] != 6:
                raise ValueError('Invalid Connect Four version')
            out.extend(self.pending[:size])
            del self.pending[:size]
        return bytes(out)
