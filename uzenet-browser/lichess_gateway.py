"""Allow only the dedicated Lichess ROM's authenticated Room tunnel."""
class LichessCommands:
    IDENTITY = b'\x20UZCHESS1\x26\x00\x00\x35\x00'
    LENGTHS = {1: 4, 2: 4, 3: 4, 4: 1, 5: 1, 6: 4, 10: 1, 11: 25}

    def __init__(self):
        self.pending = bytearray()
        self.identified = False

    def feed(self, data):
        self.pending.extend(data)
        output = bytearray()
        while self.pending:
            tag = self.pending[0]
            if tag == 0x37:
                size = 1
            elif tag == 0x20:
                size = len(self.IDENTITY)
                if len(self.pending) < size:
                    break
                if self.pending[:size] != self.IDENTITY:
                    raise ValueError('Invalid Lichess identity')
                self.identified = True
            elif tag == 0xf6 and self.identified:
                if len(self.pending) < 2:
                    break
                if self.pending[1] not in (1, 4, 25):
                    raise ValueError('Invalid Lichess frame length')
                size = 2 + self.pending[1]
                if len(self.pending) < size:
                    break
                payload = self.pending[2:size]
                if self.LENGTHS.get(payload[0]) != len(payload):
                    raise ValueError('Unsupported Lichess command')
                if payload[0] == 1 and payload[1] != 1:
                    raise ValueError('Invalid Lichess protocol version')
                if payload[0] == 3 and (payload[1] > 63 or payload[2] > 63 or payload[3] > 4):
                    raise ValueError('Invalid Lichess move')
                if payload[0] == 11:
                    length = payload[4]
                    if not 2 <= length <= 20 or any(
                        not (65 <= char <= 90 or 97 <= char <= 122 or
                             48 <= char <= 57 or char in (45, 95))
                        for char in payload[5:5+length]
                    ):
                        raise ValueError('Invalid Lichess username')
            else:
                raise ValueError('Unsupported Lichess Room command')
            if len(self.pending) < size:
                break
            output.extend(self.pending[:size])
            del self.pending[:size]
        return bytes(output)
