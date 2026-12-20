"""Functional SPI CMD25 card model, including CS gaps, stop and error abort.

No NAND timing is inferred. Busy values are explicit test inputs. Command/data
CRCs are checked independently of the linked AVR implementation.
"""
import binascii


def crc7(data):
    crc = 0
    for byte in data:
        for bit in range(7, -1, -1):
            feedback = (crc >> 6) ^ (byte >> bit)
            crc = ((crc << 1) & 127) ^ (9 if feedback & 1 else 0)
    return (crc << 1) | 1


class MultiCard:
    def __init__(self, r1=0, response=5, busy=0, command_delay=0,
                 stop_busy=0, stuff=0xFF, address_step=1, reject_block=None):
        self.r1, self.response, self.busy = r1, response, busy
        self.command_delay, self.stop_busy, self.stuff = command_delay, stop_busy, stuff
        self.address_step, self.reject_block = address_step, reject_block
        self.selected = self.released = self.active = self.single = False
        self.result = 255
        self.state = 'command'
        self.command, self.collect, self.packet = bytearray(), bytearray(), bytearray()
        self.commands, self.packets, self.written = [], [], []
        self.stops = self.aborts = self.clocks = self.attempts = 0
        self.valid_crc = None
        self.remaining = self.address = 0

    def select(self, selected):
        # Deselecting between complete blocks must retain the CMD25 session.
        if not selected and self.selected:
            assert self.state not in ('data', 'response', 'stop-gap'), self.state
        self.selected = selected

    def transfer(self, byte):
        self.clocks += 1
        self.result = 255
        if not self.selected:
            self.released = True
            return
        if self.state in ('command', 'token', 'error') and (self.collect or byte & 0xC0 == 0x40):
            self.collect.append(byte)
            if len(self.collect) < 6:
                return
            packet = bytes(self.collect)
            self.collect.clear()
            assert packet[-1] == crc7(packet[:5]), packet.hex()
            self.commands.append(packet)
            self.attempts += 1
            if packet[0] in (0x58, 0x59):
                assert not self.active, 'new CMD25 before preceding run stopped'
                self.single = packet[0] == 0x58
                self.command = bytearray(packet)
                self.address = int.from_bytes(packet[1:5], 'big')
                self.state = 'r1'
            else:
                assert packet[0] == 0x4C and self.active, packet.hex()
                self.aborts += 1
                self.state = 'abort-stuff'
            return
        if self.state == 'r1':
            if self.command_delay:
                self.command_delay -= 1
            else:
                self.result = self.r1
                self.active = not bool(self.r1)
                self.state = 'token' if self.active else 'command'
        elif self.state == 'token':
            if byte == 255:
                return
            if byte == 0xFD:
                self.stops += 1
                self.state = 'stop-gap'
            else:
                assert byte == (0xFE if self.single else 0xFC) and self.active, hex(byte)
                self.packet.clear()
                self.state = 'data'
        elif self.state == 'data':
            self.packet.append(byte)
            if len(self.packet) == 514:
                self.valid_crc = int.from_bytes(self.packet[-2:], 'big') == binascii.crc_hqx(self.packet[:512], 0)
                self.packets.append((self.address, bytes(self.packet)))
                self.state = 'response'
        elif self.state == 'response':
            self.result = self.response if self.valid_crc else 0x0B
            if self.reject_block == len(self.packets):
                self.result = 0x0D
            if self.result == 5:
                self.written.append((self.address, bytes(self.packet)))
                self.address += self.address_step
                self.remaining, self.state = self.busy, 'busy'
            else:
                self.state = 'error'
        elif self.state in ('busy', 'stop-busy'):
            if self.remaining is None or self.remaining > 0:
                self.result = 0
                if self.remaining is not None:
                    self.remaining -= 1
            else:
                if self.state == 'stop-busy' or self.single:
                    self.active = False
                self.state = 'token' if self.active else 'command'
        elif self.state == 'stop-gap':
            # The byte immediately after FD may be FF, before final busy starts.
            self.remaining, self.state = self.stop_busy, 'stop-busy'
        elif self.state == 'abort-stuff':
            self.result, self.state = self.stuff, 'abort-r1'
        elif self.state == 'abort-r1':
            self.result = 0
            self.remaining, self.state = self.stop_busy, 'stop-busy'
