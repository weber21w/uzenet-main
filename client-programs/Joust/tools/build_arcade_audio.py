#!/usr/bin/env python3
"""Build a reproducible 128 KiB SD/SPI-RAM audition pack, not an enabled mixer.

Requires ffmpeg for band-limited resampling. Original WAVs remain untouched.
The directory order is a sample catalog, NOT the 7800 ScheduleSfx ID order.
"""
import argparse
from array import array
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import re
import struct
import subprocess
import wave
import zipfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
RATE = 15720  # 262 scanlines per 60 Hz field, vertical sync included.
CAPACITY = 128 * 1024
NAMES = ('egg-pickup-air', 'enemy-respawn', 'flap', 'flap-hold', 'grabbed',
         'hatch', 'lose', 'ptero', 'ptero-alt', 'rescue', 'skid', 'start',
         'steps', 'unknown', 'bounce', 'coin', 'death', 'deflect', 'egg-pickup')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archive', type=Path, required=True)
    parser.add_argument('--out', type=Path, default=ROOT / 'default/audio-preview')
    args = parser.parse_args()
    spec = importlib.util.spec_from_file_location('codec', ROOT / 'audio/megabomber-reference/adpcm_codec.py')
    codec = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(codec)
    # Check every transition against the actual AVR decoder table before encoding.
    lut = (ROOT / 'audio/megabomber-reference/generated/spiram_adpcm4_music_lut.inc').read_text()
    actual = bytes(int(n) for line in lut.splitlines() if '.byte' in line
                   for n in re.findall(r'\d+', line.split('.byte', 1)[1].split('/*')[0]))
    expected = bytearray()
    for state in range(16):
        for code in range(16):
            next_state, delta = codec.adpcm4_fast16_transition(state, code)
            expected.extend((delta & 255, next_state))
    assert actual == expected, 'Host encoder and AVR decoder tables differ'
    args.out.mkdir(parents=True, exist_ok=True)
    entries, payload, catalog = [], bytearray(), []
    offset = 32 + 16 * len(NAMES)
    with zipfile.ZipFile(args.archive) as archive:
        for index, name in enumerate(NAMES):
            original = archive.read(name + '.wav')
            # The 315-second skid master is mostly repeated material. Keep a
            # half-second candidate for audition; do not mark it as a proven loop.
            crop = []
            source_crop = None
            if name == 'skid':
                with wave.open(io.BytesIO(original), 'rb') as master:
                    assert master.getnchannels() == 1 and master.getsampwidth() == 2
                    window = master.getframerate() // 2
                    # Most of this master is silence. Select the loudest complete
                    # half-second window rather than cropping a silent lead-in.
                    blocks = []
                    while True:
                        raw = master.readframes(window)
                        if len(raw) != window*2:
                            break
                        values = array('h', raw)
                        blocks.append(sum(v*v for v in values))
                    chosen = max(range(len(blocks)), key=blocks.__getitem__)
                    assert blocks[chosen] > window*256, 'Skid master has no audible candidate'
                    source_crop = [chosen/2, chosen/2 + .5]
                    crop = ['-ss', str(source_crop[0]), '-t', '0.5']
            pcm = subprocess.check_output(['ffmpeg', '-v', 'error', '-i', 'pipe:0',
                       *crop, '-ac', '1', '-ar', str(RATE), '-f', 'u8', 'pipe:1'], input=original)
            assert pcm and len(pcm) <= 65534, (name, len(pcm))
            if len(pcm) & 1:
                pcm += pcm[-1:]
            packed = codec.encode_adpcm4_fast16(pcm)
            decoded = codec.decode_adpcm4_fast16(packed, len(pcm))
            assert len(decoded) == len(pcm) == 2 * len(packed)
            checksum = zlib.crc32(packed)
            entries.append(struct.pack('<IIHHI', offset, len(packed), len(pcm), 0, checksum))
            catalog.append(dict(index=index, name=name, offset=offset, bytes=len(packed),
                samples=len(pcm), duration_seconds=len(pcm)/RATE, crc32=f'{checksum:08x}',
                source_sha256=hashlib.sha256(original).hexdigest(),
                source_crop_seconds=source_crop,
                loop_verified=False,
                rms_error=(sum((a-b)**2 for a,b in zip(pcm,decoded))/len(pcm))**.5))
            with wave.open(str(args.out / (name + '.wav')), 'wb') as preview:
                preview.setparams((1, 1, RATE, len(decoded), 'NONE', 'not compressed'))
                preview.writeframes(decoded)
            payload.extend(packed)
            offset += len(packed)
    body = b''.join(entries) + payload
    pack = struct.pack('<8sHHII12s', b'JOUST4\0\1', RATE, len(NAMES), offset,
                       zlib.crc32(body), bytes(12)) + body
    assert len(pack) == offset <= CAPACITY, f'Pack exceeds 128 KiB: {offset}'
    # Parse the serialized image, verifying bounds and each clip CRC.
    for index in range(len(NAMES)):
        start, size, count, flags, crc = struct.unpack_from('<IIHHI', pack, 32+index*16)
        assert 32+16*len(NAMES) <= start < start+size <= len(pack)
        assert size*2 == count and flags == 0
        assert zlib.crc32(pack[start:start+size]) == crc
    (args.out / 'JOUST.SFX').write_bytes(pack)
    report = dict(format_version=1, codec='megabomber-adpcm4-fast16', sample_rate=RATE,
        capacity=CAPACITY, bytes=len(pack), spare_bytes=CAPACITY-len(pack),
        sha256=hashlib.sha256(pack).hexdigest(), decoder_transitions_checked=256,
        playback_enabled=False, samples=catalog,
        note='Audition pack. Skid crop needs listening and loop selection; gameplay sound ID mapping and SD loader/mixer remain unimplemented.')
    (args.out / 'manifest.json').write_text(json.dumps(report, indent=2)+'\n')
    print(f'{len(NAMES)} clips: {len(pack):,}/{CAPACITY:,} bytes; {CAPACITY-len(pack):,} spare')
    print(args.out / 'manifest.json')


if __name__ == '__main__':
    main()
