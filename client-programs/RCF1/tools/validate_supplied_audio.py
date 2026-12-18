"""Check supplied MP3 provenance, packed records, and decoded mixer headroom."""
import hashlib
import json
import re
import struct
from pathlib import Path
from adpcm_codec import decode_adpcm4_fast16, decode_precedent

root = Path(__file__).resolve().parents[1]
header = (root / 'audio/title_adpcm4.h').read_text()
image = (root / 'audio/title.ad4').read_bytes()
number = lambda name: int(re.search(name + r' (\d+)U', header)[1])
count = number('M18_ADPCM_SEG_COUNT')
records = [tuple(map(int, r)) for r in re.findall(r'\{(\d+)UL,(\d+)U,(\d+)UL\}', header)]
assert len(records) == count + 8
assert image[10] == count and image[36:38] == bytes((8, 2))
assert len(image) == struct.unpack_from('<I', image, 20)[0]
assert image[:8] == b'M18AD4L3' and image[-8:] == b'M18AD4!3'
for kind, subset in [('SEGMENT', records[:count]), ('SFX', records[count:])]:
    line = re.search(r'#define M18_ADPCM_' + kind + r'_RUNTIME_INIT ([^\n]+)', header)[1]
    runtime = [tuple(map(int, r)) for r in re.findall(r'\{(\d+)UL,(\d+)U\}', line)]
    assert runtime == [(off, pairs) for off, pairs, samples in subset]

music = [(image[off:off+pairs*4], samples) for off, pairs, samples in records[:count]]
menu_count = number('M18_ADPCM_MENU_SEG_COUNT')
sources = [(name+'_music.json', b''.join(p for p, _ in subset),
            b''.join(decode_adpcm4_fast16(p, n) for p, n in subset))
           for name, subset in [('menu', music[:menu_count]), ('race', music[menu_count:])]]
assert sources[0][1] != sources[1][1]
for _, _, decoded in sources:
    assert abs(decoded[0]-decoded[-1]) <= 4
track_header = (root/'assets/track_catalog.h').read_text()
track_base = int(re.search(r'RCP_TRACK_SPI (0x[0-9a-f]+)UL', track_header)[1], 16)
assert len(image)+0x20000 <= track_base
for index, name in [(6, 'finish_jingle.json'), (7, 'count_down_jingle.json')]:
    off, pairs, samples = records[count+index]
    packed = image[off:off+pairs*2]
    assert samples == pairs*8
    sources.append((name, packed, decode_precedent(packed, 2, samples)))
for name, packed, decoded in sources:
    meta = json.loads((root / 'audio' / name).read_text())
    assert hashlib.sha256((root / meta['source']).read_bytes()).hexdigest() == meta['source_sha256']
    assert hashlib.sha256(packed).hexdigest() == meta['packed_sha256']
    assert len(decoded) == meta['samples']
    assert max(abs(v-128) for v in decoded) == meta['decoded_peak']
    assert all(abs(a-b) <= 128 for a, b in zip(decoded, decoded[1:]))
assert abs(sources[0][2][0]-128) <= 4 and abs(sources[0][2][-1]-128) <= 4
assert abs(sources[0][2][0]-sources[0][2][-1]) <= 4
assert number('M18_ADPCM_MUSIC_PEAK') + number('M18_ADPCM_SFX_PEAK') + 8 <= 127
print('PASS separate menu/race loops, countdown/finish provenance, packed hashes, runtime descriptors, seams and decoded headroom')
