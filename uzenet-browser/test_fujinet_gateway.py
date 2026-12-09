import unittest
from fujinet_gateway import FujinetCommands

class GatewayTests(unittest.TestCase):
    def test_fragmentation_and_games(self):
        for rom,(protocol,length) in FujinetCommands.GAMES.items():
            wire=b'\x37\x20'+rom+b'\x26\0\0\x35\0'+bytes([248,length,protocol])+bytes(length-1)
            for split in range(len(wire)+1):
                g=FujinetCommands();self.assertEqual(g.feed(wire[:split])+g.feed(wire[split:]),wire)
    def test_rejections(self):
        identity=b'\x20FUJITZEE\x26\0\0\x35\0'
        for bad in (b'\x20EVILGAME\x26\0\0\x35\0',b'\xf8\x06\x01'+bytes(5),b'AT+CIPSTART'):
            with self.assertRaises(ValueError):FujinetCommands().feed(bad)
        for bad in (identity,b'\xf7',b'\xf8\x07',b'\xf8\x06\x02'+bytes(5),b'\x30'):
            g=FujinetCommands();g.feed(identity)
            with self.assertRaises(ValueError):g.feed(bad)

if __name__=='__main__':unittest.main()
