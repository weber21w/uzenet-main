"""Reference wire codec for UNFS boot service; see ../UNFS.txt.

This is a server-side codec, not an AVR receiver or a TCP/TLS implementation.
GPL-3.0-or-later.
"""
import binascii
import struct
import zlib

MAGIC = b'UNFS'
DISCOVER, ACK, NAK = 0x4C, 0x06, 0x15
READ, WRITE, PROGRAM, EXIT, FLASH = b'R', b'W', b'P', b'X', b'F'
SERVICE = b'\x1b'
MAX_SECTORS = 126
RECORD_SIZE = 4 + 1 + 512 + 2
CATALOG_RECORD_SIZE = 512


def crc16(data, initial=0):
    """BL5 SD CRC16/XMODEM: poly 0x1021, init zero, no final XOR."""
    return binascii.crc_hqx(data, initial)


def discovery_request():
    """Idempotent raw-mode netroot ROM-list request, on either transport."""
    return bytes([DISCOVER])


def discovery_reply():
    """Fixed availability marker only; no version, payload or checksum."""
    return MAGIC


def parse_discovery_reply(data):
    if bytes(data) != MAGIC:
        raise ValueError('invalid discovery reply')


def catalog_payload(headers):
    """After explicit catalog-ready ACK: count, headers, one CRC16.

    This is not appended to the bare discovery reply. AVR/UI integration is
    pending; only the separately linked receiver prototype consumes it.
    """
    headers = tuple(headers)
    if len(headers) > 255:
        raise ValueError('catalog has more than 255 entries')
    data = bytearray([len(headers)])
    for header in headers:
        header = bytes(header)
        if len(header) != 512 or header[:6] != b'UZEBOX' or header[7] != 0:
            raise ValueError('requires an ATmega644 .uze header')
        if not 1 <= int.from_bytes(header[8:12], 'little') <= 61440:
            raise ValueError('invalid executable size')
        data.extend(header)
    return bytes(data) + struct.pack('<H', crc16(data))


def parse_catalog_payload(data):
    data = bytes(data)
    if not data or len(data) != 3 + data[0] * CATALOG_RECORD_SIZE:
        raise ValueError('invalid catalog length')
    if crc16(data[:-2]) != struct.unpack_from('<H', data, len(data)-2)[0]:
        raise ValueError('catalog CRC16 mismatch')
    headers = tuple(data[offset:offset+512]
                    for offset in range(1, len(data)-2, CATALOG_RECORD_SIZE))
    catalog_payload(headers)  # Server-side semantic checks; index is the ROM ID.
    return headers


def card_argument(lba, sdhc):
    if not 0 <= lba <= (0xFFFFFFFF if sdhc else 0x7FFFFF):
        raise ValueError('sector cannot be represented by card command')
    return lba if sdhc else lba << 9


def frame(command, body=b''):
    if len(command) != 1 or len(body) > 65535:
        raise ValueError('invalid frame size')
    data = struct.pack('<H', len(body)) + command + body
    return data + struct.pack('<H', crc16(data))


def progress_request(cells):
    """Completed six-pixel cells (0..38); empty frame, position in opcode."""
    if not 0 <= cells <= 38:
        raise ValueError('progress must be 0..38 cells')
    return frame(bytes([cells + 1]))


def read_request(lba, sdhc):
    return frame(READ, struct.pack('<I', card_argument(lba, sdhc)))


def write_request(writes, sdhc):
    writes = tuple(writes)
    if not 1 <= len(writes) <= MAX_SECTORS:
        raise ValueError('write window must have 1..126 sectors')
    records = []
    for index, write in enumerate(writes):
        if len(write.data) != 512:
            raise ValueError('sector must have 512 bytes')
        start = index == 0 or writes[index-1].lba + 1 != write.lba or writes[index-1].phase != write.phase
        end = index == len(writes)-1 or write.lba + 1 != writes[index+1].lba or write.phase != writes[index+1].phase
        records.append(struct.pack('<IB', card_argument(write.lba, sdhc), int(start) | (int(end) << 1)) + write.packet())
    return frame(WRITE, b''.join(records))


def write_requests(plan, sdhc):
    # Preserve the planner's data/FAT/publish/free/FSInfo ordering. A window
    # contains explicit card addresses, so no client-side LBA arithmetic.
    for run in plan.runs(MAX_SECTORS):
        yield write_request(run, sdhc)


def program_request(first_cluster):
    if not 2 <= first_cluster <= 0x0FFFFFEF:
        raise ValueError('invalid first cluster')
    return frame(PROGRAM, struct.pack('<I', first_cluster))


def exit_request():
    return frame(EXIT)


def flash_request(image):
    """Validated UZE executable only, rounded to sectors; loading is bar-only.

    Asset-bearing ROMs must use complete-file SD installation instead.
    """
    image = bytes(image)
    if len(image) < 512 or image[:6] != b'UZEBOX' or image[7]:
        raise ValueError('expected an ATmega644 .uze header')
    length = int.from_bytes(image[8:12], 'little')
    if not 1 <= length <= 61440 or len(image) < 512 + length:
        raise ValueError('invalid executable size')
    if int.from_bytes(image[0x195:0x199], 'little') or len(image) > 61952:
        raise ValueError('appended assets require complete-file SD installation')
    if zlib.crc32(image[512:512 + length]) != int.from_bytes(image[0x14e:0x152], 'little'):
        raise ValueError('invalid executable CRC32')
    image = image[512:512 + length]
    return frame(FLASH, image + b'\xff' * (-length % 512))


def parse_request(data):
    data = bytes(data)
    if len(data) < 5:
        raise ValueError('truncated frame')
    length = struct.unpack_from('<H', data)[0]
    command, body = data[2:3], data[3:-2]
    if len(data) != length + 5:
        raise ValueError('truncated or extra frame data')
    valid = ((1 <= command[0] <= 39 and length == 0) or
             (command in (READ, PROGRAM) and length == 4) or
             (command == EXIT and length == 0) or
             (command == FLASH and 512 <= length <= 61440 and length % 512 == 0) or
             (command == WRITE and 0 < length <= MAX_SECTORS * RECORD_SIZE and length % RECORD_SIZE == 0))
    if not valid:
        raise ValueError('invalid command or payload length')
    if crc16(data[:-2]) != struct.unpack_from('<H', data, len(data) - 2)[0]:
        raise ValueError('frame CRC16 mismatch')
    return command, body


def quote_device(data):
    """Only device TX is quoted: '+' -> '+\0', preventing modem '+++' exits."""
    return bytes(data).replace(b'+', b'+\0')


class DeviceDecoder:
    """Server decoder; TCP chunks may end between '+' and its padding zero."""
    def __init__(self):
        self.padding = False

    def feed(self, data):
        output = bytearray()
        for byte in data:
            if self.padding:
                if byte:
                    raise ValueError('invalid device plus padding')
                output.append(0x2B)
                self.padding = False
            elif byte == 0x2B:
                self.padding = True
            else:
                output.append(byte)
        return bytes(output)

    def finish(self):
        if self.padding:
            raise ValueError('truncated device plus padding')


def block_reply(data):
    data = bytes(data)
    return quote_device(bytes([ACK]) + data + struct.pack('<H', crc16(data)))


def parse_block_reply(wire, size):
    decoder = DeviceDecoder()
    data = decoder.feed(wire)
    decoder.finish()
    if data == bytes([NAK]):
        raise ValueError('device rejected operation')
    if len(data) != size + 3 or data[0] != ACK:
        raise ValueError('invalid block reply')
    if crc16(data[1:1 + size]) != struct.unpack_from('<H', data, 1 + size)[0]:
        raise ValueError('block reply CRC16 mismatch')
    return data[1:1 + size]


def greeting_reply(flags):
    if not 0 <= flags <= 255:
        raise ValueError('invalid flags')
    return block_reply(bytes([flags]))


def parse_greeting_reply(wire):
    flags = parse_block_reply(wire, 1)[0]
    return flags


def read_reply(data):
    if len(data) != 512:
        raise ValueError('read reply must contain one sector')
    return block_reply(data)


def parse_read_reply(wire):
    return parse_block_reply(wire, 512)


def completion_reply(request):
    command, _ = parse_request(request)
    if command == READ:
        raise ValueError('read needs a data reply')
    # Echo the existing request checksum: the AVR keeps its CRC registers,
    # and a corrupted NAK cannot masquerade as successful completion.
    return quote_device(bytes([ACK]) + request[-2:])


def parse_completion_reply(wire, request):
    command, _ = parse_request(request)
    if command == READ:
        raise ValueError('read needs a data reply')
    decoder = DeviceDecoder()
    data = decoder.feed(wire)
    decoder.finish()
    if data != bytes([ACK]) + request[-2:]:
        raise ValueError('rejected, damaged or mismatched completion reply')
