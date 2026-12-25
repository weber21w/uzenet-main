"""Native and Python browser gateway parity for variable-width ready games (UV3)."""
import ctypes as C
import hashlib, hmac, subprocess, tempfile
from pathlib import Path
from packet_gateway import PacketGateway


class State(C.Structure):
    _fields_ = [('request', C.c_ubyte * 25), ('ticket', C.c_ubyte * 68),
                ('requested', C.c_int), ('keyed', C.c_int)]


def make_uv3(peer, flags, rt, data, match=b'matc', nonce=b'\x01\x00\x00\x00'):
    hdr = bytes([0xC0 | ((peer & 3) << 4) | (flags & 0x0F), 0]) + match + nonce
    return bytearray(hdr + bytes([rt, len(data)]) + data + bytes(16))


root = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as tmp:
    libpath = Path(tmp) / 'gateway.so'
    subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror', '-O2', '-shared', '-fPIC',
                    str(root / 'native_gateway.c'), '-lcrypto', '-o', str(libpath)], check=True)
    lib = C.CDLL(str(libpath))
    key = bytes(range(32))
    for profile, total in ((6, 4), (9, 2), (9, 4), (10, 4), (11, 4)):
        for width in ((2,) if profile == 11 else (1,) if total == 2 else range(1, 5)):
            g = PacketGateway()
            state = State()
            request = (bytes([0x79, profile]) + b'WIDEGAME' + bytes(8) +
                       bytes([1, total, (48 if profile == 10 else 32 if profile == 11 else 16 if profile == 9 else 0) | width]) + b'test')
            g.control(request)
            assert lib.gateway_control(C.byref(state), request, len(request))
            ticket = bytearray(68)
            ticket[:4] = b'UNCT'; ticket[4] = profile; ticket[6:10] = b'test'
            ticket[10:18] = b'match123'; ticket[22:26] = bytes([0, 1, (1 << total) - 1, width])
            ticket[32:64] = key
            g.accept_ticket(bytes(ticket))
            assert lib.gateway_ticket(C.byref(state), bytes(ticket), 68)
            stride = 16 if width > 2 else 8
            cases = [
                (True,  0x00, 0x10, bytes(5) + bytes([width]) + bytes((i * 71 + 33) & 255 for i in range(stride)), 0),
                (True,  0x04, 0x20, bytes((i * 71 + 33) & 255 for i in range(37)), 6),
                (True,  0x04, 0x21, bytes((i * 71 + 33) & 255 for i in range(13)), 6),
                (False, 0x01, 0x12, bytes(5) + bytes([width]) + bytes((i * 71 + 33) & 255 for i in range(stride)), 1),
                (False, 0x05, 0x20, bytes((i * 71 + 33) & 255 for i in range(37)), 7),
                (False, 0x05, 0x21, bytes((i * 71 + 33) & 255 for i in range(13)), 7),
            ]
            if profile == 9:
                cases.append((True, 0x00, 0x24, bytes(5), 0))
                cases.append((False, 0x01, 0x23, bytes(12), 1))
            elif profile in (10, 11):
                cases.append((True, 0x00, 0x22, bytes(12), 0))
                cases.append((False, 0x01, 0x23, bytes(12), 1))
            for outgoing, flags, rt, data, domain in cases:
                p = make_uv3(0, flags, rt, data)
                n = len(p)
                if not outgoing:
                    p[-16:] = hmac.digest(key, bytes([domain]) + p[:-16], hashlib.sha256)[:16]
                expected = g.seal(bytes(p)) if outgoing else g.receive(bytes(p))
                actual = C.create_string_buffer(bytes(p))
                assert lib.gateway_packet(C.byref(state), actual, n, int(outgoing))
                assert actual.raw[:n] == expected
                if not outgoing:
                    p[12] ^= 1
                    bad = C.create_string_buffer(bytes(p))
                    assert g.receive(bytes(p)) is None and not lib.gateway_packet(C.byref(state), bad, n, 0)
            # Oversized/redundant wide input and truncation are rejected by both gateways.
            if width > 2:
                for bad_data in (
                    bytes(5) + bytes([width]) + bytes(8),            # wrong stride (8 instead of 16)
                    bytes(5) + bytes([width | 64]) + bytes(16),      # redundant on non-profile-7
                    bytes(5) + bytes([width | 64]) + bytes(32),      # redundant on non-profile-7
                ):
                    p = make_uv3(0, 0x00, 0x10, bad_data)
                    assert not g.valid(bytes(p), True)
                    assert not lib.gateway_packet(C.byref(state), C.create_string_buffer(bytes(p)), len(p), 1)
    for local, total, width in ((2, 4, 17), (1, 3, 17), (1, 2, 18), (1, 4, 16), (1, 4, 21), (1, 4, 49)):
        request = bytes([0x79, 9]) + b'BADCONF1' + bytes(8) + bytes([local, total, width]) + b'test'
        assert not lib.gateway_control(C.byref(State()), request, len(request))
        try:
            PacketGateway().control(request)
        except ValueError:
            pass
        else:
            raise AssertionError((local, total, width))
    print('PASS: Python/native UV3 widths 1..4, drop-in/lobby, input/admission/OOB MAC parity, tamper and malformed configuration/size rejection')
