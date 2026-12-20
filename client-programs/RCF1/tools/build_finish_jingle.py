#!/usr/bin/env python3
"""Replace finish SFX slot 6 from audio/finish.mp3, preserving other audio."""
import hashlib
import json
import re
import struct
import subprocess
import wave
from pathlib import Path
from adpcm_codec import encode_precedent, decode_precedent

ROOT = Path(__file__).resolve().parents[1]
RATE = 15180
SOURCE = ROOT / 'audio/finish.mp3'


def source_pcm(rate, source=SOURCE):
    pcm = subprocess.run(['ffmpeg', '-v', 'error', '-i', str(source),
                          '-ac', '1', '-ar', str(rate), '-f', 'u8', 'pipe:1'],
                         stdout=subprocess.PIPE, check=True).stdout
    if not pcm:
        raise ValueError('Finish MP3 decoded to no samples')
    return pcm + bytes([128]) * (-len(pcm) % 8)


def encode_finish(pcm):
    peak = max(1, max(abs(v - 128) for v in pcm))
    for ceiling in range(52, 0, -1):
        scaled = bytes(round(128 + (v - 128) * ceiling / peak) for v in pcm)
        packed = encode_precedent(scaled, 2)
        decoded = decode_precedent(packed, 2, len(pcm))
        if (max(abs(v - 128) for v in decoded) <= 52 and
                all(abs(a - b) <= 128 for a, b in zip(decoded, decoded[1:]))):
            return packed, decoded
    raise ValueError('Finish ADPCM did not meet the decoded headroom limit')


def compact_header(header):
    """Keep sample counts for validation, omit them from AVR runtime tables."""
    header = re.sub(r'^#define M18_ADPCM_\w+_RUNTIME_INIT[^\n]*\n', '', header, flags=re.M)
    count = int(re.search(r'M18_ADPCM_SEG_COUNT (\d+)U', header)[1])
    records = [tuple(map(int, m)) for m in re.findall(r'\{(\d+)UL,(\d+)U,(\d+)UL\}', header)]
    for name, group in [('SEGMENT', records[:count]), ('SFX', records[count:])]:
        header += '#define M18_ADPCM_' + name + '_RUNTIME_INIT ' + ', '.join(
            f'{{{o}UL,{p}U}}' for o, p, _ in group) + '\n'
    return header


def main():
    pcm = source_pcm(RATE)
    packed, decoded = encode_finish(pcm)
    pairs = len(packed) // 2
    if pairs > 65535:
        raise ValueError('Finish jingle exceeds the SFX lane length limit')
    header_path = ROOT / 'audio/title_adpcm4.h'
    image_path = ROOT / 'audio/title.ad4'
    header = header_path.read_text()
    music_count = int(re.search(r'M18_ADPCM_SEG_COUNT (\d+)U', header)[1])
    records = [tuple(map(int, m)) for m in
               re.findall(r'\{(\d+)UL,(\d+)U,(\d+)UL\}', header)]
    effects = records[music_count:]
    assert len(effects) in (7, 8), 'Expected finish slot 6 and optional countdown slot 7'
    offset = effects[6][0]
    image = image_path.read_bytes()
    assert offset == effects[5][0] + effects[5][1] * 2
    out = bytearray(image[:offset] + packed)
    if len(effects) == 8:
        o, p, n = effects[7]
        effects[7] = (len(out), p, n)
        out += image[o:o+p*2]
    payload_end = len(out)
    padding = -len(out) % 512
    if padding < 8:
        padding += 512
    out += bytes(padding)
    out[-8:] = b'M18AD4!3'
    struct.pack_into('<I', out, 12, payload_end - 512)
    struct.pack_into('<I', out, 20, len(out))
    effects[6] = (offset, pairs, len(pcm))
    descriptors = '#define M18_ADPCM_SFX_INIT ' + chr(92) + '\n    '
    descriptors += (', ' + chr(92) + '\n    ').join(
        f'{{{o}UL,{p}U,{n}UL}}' for o, p, n in effects) + '\n'
    start = header.index('#define M18_ADPCM_SFX_INIT')
    end = header.index('#define M18_ADPCM_SFX_FIRST_INIT')
    header = header[:start] + descriptors + header[end:]
    firsts = ', '.join(f'{{0x{out[o]:02x},0x{out[o+1]:02x}}}' for o, _, _ in effects)
    header = re.sub(r'#define M18_ADPCM_SFX_FIRST_INIT[^\n]*',
                    '#define M18_ADPCM_SFX_FIRST_INIT ' + firsts, header)
    header = re.sub(r'M18_ADPCM_FILE_BYTES \d+UL',
                    f'M18_ADPCM_FILE_BYTES {len(out)}UL', header)
    image_path.write_bytes(out)
    header_path.write_text(compact_header(header), encoding='utf-8')
    with wave.open(str(ROOT / 'audio/finish_2bit_preview.wav'), 'wb') as wav:
        wav.setnchannels(1)
        wav.setsampwidth(1)
        wav.setframerate(RATE)
        wav.writeframes(decoded)
    metadata = dict(source='audio/finish.mp3', source_sha256=hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
                    rate=RATE, samples=len(pcm), duration=len(pcm) / RATE,
                    pairs=pairs, decoded_peak=max(abs(v - 128) for v in decoded),
                    packed_sha256=hashlib.sha256(packed).hexdigest())
    (ROOT / 'audio/finish_jingle.json').write_text(json.dumps(metadata, indent=2) + '\n', encoding='utf-8')
    print(f'Finish MP3: {metadata["duration"]:.3f}s, decoded peak {metadata["decoded_peak"]}, audio bank {len(out)} bytes')


if __name__ == '__main__':
    main()
