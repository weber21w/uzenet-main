import struct
import unittest
from uzeweb_gateway import UzewebCommands


def frame(kind, body, version=2):
    payload = struct.pack('<BBHI', version, kind, 1, 0) + body
    return b'\xfb' + bytes((len(payload),)) + payload


class GatewayTests(unittest.TestCase):
    def test_arbitrary_splits_preserve_exact_boot_and_rpc_bytes(self):
        wire = b'\x37' + UzewebCommands.IDENTITY
        wire += frame(0x20, b'\x02\x55\x4e\x4f\x53\x01')
        wire += b''.join(frame(0x21, bytes((event,)) + struct.pack('<H', 65 if event == 11 else 0))
                         for event in range(16))
        for split in range(len(wire) + 1):
            gateway = UzewebCommands()
            self.assertEqual(gateway.feed(wire[:split]) + gateway.feed(wire[split:]), wire)
        gateway = UzewebCommands()
        self.assertEqual(b''.join(gateway.feed(bytes((b,))) for b in wire), wire)
        self.assertEqual(gateway.pending, b'')

    def test_simultaneous_input_events_and_bounds(self):
        for event,arg in ((16,ord('a')),(16,31),(16,13),(17,27*64+63),(18,12*64+30)):
            gateway=UzewebCommands();gateway.feed(UzewebCommands.IDENTITY)
            packet=frame(0x21,bytes((event,))+struct.pack('<H',arg))
            self.assertEqual(gateway.feed(packet),packet)
        for event,arg in ((16,0),(16,127),(17,28*64),(18,65535),(19,0)):
            gateway=UzewebCommands();gateway.feed(UzewebCommands.IDENTITY)
            with self.assertRaises(ValueError):gateway.feed(frame(0x21,bytes((event,))+struct.pack('<H',arg)))

    def test_only_identified_browser_requests_are_forwarded(self):
        hello = frame(0x20, bytes(6))
        for packet in (hello, b'\xf9\x08' + bytes(8), b'\xf1\x04Stop', b'\x21',
                       b'\x20UNOS0001\x26\0\0\x35\0', b'\x20UZWEB001\x26\1\0\x35\0'):
            with self.subTest(packet=packet), self.assertRaises(ValueError):
                UzewebCommands().feed(packet)
        bad = [b'\xfb\xff', b'\xfb\x08' + bytes(8), frame(0x20, bytes(6), 1),
               frame(0x20, bytes(3)), frame(0x21, bytes(6)), frame(0xa0, bytes(6)),
               frame(0x21, b'\x10\0\0'), frame(0x21, b'\x0b\x1f\0'),
               frame(0x21, b'\x0b\x7f\0'), b'\xf1\x04Stop', b'\x35\xff']
        for packet in bad:
            gateway = UzewebCommands()
            gateway.feed(UzewebCommands.IDENTITY)
            with self.subTest(packet=packet), self.assertRaises(ValueError):
                gateway.feed(packet)


if __name__ == '__main__':
    unittest.main()
