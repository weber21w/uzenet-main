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

    def uv3(self, rt=0x10, data=None, flags=0, b1=0, peer=0, match=b'matc', nonce=b'\x01\x00\x00\x00'):
        if data is None:
            data = bytes(5) + bytes([2]) + bytes(8)
        hdr = bytes([0xC0 | ((peer & 3) << 4) | (flags & 0x0F), b1]) + match + nonce
        return bytearray(hdr + bytes([rt, len(data)]) + data + bytes(16))

    def input_data(self, width=2):
        stride = 16 if (width & 63) > 2 else 8
        return bytes(5) + bytes([width]) + bytes(stride * (1 + (width >> 6)))

    def test_mac_domains_and_redundancy(self):
        key = bytes(range(32))
        for rt, data, flags, b1, domain in (
            (0x10, self.input_data(2), 0, 0, 0),
            (0x10, self.input_data(194), 0, 0, 0),
            (0x20, bytes(37), 0x04, 0, 6),
            (0x21, bytes(13), 0x04, 0, 6),
            (0x30, bytes(23), 0x08, 1, 12),
        ):
            p = self.uv3(rt, data, flags, b1)
            sealed = self.gateway.seal(bytes(p))
            self.assertEqual(sealed[-16:], hmac.digest(key, bytes([domain]) + p[:-16], hashlib.sha256)[:16])
        for rt, data, flags, b1, domain in (
            (0x12, self.input_data(194), 0x01, 0, 1),
            (0x20, bytes(37), 0x05, 0, 7),
            (0x21, bytes(13), 0x05, 0, 7),
            (0x30, bytes(23), 0x09, 1, 13),
        ):
            p = self.uv3(rt, data, flags, b1)
            p[-16:] = hmac.digest(key, bytes([domain]) + p[:-16], hashlib.sha256)[:16]
            self.assertEqual(self.gateway.receive(bytes(p))[-16:], bytes(16))
            p[12] ^= 1
            self.assertIsNone(self.gateway.receive(bytes(p)))

    def test_connection_isolation_and_shapes(self):
        for index, value in ((0, 0xD0), (2, 255), (17, 1), (10, 0x11), (10, 0x12), (-1, 1)):
            p = self.uv3()
            p[index] = value
            with self.assertRaises(ValueError):
                self.gateway.seal(bytes(p))
        for n in (0, 24, 27, 41, 257):
            with self.assertRaises(ValueError):
                self.gateway.seal(bytes(n))
        for rt, data, flags in (
            (0x20, bytes(12), 0x04),
            (0x21, bytes(14), 0x04),
            (0x01, bytes([1]), 0x00),
            (0x10, self.input_data(2), 0x01),
        ):
            with self.assertRaises(ValueError):
                self.gateway.seal(bytes(self.uv3(rt, data, flags)))
        with self.assertRaises(ValueError):
            self.gateway.control(self.gateway.request)
        with self.assertRaises(ValueError):
            self.gateway.accept_ticket(bytes(68))

    def test_lobby_is_opt_in_and_authenticated(self):
        with self.assertRaises(ValueError):
            self.gateway.seal(bytes(self.uv3(0x22, bytes(12), 0)))
        self.assertIsNone(self.gateway.receive(bytes(self.uv3(0x23, bytes(12), 0x01))))
        for config in ((1, 4, 1), (2, 4, 33), (1, 3, 33), (1, 4, 161)):
            g = PacketGateway()
            with self.assertRaises(ValueError):
                g.control(b'\x79\x08RCF1SNP2' + bytes(8) + bytes(config) + b'test')
        g = PacketGateway()
        g.control(b'\x79\x08RCF1SNP2' + bytes(8) + bytes([1, 4, 33]) + b'test')
        ticket = bytearray(self.gateway.ticket); ticket[4] = 8; ticket[24:26] = bytes([15, 1])
        g.accept_ticket(bytes(ticket))
        p = self.uv3(0x22, bytes(12), 0)
        self.assertNotEqual(g.seal(bytes(p))[-16:], bytes(16))
        p = self.uv3(0x23, bytes(12), 0x01)
        p[-16:] = hmac.digest(bytes(range(32)), b'\x01' + p[:-16], hashlib.sha256)[:16]
        self.assertEqual(g.receive(bytes(p))[-16:], bytes(16))
        p[12] ^= 1
        self.assertIsNone(g.receive(bytes(p)))

    def test_ready_lockstep_profile(self):
        for config in ((1, 4, 33), (2, 4, 49), (1, 3, 49), (1, 4, 177)):
            with self.assertRaises(ValueError):
                PacketGateway().control(b'\x79\x0aMBREADY0' + bytes(8) + bytes(config) + b'test')
        g = PacketGateway()
        g.control(b'\x79\x0aMBREADY0' + bytes(8) + bytes([1, 4, 49]) + b'test')
        ticket = bytearray(self.gateway.ticket); ticket[4] = 10; ticket[24:26] = bytes([15, 1])
        g.accept_ticket(bytes(ticket))
        for rt, data in ((0x10, self.input_data(1)), (0x22, bytes(12))):
            self.assertNotEqual(g.seal(bytes(self.uv3(rt, data, 0)))[-16:], bytes(16))
        p = self.uv3(0x23, bytes(12), 0x01)
        p[-16:] = hmac.digest(bytes(range(32)), b'\x01' + p[:-16], hashlib.sha256)[:16]
        self.assertEqual(g.receive(bytes(p))[-16:], bytes(16))
        p[12] ^= 1
        self.assertIsNone(g.receive(bytes(p)))


if __name__ == '__main__':
    unittest.main()
