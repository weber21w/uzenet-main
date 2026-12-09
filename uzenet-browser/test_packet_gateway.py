import hashlib
import hmac
import unittest
from packet_gateway import PacketGateway


class GatewayTests(unittest.TestCase):
    def setUp(self):
        self.gateway = PacketGateway()
        request = b'\x79\x07WEBTEST1' + bytes(8) + bytes([1, 2, 130]) + b'test'
        self.gateway.control(request)
        ticket = bytearray(68)
        ticket[:4] = b'UNCT'; ticket[4] = 7; ticket[6:10] = b'test'
        ticket[10:18] = b'match123'; ticket[22:26] = bytes([0, 1, 3, 2])
        ticket[32:64] = bytes(range(32))
        redacted = self.gateway.accept_ticket(bytes(ticket))
        self.assertEqual(redacted[32:64], bytes(32))

    def packet(self, kind=3, width=2):
        p = bytearray(48 + 8 * (width >> 6))
        p[:4] = b'UNR2'; p[4] = kind; p[6:14] = b'match123'
        p[14] = 1; p[22] = 1; p[23] = width
        return p

    def test_mac_domains_and_redundancy(self):
        for kind, width, domain in ((3, 2, 0), (3, 194, 0), (11, 194, 6), (12, 2, 6)):
            p = self.packet(kind, width)
            sealed = self.gateway.seal(bytes(p))
            self.assertEqual(sealed[-16:], hmac.digest(bytes(range(32)), bytes([domain])+p[:-16], hashlib.sha256)[:16])
        for kind, width, domain in ((0x84, 194, 1), (0x8a, 194, 7), (0x8b, 2, 7)):
            p = self.packet(kind, width)
            p[-16:] = hmac.digest(bytes(range(32)), bytes([domain])+p[:-16], hashlib.sha256)[:16]
            self.assertEqual(self.gateway.receive(bytes(p))[-16:], bytes(16))
            p[24] ^= 1
            self.assertIsNone(self.gateway.receive(bytes(p)))

    def test_connection_isolation_and_shapes(self):
        for index, value in ((5, 1), (6, 255), (23, 1), (4, 8), (4, 0x84), (47, 1)):
            p = self.packet(); p[index] = value
            with self.assertRaises(ValueError): self.gateway.seal(bytes(p))
        for n in (0, 24, 47, 49, 73):
            with self.assertRaises(ValueError): self.gateway.seal(bytes(n))
        for kind, width in ((11, 2), (12, 194), (1, 194)):
            with self.assertRaises(ValueError): self.gateway.seal(bytes(self.packet(kind, width)))
        with self.assertRaises(ValueError): self.gateway.control(self.gateway.request)
        with self.assertRaises(ValueError): self.gateway.accept_ticket(bytes(68))

    def test_lobby_is_opt_in_and_authenticated(self):
        with self.assertRaises(ValueError): self.gateway.seal(bytes(self.packet(13)))
        self.assertIsNone(self.gateway.receive(bytes(self.packet(0x8c))))
        for config in ((1, 4, 1), (2, 4, 33), (1, 3, 33), (1, 4, 161)):
            g=PacketGateway()
            with self.assertRaises(ValueError):
                g.control(b'\x79\x08RCF1SNP2'+bytes(8)+bytes(config)+b'test')
        g=PacketGateway()
        g.control(b'\x79\x08RCF1SNP2'+bytes(8)+bytes([1,4,33])+b'test')
        ticket=bytearray(self.gateway.ticket);ticket[4]=8;ticket[24:26]=bytes([15,1])
        g.accept_ticket(bytes(ticket))
        p=self.packet(13,1)
        self.assertNotEqual(g.seal(bytes(p))[-16:],bytes(16))
        p=self.packet(0x8c,1)
        p[-16:]=hmac.digest(bytes(range(32)),b'\x01'+p[:-16],hashlib.sha256)[:16]
        self.assertEqual(g.receive(bytes(p))[-16:],bytes(16))
        p[24]^=1
        self.assertIsNone(g.receive(bytes(p)))

    def test_ready_lockstep_profile(self):
        for config in ((1,4,33),(2,4,49),(1,3,49),(1,4,177)):
            with self.assertRaises(ValueError):
                PacketGateway().control(b'\x79\x0aMBREADY0'+bytes(8)+bytes(config)+b'test')
        g=PacketGateway()
        g.control(b'\x79\x0aMBREADY0'+bytes(8)+bytes([1,4,49])+b'test')
        ticket=bytearray(self.gateway.ticket);ticket[4]=10;ticket[24:26]=bytes([15,1])
        g.accept_ticket(bytes(ticket))
        for kind in (3,13):self.assertNotEqual(g.seal(bytes(self.packet(kind,1)))[-16:],bytes(16))
        p=self.packet(0x8c,1)
        p[-16:]=hmac.digest(bytes(range(32)),b'\x01'+p[:-16],hashlib.sha256)[:16]
        self.assertEqual(g.receive(bytes(p))[-16:],bytes(16))
        p[24]^=1;self.assertIsNone(g.receive(bytes(p)))


if __name__ == '__main__': unittest.main()
