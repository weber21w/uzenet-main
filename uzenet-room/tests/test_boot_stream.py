#!/usr/bin/env python3
"""Exercise the compiled C sender with deterministic byte I/O and time."""
import ctypes as C
import binascii
from pathlib import Path
import subprocess
import tempfile
import zlib
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'boot'))
from unfs_protocol import (SERVICE, flash_request, greeting_reply, completion_reply,
                           quote_device, frame as wire_frame, progress_request)
U8 = C.c_uint8
SEND = C.CFUNCTYPE(C.c_int, C.c_void_p, C.POINTER(U8), C.c_size_t)
RECEIVE = C.CFUNCTYPE(C.c_int, C.c_void_p, C.POINTER(U8), C.c_uint)
NOW = C.CFUNCTYPE(C.c_uint64, C.c_void_p)
SLEEP = C.CFUNCTYPE(None, C.c_void_p, C.c_uint)
# Explicit boundary expectations: slow links keep 32-byte chunks; fast
# traffic batches roughly 4 ms, bounded at 4 KiB even at the largest rate.
RATES = {0: 32, 1: 32, 800: 32, 8000: 32, 8249: 32, 8250: 33,
         40000: 160, 80000: 320, 800000: 3200, 1000000: 4000,
         1024000: 4096, 4294967295: 4096}


class IO(C.Structure):
    _fields_ = [('context', C.c_void_p), ('send', SEND), ('receive', RECEIVE),
                ('now_us', NOW), ('sleep_us', SLEEP), ('bytes_per_second', C.c_uint32)]


def rom(length=513):
    payload = bytes((i*37+11)&255 for i in range(length))
    header = bytearray(512)
    header[:6] = b'UZEBOX'
    header[6] = 1
    header[8:12] = length.to_bytes(4, 'little')
    header[0x14e:0x152] = zlib.crc32(payload).to_bytes(4, 'little')
    return bytes(header) + payload


def send(lib, data, ready=None, final=None, abort=None, fail_send=None,
         stalled_send=None, rate=0):
    payload = data[512:512+int.from_bytes(data[8:12], 'little')]
    try:
        request = flash_request(data)
    except ValueError:
        request = b''
    writes, ready = [], list(b'L' + greeting_reply(3) if ready is None else ready)
    if final is None:
        finals = list(completion_reply(request)) if request else [-1]
    else:
        finals = [final] if isinstance(final, int) else list(final)
    clock, stage, sent = 0, 'ready', 0
    def output(_, pointer, length):
        nonlocal clock, sent
        chunk = bytes(pointer[:length])
        writes.append((clock, chunk))
        if len(writes) == fail_send:
            return 0
        sent += length
        if len(writes) == stalled_send:
            clock += 700000
        return 1
    def receive(_, pointer, timeout):
        nonlocal clock, stage
        if stage == 'ready':
            if not ready:
                clock += timeout * 1000
                return 0
            byte = ready.pop(0)
            clock += 1000
            if not ready:
                stage = 'body'
        elif timeout == 0:
            if abort is None or sent < 70:
                return 0
            byte = abort
        else:
            byte = finals.pop(0) if finals else -1
        if byte < 0:
            return byte
        pointer[0] = byte
        return 1
    def sleep(_, duration):
        nonlocal clock
        clock += duration
    io = IO(None, SEND(output), RECEIVE(receive), NOW(lambda _: clock), SLEEP(sleep), rate)
    array = (U8 * len(data)).from_buffer_copy(data)
    result = lib.boot_stream_send(C.byref(io), array, len(data))
    return result, writes


def main():
    with tempfile.TemporaryDirectory(prefix='boot-stream-') as directory:
        library = Path(directory) / 'stream.so'
        wrapper = Path(directory) / 'stream.c'
        wrapper.write_text(f'#include "{ROOT / "boot_stream.c"}"\n'
                           'int boot_test_write(const boot_stream_io *io, const uint8_t *data, size_t size)\n'
                           '{ return boot_stream_write(io, data, size); }\n')
        subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-shared', '-fPIC', str(wrapper), '-o', str(library)], check=True)
        lib = C.CDLL(str(library))
        lib.boot_stream_send.argtypes = [C.POINTER(IO), C.POINTER(U8), C.c_size_t]
        lib.boot_test_write.argtypes = lib.boot_stream_send.argtypes
        lib.boot_stream_parse_rate.argtypes = [C.c_char_p, C.POINTER(C.c_uint32)]
        for text, expected in ((None, 800), (b'', 800), (b'1', 1), (b'800', 800),
                               (b'40000', 40000), (b'80000', 80000),
                               (b'1000000', 1000000),
                               (b'00080000', 80000), (b'4294967295', 4294967295)):
            value = C.c_uint32(1234)
            assert lib.boot_stream_parse_rate(text, C.byref(value)) == 1
            assert value.value == expected, (text, value.value)
        for text in (b'0', b'000', b'-1', b'+800', b' 800', b'800 ', b'80k',
                     b'800\n', b'1.5', b'4294967296', b'999999999999999999999999'):
            value = C.c_uint32(1234)
            assert lib.boot_stream_parse_rate(text, C.byref(value)) == 0
            assert value.value == 1234, 'invalid configuration changed the rate'
        for rate, chunk_limit in RATES.items():
            effective = rate or 800
            for length in (1, 255, 256, 257, 512, 513, 61440):
                image = rom(length)
                for padded in (image, image.ljust(61952, b'\xff')):
                    result, writes = send(lib, padded, rate=rate)
                    assert result == 0 and b''.join(chunk for _, chunk in writes) == b'UNFS' + SERVICE + flash_request(image)
                    frame = b''.join(chunk for _, chunk in writes[1:])
                    assert len(frame) == ((length + 511) // 512) * 512 + 5
                    assert int.from_bytes(frame[-2:], 'little') == binascii.crc_hqx(frame[:-2], 0)
                    assert writes[0][1] == b'UNFS' + SERVICE
                    assert all(len(chunk) <= chunk_limit for _, chunk in writes[1:])
                    if length == 61440:
                        assert len(writes[1][1]) == chunk_limit
                    for (start, chunk), (next_start, _) in zip(writes[1:], writes[2:]):
                        assert next_start - start == (len(chunk)*1000000 + effective-1)//effective
        image = rom()
        # Each CRC byte is checked, and truncated replies are ambiguous.
        for reply, field, expected in ((greeting_reply(3), 'ready', 4),
                                       (completion_reply(flash_request(image)), 'final', 5)):
            for offset in (-2, -1):
                damaged = bytearray(reply)
                damaged[offset] ^= 1
                assert send(lib, image, **{field: damaged})[0] == expected
            assert send(lib, image, **{field: reply[:-1]})[0] == expected
        pending = quote_device(b'?\x03\x06\x15++')
        assert send(lib, image, ready=b'L'+pending+greeting_reply(3))[0] == 0
        # The ESP release fence is the existing LINK_PING. It rejects a
        # takeover before the greeting and never emits a ROM frame.
        for prelude in (b'', b'L', pending, b'L'+pending):
            result, writes = send(lib, image, ready=prelude+b'\x37')
            assert result == 10
            assert b''.join(chunk for _, chunk in writes) == b'UNFS'+SERVICE+b'\x38'
        assert send(lib, image, ready=b'\x37', fail_send=2)[0] == 4
        # The same value inside a valid greeting body remains ordinary data.
        assert send(lib, image, ready=greeting_reply(0x37))[0] == 0
        invalid = (b'', b'UZEBOX', image[:-1], b'BADBOX' + image[6:],
                   image[:7] + b'\1' + image[8:], image[:-1] + bytes([image[-1]^1]))
        for data in invalid:
            assert send(lib, data) == (1, [])
        for data in (image.ljust(61953, b'\0'), image[:0x195] + b'\1' + image[0x196:]):
            assert send(lib, data) == (2, [])
        for options, expected in (({'ready': (0x15,)}, 3), ({'ready': ()}, 4),
                                  ({'ready': (0xAA,)}, 4), ({'abort': 0x15}, 3),
                                  ({'abort': 6}, 5), ({'abort': -1}, 5),
                                  ({'fail_send': 1}, 4), ({'fail_send': 3}, 5),
                                  ({'final': -1}, 5), ({'final': 0x15}, 3), ({'final': 0x55}, 5)):
            result, writes = send(lib, image, **options)
            assert result == expected, (options, result)
            if 'ready' in options:
                assert len(writes) == 1
            if 'abort' in options:
                assert sum(len(chunk) for _, chunk in writes) < len(image)
        large_image = rom(61440)
        for rate in RATES:
            effective = rate or 800
            result, writes = send(lib, large_image, stalled_send=3, rate=rate)
            assert result == 0
            assert writes[3][0] - writes[2][0] >= 700000
            assert writes[4][0] - writes[3][0] == (len(writes[3][1])*1000000+effective-1)//effective, 'sender caught up with a burst'
            assert send(lib, large_image, rate=rate, abort=0x15)[0] == 3
            assert send(lib, large_image, rate=rate, final=-1)[0] == 5
        # Separate transfers do not inherit a previous transfer's fast setting.
        _, fast = send(lib, large_image, rate=1000000)
        _, slow = send(lib, image)
        assert fast[2][0]-fast[1][0] == 4000
        assert slow[2][0]-slow[1][0] == 40000
        # An immediate W ACK must remain queued for the completion reader,
        # even when the pipelined five-byte progress frame straddles a chunk.
        for rate in RATES:
            for count in range(1, 127):
                request = wire_frame(b'W', bytes(519*count))
                wire = request + progress_request(19)
                written, polls, chunks, clock = bytearray(), [], [], [0]
                def output(_, pointer, size):
                    chunks.append(size)
                    written.extend(pointer[:size])
                    return 1
                def receive(_, pointer, timeout):
                    assert timeout == 0
                    polls.append(len(written))
                    if len(written) >= len(request):
                        pointer[0] = 6  # Receiver has already finished W.
                        return 1
                    return 0
                def sleep(_, duration):
                    clock[0] += duration
                io = IO(None, SEND(output), RECEIVE(receive), NOW(lambda _: clock[0]), SLEEP(sleep), rate)
                array = (U8 * len(wire)).from_buffer_copy(wire)
                result = lib.boot_test_write(C.byref(io), array, len(wire))
                assert result == 0, ('premature W completion consumed', rate, count, len(written), len(wire))
                assert written == wire and max(chunks) <= RATES[rate]
                assert all(offset < len(request) for offset in polls)
        # Short/control frames and every remainder through the maximum chunk
        # preserve all bytes, including the final-six-byte ACK fence.
        for size in range(1, 8200):
            wire = bytes(size)
            chunks = []
            io = IO(None, SEND(lambda _, p, n: chunks.append(bytes(p[:n])) or 1),
                    RECEIVE(lambda *_: 0), NOW(lambda _: 0), SLEEP(lambda *_: None), 1024000)
            array = (U8 * size).from_buffer_copy(wire)
            assert lib.boot_test_write(C.byref(io), array, size) == 0
            assert b''.join(chunks) == wire
            assert all(0 < len(chunk) <= 4096 for chunk in chunks)
            assert size < 6 or len(chunks[-1]) >= 6
    print('PASS: C boot sender validates every size boundary; prefix/ACK gates data; '
          'default/1MB/s/custom per-transfer rates and bounded batches, strict configuration bounds, '
          'no catch-up bursts, early NAK, all 126 pipelined W boundaries and ambiguous completion handling')


if __name__ == '__main__':
    main()
