"""Explicit ROM/protocol allowlist for the additional FujiNet adaptations.

This is a game gateway, not a general ESP networking proxy. No destination,
socket-open command, other tunnel, or cross-game payload is accepted.
"""
class FujinetCommands:
    GAMES = {b'FNCHNCK1': (13, 130), b'FUJITZEE': (1, 6), b'FNBATTLE': (2, 10), b'FNCHECK1': (8, 8), b'FNBACKGM': (9, 20)}

    def __init__(self):
        self.pending = bytearray()
        self.game = None

    def feed(self, data):
        self.pending.extend(data)
        out = bytearray()
        while self.pending:
            tag = self.pending[0]
            if tag == 0x37:
                size = 1
            elif tag == 0x20 and self.game is None:
                size = 14
                if len(self.pending) < size: break
                game = self.GAMES.get(bytes(self.pending[1:9]))
                if game is None or self.pending[9:14] != b'\x26\x00\x00\x35\x00':
                    raise ValueError('Invalid FujiNet identity')
                self.game = game
            elif tag == 0xf8 and self.game is not None:
                if len(self.pending) < 2: break
                if self.pending[1] != self.game[1]: raise ValueError('Invalid FujiNet length')
                size = 2+self.game[1]
            else:
                raise ValueError('Unsupported FujiNet command')
            if len(self.pending) < size: break
            if tag == 0xf8 and self.pending[2] != self.game[0]:
                raise ValueError('Cross-game FujiNet payload')
            out.extend(self.pending[:size])
            del self.pending[:size]
        return bytes(out)
