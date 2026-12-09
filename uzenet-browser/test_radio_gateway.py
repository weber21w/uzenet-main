import unittest
from radio_gateway import RadioCommands

IDENTITY = b'\x20UZRADIO1\x26\x00\x00\x35\x00'

class RadioGatewayTests(unittest.TestCase):
    def test_fragmented_commands(self):
        gateway = RadioCommands()
        data = b'\x37' + IDENTITY + b'\xf1\x03abc\xf5\x01x'
        self.assertEqual(b''.join(gateway.feed(bytes([b])) for b in data), data)
        self.assertEqual(gateway.pending, b'')

    def test_identity_and_command_restrictions(self):
        for data in (b'\xf1\x01x', b'\x7a', IDENTITY.replace(b'UZRADIO1', b'OTHERROM')):
            with self.subTest(data=data), self.assertRaises(ValueError):
                RadioCommands().feed(data)
        for data in (IDENTITY, b'\xf1\x00', b'\xf1\x58', b'\xf2\x01x'):
            gateway = RadioCommands()
            gateway.feed(IDENTITY)
            with self.subTest(data=data), self.assertRaises(ValueError):
                gateway.feed(data)

if __name__ == '__main__':
    unittest.main()
