"""Reference SPRS v2 fields with count-prefixed, lossless repeat packets."""
import struct
from repeat_format import encode as encode_packet, expand as expand_packet

PAYLOAD = 606
MAX_PAYLOAD = 20656
STRIDE = PAYLOAD + MAX_PAYLOAD
BASE = 0x15924


def rows(frame, version):
    assert frame[:5] == b'SPRS' + bytes([version])
    count, length, offsets_at, payload_at = struct.unpack_from('<HHHH', frame, 8)
    assert (count, offsets_at, payload_at) == (240, 64, PAYLOAD)
    assert len(frame) == PAYLOAD + length
    assert length <= (MAX_PAYLOAD if version == 2 else MAX_PAYLOAD-240)
    offsets = struct.unpack_from('<241H', frame, 64)
    assert offsets[0] == 0 and offsets[-1] == length
    for y, (start, end) in enumerate(zip(offsets, offsets[1:])):
        assert 0 <= start < end <= length
        row = frame[PAYLOAD+start:PAYLOAD+end]
        if version == 2:
            assert 15 <= len(row) <= 101 and len(row) % 2 == 1
            assert row[0] == len(row)-1
            row = row[1:]
        palette = frame[546+y//16*4:550+y//16*4]
        yield row, bytes((palette[i//4] >> (i%4*2)) & 3 for i in range(16))


def convert(frame, version):
    data = bytearray()
    offsets = [0]
    for row, palette in rows(frame, 3-version):
        if version == 2:
            packet = encode_packet(row, palette)
            data.extend(bytes([len(packet)]) + packet)
        else:
            data.extend(expand_packet(row))
        offsets.append(len(data))
    header = bytearray(frame[:64])
    header[4] = version
    struct.pack_into('<H', header, 10, len(data))
    result = bytes(header) + struct.pack('<241H', *offsets) + frame[546:606] + data
    # Check structural bounds independently on the generated field too.
    assert len(list(rows(result, version))) == 240
    return result


def encode(frame):
    return convert(frame, 2)


def expand(frame):
    return convert(frame, 1)
