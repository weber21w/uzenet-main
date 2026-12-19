#!/usr/bin/env python3
"""Check the UNFS boot-service contract/reference codec, not an AVR parser."""
import binascii
import struct
import zlib

from unfs_fat import InstallPlan, SectorWrite
from unfs_protocol import (ACK, NAK, DeviceDecoder, MAX_SECTORS, card_argument, completion_reply,
                           discovery_request, discovery_reply, parse_discovery_reply,
                           catalog_payload, parse_catalog_payload, crc16,
                           exit_request, progress_request, flash_request, frame, parse_read_reply, parse_request,
                           parse_completion_reply, greeting_reply, parse_greeting_reply,
                           program_request, quote_device, read_reply, read_request,
                           write_request, write_requests)


def rejects(function, *args):
    try:
        function(*args)
    except ValueError:
        return
    raise AssertionError(('accepted invalid input', function.__name__, args[:1]))


assert zlib.crc32(b'123456789') == 0xCBF43926
for size in (1, 511, 512, 513, 61440):
    executable = bytes((i * 37 + 11) & 255 for i in range(size))
    header = bytearray(512)
    header[:6] = b'UZEBOX'
    header[8:12] = size.to_bytes(4, 'little')
    header[0x14e:0x152] = zlib.crc32(executable).to_bytes(4, 'little')
    image = bytes(header) + executable
    command, body = parse_request(flash_request(image))
    assert command == b'F'
    assert body == executable + b'\xff' * (-size % 512)
    assert 512 <= len(body) <= 61440
    assert flash_request(image.ljust(61952, b'\xff')) == flash_request(image)
    for bad in (image[:-1], b'BADBOX'+image[6:], image[:7]+b'\1'+image[8:],
                image[:-1]+bytes([image[-1]^1]), image+b'x'*61952):
        rejects(flash_request, bad)
    dependent = bytearray(image)
    dependent[0x195] = 1
    rejects(flash_request, dependent)
print('Direct F codec OK: host validates header, executable-only padded body, full 60 KiB, invalid/dependent images rejected')
assert binascii.crc_hqx(b'123456789', 0) == 0x31C3
assert crc16(b'123456789') == 0x31C3 and crc16(b'') == 0
assert frame(b'X') == bytes.fromhex('000058fddb')
assert greeting_reply(3) == bytes.fromhex('06036330')
assert completion_reply(exit_request()) == bytes.fromhex('06fddb')
assert discovery_request() == b'L' and len(discovery_request()) == 1
assert quote_device(discovery_request()) == discovery_request()
assert discovery_reply() == b'UNFS'
parse_discovery_reply(discovery_reply())
for data in (b'', b'U', b'UNF', b'UNFX', b'UNFS\0', b'AT+OK'):
    rejects(parse_discovery_reply, data)
assert read_request(1, True) == b'\x04\0R\x01\0\0\0' + struct.pack('<H', binascii.crc_hqx(b'\x04\0R\x01\0\0\0', 0))
assert parse_request(read_request(1, False)) == (b'R', b'\0\x02\0\0')
assert parse_request(program_request(0x12345)) == (b'P', b'E#\x01\0')
assert parse_request(exit_request()) == (b'X', b'')
for flags in (1, 3, 5, 7, 9, 0x1F):
    reply = greeting_reply(flags)
    assert parse_greeting_reply(reply) == flags
    corrupted = bytearray(reply)
    corrupted[1] ^= 2
    rejects(parse_greeting_reply, corrupted)
rejects(parse_greeting_reply, bytes([NAK]))
assert parse_greeting_reply(greeting_reply(0)) == 0
assert card_argument(0x7FFFFF, False) == 0xFFFFFE00
assert card_argument(0xFFFFFFFF, True) == 0xFFFFFFFF
rejects(card_argument, 0x800000, False)
rejects(card_argument, -1, True)
rejects(card_argument, 0x100000000, True)
rejects(program_request, 1)

payload = bytes(range(256)) * 2
writes = [SectorWrite('data', index + 2048, payload) for index in range(MAX_SECTORS)]
request = write_request(writes, True)
assert len(request) == 65399 and len(request) < 65536
command, body = parse_request(request)
assert command == b'W' and len(body) == 126 * 519
for index in range(126):
    offset = index * 519
    assert int.from_bytes(body[offset:offset + 4], 'little') == index + 2048
    assert body[offset + 4] == (int(index == 0) | (int(index == 125) << 1))
    assert body[offset + 5:offset + 517] == payload
    assert body[offset + 517:offset + 519] == binascii.crc_hqx(payload, 0).to_bytes(2, 'big')
_, body = parse_request(write_request(writes[:2], False))
assert int.from_bytes(body[0:4], 'little') == 2048 * 512
assert int.from_bytes(body[519:523], 'little') == 2049 * 512
rejects(write_request, [], True)
rejects(write_request, writes + writes[:1], True)
# Explicit run boundaries retain arbitrary fragmentation and phase ordering
# within a single network window. No AVR address increment is required.
fragmented = [SectorWrite(phase, lba, payload) for phase, lba in
              [('data', 3), ('data', 4), ('data', 9), ('fat', 10), ('fat', 11), ('fat', 3)]]
_, body = parse_request(write_request(fragmented, True))
assert [body[i+4] for i in range(0, len(body), 519)] == [1, 2, 3, 1, 2, 3]
for count in range(1, 127):
    rejects(parse_request, frame(b'W', bytes(518 * count)))
rejects(parse_request, b'')
rejects(parse_request, frame(b'?'))
rejects(parse_request, frame(b'W', b'\0'))
rejects(parse_request, frame(b'W', b'\xfe'))
for data in (read_request(2048, True), program_request(2), exit_request(), request):
    rejects(parse_request, data[:-1])
    rejects(parse_request, data + b'\0')
    for offset in (0, len(data) // 2, len(data) - 1):
        altered = bytearray(data)
        altered[offset] ^= 1
        rejects(parse_request, altered)
for command in (request, program_request(2), exit_request()):
    reply = completion_reply(command)
    parse_completion_reply(reply, command)
    rejects(parse_completion_reply, bytes([ACK]), command)
    rejects(parse_completion_reply, bytes([NAK]), command)
    altered = bytearray(reply)
    altered[-1] ^= 1
    rejects(parse_completion_reply, altered, command)
rejects(parse_completion_reply, completion_reply(exit_request()), request)

# No '+' is ever adjacent to another '+' on AVR->ESP UART, even for a
# sector consisting entirely of plus signs or a TCP split after the quote.
for data in (bytes(range(256)), b'+' * 512, b'\0+\0++\0+++', bytes([ACK]), bytes([NAK])):
    wire = quote_device(data)
    assert b'++' not in wire
    for split in range(len(wire) + 1):
        decoder = DeviceDecoder()
        restored = decoder.feed(wire[:split]) + decoder.feed(wire[split:])
        decoder.finish()
        assert restored == data
decoder = DeviceDecoder()
assert decoder.feed(b'+') == b''
assert decoder.feed(b'\0') == b'+'
decoder.finish()
rejects(DeviceDecoder().feed, b'+x')
decoder.feed(b'+')
rejects(decoder.finish)
for sector in (payload, bytes(512), b'+' * 512):
    assert parse_read_reply(read_reply(sector)) == sector
bad = bytearray(read_reply(payload))
bad[-1] ^= 1
rejects(parse_read_reply, bad)
rejects(parse_read_reply, bytes([NAK]))

# Preserve phase boundaries without a round trip for each fragmented extent.
large_writes = tuple(SectorWrite('data', index*3, payload) for index in range(600)) + (
    SectorWrite('allocate', 1000, bytes(512)), SectorWrite('publish', 1001, bytes(512)))
plan = InstallPlan('BIG.UZE', 600 * 512, 0, 2, large_writes)
frames = list(write_requests(plan, True))
assert [len(parse_request(data)[1]) // 519 for data in frames] == [126, 126, 126, 126, 96, 1, 1]
assert [write for run in plan.runs() for write in run] == list(large_writes)
restored_addresses = []
for data in frames:
    command, body = parse_request(data)
    restored_addresses.extend(int.from_bytes(body[i:i+4], 'little') for i in range(0, len(body), 519))
assert restored_addresses == [write.lba for write in large_writes]
rejects(lambda: list(plan.runs(127)))
print('UNFS codec OK: CRC vectors, all command layouts, 126-sector window limit, SDSC/SDHC addresses, malformed/truncated/corrupted frames, ordered windows and plus quoting across every split')

header = bytearray(512)
header[:6] = b'UZEBOX'
header[8:12] = (61440).to_bytes(4, 'little')
header[14:46] = b'Example title'.ljust(32, b'\0')
for count in (0, 1, 16, 255):
    records = tuple(bytes(header) for _ in range(count))
    packet = catalog_payload(records)
    assert len(packet) == 3 + 512 * count
    assert parse_catalog_payload(packet) == records
    for bad in (packet[:-1], packet + b'\0', packet[:-1]+bytes([packet[-1]^1])):
        rejects(parse_catalog_payload, bad)
assert 255 * 512 == 130560
# Equal headers are legal: distinct files may have identical .uze metadata.
assert parse_catalog_payload(catalog_payload([header, header])) == (bytes(header), bytes(header))
rejects(catalog_payload, [header] * 256)
rejects(catalog_payload, [header[:-1]])
bad_header = bytearray(header); bad_header[7] = 1
rejects(catalog_payload, [bad_header])
bad_header[7] = 0; bad_header[8:12] = bytes(4)
rejects(catalog_payload, [bad_header])
bad_header[8:12] = (61441).to_bytes(4, 'little')
rejects(catalog_payload, [bad_header])
print('Catalog codec OK: 0..255 indexed headers, exact lengths, semantic/CRC checks and bounded internal/SPI cache sizes')

for width in range(39):
    request = progress_request(width)
    assert len(request) == 5 and parse_request(request) == (bytes([width + 1]), b'')
    parse_completion_reply(completion_reply(request), request)
for width in (-1, 39, 255):
    rejects(progress_request, width)
for request in (frame(bytes([0])), frame(bytes([40])), frame(bytes([1]), b'x')):
    rejects(parse_request, request)
print('Progress codec OK: all 39 positions, payload/bounds checks, ordinary CRC completion')
