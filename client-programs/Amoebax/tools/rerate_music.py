#!/usr/bin/env python3
"""Re-encode the committed music at the mixer's rate when the FLACs are absent.

The mixer plays 262 samples per field (15,720 Hz). Older bundles were encoded
for 253 (15,180 Hz) and would play 3.6% sharp and fast. This decodes each track
from data/amoebax_audio.bin, resamples it with FFmpeg, and runs the normal
builder; effects are rebuilt from Assets/*.raw. Prefer build_adpcm_audio.py
whenever the original FLACs are available.
"""
import re
import subprocess
import build_adpcm_audio as b
from adpcm_codec import adpcm4_fast16_transition


def decode4(packed):
    table = [[adpcm4_fast16_transition(s, c) for c in range(16)] for s in range(16)]
    accum, state = 128, 0
    out = bytearray()
    for byte in packed:
        for code in (byte & 15, byte >> 4):
            state, delta = table[state][code]
            accum = (accum + delta) & 255
            out.append(accum)
    return bytes(out)


def main():
    data = b.ROOT / 'data'
    header = (data / 'amoebax_audio.h').read_text()
    image = (data / 'amoebax_audio.bin').read_bytes()
    found = re.search(r'AX_AUDIO_RATE (\d+)u', header)
    old = int(found[1]) if found else 15180
    if old == b.RATE:
        raise SystemExit('Music is already encoded at %d Hz.' % old)
    rows = [tuple(map(int, m)) for m in re.findall(r'\{(\d+)UL,(\d+),\{\d+,\d+,\d+,\d+\}\}', header)]
    tracks = [tuple(map(int, m)) for m in re.findall(r'\{(\d+),(\d+)\}', re.search(r'AX_AUDIO_TRACKS (.*)', header)[1])]
    if len(tracks) != len(b.TRACKS) or tracks[-1][1] != len(rows):
        raise SystemExit('Unrecognized audio header.')
    music = {}
    for name, (first, end) in zip(b.TRACKS, tracks):
        pcm = b''.join(decode4(image[o:o+n*4]) for o, n in rows[first:end])
        music[name] = subprocess.run(['ffmpeg', '-v', 'error', '-f', 'u8', '-ar', str(old), '-ac', '1', '-i', 'pipe:0',
                                      '-ar', str(b.RATE), '-f', 'u8', 'pipe:1'], input=pcm, check=True, capture_output=True).stdout
        print('%-8s %8d -> %8d samples' % (name, len(pcm), len(music[name])))
    b.build(music_pcm=music)


if __name__ == '__main__':
    main()
