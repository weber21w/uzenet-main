import unittest
from farkle_gateway import FarkleCommands
from radio_gateway import RadioCommands

class FarkleGatewayTests(unittest.TestCase):
    def test_fragmented_identity_and_frame(self):
        gateway=FarkleCommands()
        data=b'\x37\x20FNFARKL1\x26\0\0\x35\0\xf8\x07\x04\x01\0\x01\0\0\0'
        self.assertEqual(b''.join(gateway.feed(bytes([b])) for b in data),data)

    def test_restrictions(self):
        for payload in (b'\xf8\x06',b'\x20UZRADIO1\x26\0\0\x35\0',b'\x7a'):
            with self.assertRaises(ValueError): FarkleCommands().feed(payload)
        for payload in (b'\xf1\x01\0',b'\xf8\xff'):
            gateway=FarkleCommands();gateway.feed(b'\x20FNFARKL1\x26\0\0\x35\0')
            with self.assertRaises(ValueError):gateway.feed(payload)

    def test_radio_unchanged(self):
        data=b'\x20UZRADIO1\x26\0\0\x35\0\xf1\x01\0'
        self.assertEqual(RadioCommands().feed(data),data)

if __name__=='__main__': unittest.main()
