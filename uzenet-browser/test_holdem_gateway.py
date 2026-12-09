import unittest
from holdem_gateway import HoldemCommands
from radio_gateway import RadioCommands

class HoldemGatewayTests(unittest.TestCase):
    def test_fragmented_identity_and_frame(self):
        gateway=HoldemCommands()
        data=b'\x37\x20FNHOLDEM\x26\0\0\x35\0\xf8\x06\x05\x01\0\x01\0\0'
        self.assertEqual(b''.join(gateway.feed(bytes([b])) for b in data),data)

    def test_restrictions(self):
        for payload in (b'\xf8\x06',b'\x20UZRADIO1\x26\0\0\x35\0',b'\x7a'):
            with self.assertRaises(ValueError): HoldemCommands().feed(payload)
        for payload in (b'\xf1\x01\0',b'\xf8\xff'):
            gateway=HoldemCommands();gateway.feed(b'\x20FNHOLDEM\x26\0\0\x35\0')
            with self.assertRaises(ValueError):gateway.feed(payload)

    def test_radio_unchanged(self):
        data=b'\x20UZRADIO1\x26\0\0\x35\0\xf1\x01\0'
        self.assertEqual(RadioCommands().feed(data),data)

if __name__=='__main__': unittest.main()
