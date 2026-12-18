import unittest
from lichess_gateway import LichessCommands
from bridge import Bridge
from types import SimpleNamespace


class LichessGatewayTests(unittest.TestCase):
    def test_personal_permission(self):
        bridge = Bridge.__new__(Bridge)
        permissions = ['room.use', 'lichess.use']
        bridge.app = SimpleNamespace(_require_active_user=lambda *a, **k:
            ({'uid': 42}, {'permissions': permissions}))
        self.assertEqual(bridge.authenticate('cookie', 'csrf', lichess=True)[0]['uid'], 42)
        for allowed in (['room.use', 'radio.use'], ['room.use', 'gameplay.use'], ['lichess.use']):
            permissions[:] = allowed
            with self.assertRaises(ValueError):
                bridge.authenticate('cookie', 'csrf', lichess=True)

    def test_fragmentation_and_retry(self):
        gateway = LichessCommands()
        commands = (b'\x37' + gateway.IDENTITY + b'\xf6\x04\x01\x01\x00\x00'
                    b'\xf6\x04\x02\x01\x0a\x05\xf6\x04\x03\x0c\x1c\x00'
                    b'\xf6\x01\x04\xf6\x01\x0a' + gateway.IDENTITY)
        self.assertEqual(b''.join(gateway.feed(bytes([byte])) for byte in commands), commands)
        self.assertEqual(gateway.pending, b'')

    def test_bounds_and_isolation(self):
        for data in (b'\xf6\x01\x04', b'\x7a', b'\x20OTHERROM\x26\0\0\x35\0'):
            with self.subTest(data=data), self.assertRaises(ValueError):
                LichessCommands().feed(data)
        for data in (b'\xf1\x01x', b'\xf5\x01x', b'\xf6\x00', b'\xf6\xff',
                     b'\xf6\x01\x02', b'\xf6\x04\x01\x02\0\0',
                     b'\xf6\x04\x03\x40\0\0', b'\xf6\x04\x03\0\0\x05'):
            gateway = LichessCommands()
            gateway.feed(gateway.IDENTITY)
            with self.subTest(data=data), self.assertRaises(ValueError):
                gateway.feed(data)

    def test_direct_challenge(self):
        def packet(name, length=None):
            return bytes((0xf6,25,11,0x11,3,3,len(name) if length is None else length))+name.ljust(20,b'\0')
        request=packet(b'Player_123-AB')
        gateway=LichessCommands();gateway.feed(gateway.IDENTITY)
        self.assertEqual(b''.join(gateway.feed(bytes((byte,))) for byte in request),request)
        for name,length in ((b'A',None),(b'Player',0),(b'Player',21),
                            (b'a/b',None),(b'a\0b',None),(b'a%b',None),(b'a\xffb',None)):
            gateway=LichessCommands();gateway.feed(gateway.IDENTITY)
            with self.subTest(name=name),self.assertRaises(ValueError):
                gateway.feed(packet(name,length))


if __name__ == '__main__':
    unittest.main()
