"""Strict, bounded admission filters matching the seven shipped AVR players.
SPDX-License-Identifier: GPL-3.0-or-later
"""
import gzip
import io
import struct
import zlib

MOUNTS = {'/music/mod': 'mod', '/music/vgm/psg': 'psg',
          '/music/vgm/gb': 'gb', '/music/vgm/vb': 'vb',
          '/music/vgm/ws': 'ws', '/music/vgm/pokey': 'pokey',
          '/music/vgm/nes': 'nes'}
CLOCKS = {0x0c:'sn', 0x10:'ym2413', 0x2c:'ym2612', 0x30:'ym2151',
          0x38:'segapcm', 0x40:'rf5c68', 0x44:'ym2203', 0x48:'ym2608',
          0x4c:'ym2610', 0x50:'ym3812', 0x54:'ym3526', 0x58:'y8950',
          0x5c:'ymf262', 0x60:'ymf278b', 0x64:'ymf271', 0x68:'ymz280b',
          0x6c:'rf5c164', 0x70:'pwm', 0x74:'ay', 0x80:'gb', 0x84:'nes',
          0x88:'multipcm', 0x8c:'upd7759', 0x90:'okim6258', 0x98:'okim6295',
          0x9c:'k051649', 0xa0:'k054539', 0xa4:'huc6280', 0xa8:'c140',
          0xac:'k053260', 0xb0:'pokey', 0xb4:'qsound', 0xb8:'scsp',
          0xc0:'ws', 0xc4:'vb', 0xc8:'saa1099', 0xcc:'es5503',
          0xd0:'es5506', 0xd8:'x1-010', 0xdc:'c352', 0xe0:'ga20'}
WRITES = {'psg': {0x50:1, 0x4f:1, 0xa0:2}, 'gb': {0xb3:2},
          'nes': {0xb4:2}, 'pokey': {0xbb:2}, 'ws': {0xbc:2,0xc6:3},
          'vb': {0xc7:3}}


class Incompatible(ValueError):
    pass


def require(condition, reason):
    if not condition:
        raise Incompatible(reason)


def u32(data, offset):
    require(offset + 4 <= len(data), 'truncated header')
    return struct.unpack_from('<I', data, offset)[0]


def mod(data):
    require(len(data) >= 1084, 'short MOD header')
    require(data[1080:1084] in (b'M.K.', b'M!K!'), 'not a standard 31-sample four-channel MOD')
    require(1 <= data[950] <= 128, 'invalid order count')
    # UzeMOD scans the entire order table, including unused entries.
    require(max(data[952:1080]) < 128, 'invalid pattern index')
    pattern_end = 1084 + (max(data[952:1080]) + 1) * 1024
    require(pattern_end <= len(data), 'truncated patterns')
    samples = 0
    for i in range(31):
        h = data[20+i*30:50+i*30]
        size, loop, length = (int.from_bytes(h[a:a+2], 'big') * 2 for a in (22,26,28))
        require(h[24] <= 15 and h[25] <= 64, 'invalid sample tuning/volume')
        require(length <= 2 or loop + length <= size, 'sample loop outside sample')
        samples += size
    require(pattern_end + samples <= len(data), 'truncated sample data')
    for pos in range(1084, pattern_end, 4):
        require(((data[pos] & 0xf0) | (data[pos+2] >> 4)) <= 31, 'invalid sample number')
    # The current AVR loader recognizes M.K.; these two standard signatures
    # have identical four-channel layout. Change no pattern or sample bytes.
    if data[1080:1084] == b'M!K!':
        data = data[:1080] + b'M.K.' + data[1084:]
    return data


def vgm(data, profile):
    require(len(data) >= 0x40 and data[:4] == b'Vgm ', 'not VGM')
    version = u32(data,8)
    require(0x100 <= version <= 0x171, 'unsupported VGM version')
    require(u32(data,4) > 0, 'missing VGM EOF offset')
    end = u32(data,4) + 4
    require(end == len(data), 'VGM EOF does not match file size')
    start = u32(data,0x34) + 0x34 if version >= 0x150 and u32(data,0x34) else 0x40
    require(0x40 <= start < end, 'invalid VGM data offset')
    allowed = {'sn','ay'} if profile == 'psg' else {profile}
    active = {}
    for offset, chip in CLOCKS.items():
        if offset + 4 <= start:
            clock = u32(data,offset)
            if clock:
                require(chip in allowed and clock & 0x3fffffff, 'unsupported sound chip: '+chip)
                require(not clock & 0x80000000, 'unsupported chip variant or expansion')
                require(not clock & 0x40000000 or profile == 'pokey', 'unsupported dual chip')
                active[chip] = clock
    require(active and (profile != 'psg' or len(active) == 1), 'missing or mixed chip clocks')
    gd3 = u32(data,0x14)
    if gd3:
        tag = 0x14 + gd3
        require(start <= tag <= end-12 and data[tag:tag+4] == b'Gd3 ', 'invalid GD3 pointer')
        length = u32(data,tag+8)
        require(length % 2 == 0 and length <= 65536 and tag+12+length <= end, 'invalid GD3 size')
        stream_end = tag
    else:
        stream_end = end
    loop = 0x1c + u32(data,0x1c) if u32(data,0x1c) else 0
    pos, ticks, writes, ended = start, 0, 0, False
    loop_ticks = None
    while pos < stream_end:
        if pos == loop:
            loop_ticks = ticks
        op = data[pos]
        pos += 1
        if op == 0x66:
            ended = True
            break
        if op == 0x61:
            require(pos+2 <= stream_end, 'truncated wait')
            ticks += int.from_bytes(data[pos:pos+2],'little')
            pos += 2
        elif op in (0x62,0x63):
            ticks += 735 if op == 0x62 else 882
        elif 0x70 <= op <= 0x7f:
            ticks += (op & 15) + 1
        elif op == 0x67:
            # The AVR's DMC cache expects a flat sample image, not the
            # address-prefixed standard VGM NES RAM-block layout. Do not
            # silently offer tracks missing their sampled percussion.
            require(False, 'data blocks require player-specific conversion')
        elif op in WRITES[profile]:
            count = WRITES[profile][op]
            require(pos+count <= stream_end, 'truncated register write')
            if op in (0xb3,0xb4,0xa0,0xbb):
                require(not data[pos] & 0x80 or (profile == 'pokey' and active['pokey'] & 0x40000000),
                        'second-chip register write')
            if op == 0xb4:
                require(data[pos] < 0x18, 'NES expansion register')
                require(not (data[pos] == 0x15 and data[pos+1] & 0x10), 'NES DMC requires conversion')
            if op == 0xa0:
                require(data[pos] < 16, 'invalid AY register')
            if op == 0xbb:
                require(data[pos] & 0x7f < 16, 'invalid POKEY register')
            if op == 0xb3:
                require(data[pos] < 0x40, 'invalid Game Boy register')
            if profile == 'psg':
                require(('ay' if op == 0xa0 else 'sn') in active, 'clock/command mismatch')
            if op != 0x4f:
                writes += 1
            pos += count
        else:
            raise Incompatible('unsupported VGM command: %02x' % op)
    require(ended and ticks and writes, 'missing end, waits or sound writes')
    require(not loop or loop_ticks is not None, 'loop is not a command boundary')
    require(not loop or ticks > loop_ticks, 'zero-wait playback loop')
    return data


def validate(raw, profile, maximum):
    require(profile in MOUNTS.values(), 'unknown player profile')
    require(0 < maximum <= 16*1024*1024, 'invalid capacity')
    if raw[:2] == b'\x1f\x8b':
        require(profile != 'mod', 'compressed MOD is not a normal MOD file')
        try:
            with gzip.GzipFile(fileobj=io.BytesIO(raw)) as stream:
                raw = stream.read(maximum+1)
        except (OSError, EOFError, zlib.error) as error:
            raise Incompatible('invalid VGZ') from error
    require(0 < len(raw) <= maximum, 'file exceeds player capacity')
    return mod(raw) if profile == 'mod' else vgm(raw,profile)
