"""Check generated stream bounds, decoder tables, and release payload."""
from pathlib import Path
import re, sys, struct
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'tools'))
from adpcm_codec import adpcm4_fast16_transition, encode_precedent
from build_adpcm_audio import encode4
header = (root/'data/amoebax_audio.h').read_text()
audio = (root/'data/amoebax_audio.bin').read_bytes()
bg = (root/'data/amoebax_sd.bin').read_bytes()
bundle = (root/'data/amoebax_adpcm_bundle.bin').read_bytes()
assert bundle == bg + bytes(-len(bg)%512) + audio
release=(root/'default/Amoebax.uze').read_bytes()
assert release[61952:]==bundle
assert release[0x199]==32  # 2 MiB SPI RAM hint for CUzeBox's automatic setting
assert struct.unpack_from('<I',bg,12)[0]==len(bg)
assert int(re.search(r'AX_AUDIO_BYTES (\d+)',header)[1])==len(audio)
assert int(re.search(r'AX_AUDIO_BUNDLE_OFFSET (\d+)',header)[1])==(len(bg)+511)//512*512
resident=int(re.search(r'AX_AUDIO_RESIDENT_BYTES (\d+)',header)[1])
ram_bytes=int(re.search(r'AX_AUDIO_RAM_BYTES (\d+)',header)[1])
assert resident%512==0 and ram_bytes<2*1024*1024
track_line=next(line for line in header.splitlines() if line.startswith('#define AX_AUDIO_TRACKS '))
tracks=[tuple(map(int,t)) for t in re.findall(r'\{(\d+),(\d+)\}',track_line)]
assert len(tracks)==6 and tracks[0][0]==0
assert all(a<b for a,b in tracks)
assert all(tracks[i][1]==tracks[i+1][0] for i in range(5))
assert tracks[-1][1]==int(re.search(r'AX_AUDIO_SEGMENTS (\d+)',header)[1])
for macro, stride, first_count in [('AX_AUDIO_CLIPS',2,2),('AX_AUDIO_MUSIC',4,4)]:
    line=next(line for line in header.splitlines() if line.startswith('#define '+macro+' '))
    rows=re.findall(r'\{(\d+)UL,(\d+),\{([^}]+)\}\}',line)
    assert rows
    if macro=='AX_AUDIO_CLIPS':
        score_chain=int(re.search(r'AX_AUDIO_SCORE_CHAIN (\d+)',header)[1])
        def clip(index):
            offset,count,_=rows[index]; offset,count=int(offset),int(count)
            return audio[offset:offset+2*count]
        assert clip(score_chain)==clip(2), 'ordinary score must contain only score1.raw'
    if macro=='AX_AUDIO_MUSIC':
        music=[(int(o),int(c)*stride) for o,c,f in rows]
        for a,b in tracks[2:]:
            assert music[a][0]%512==0
            assert resident+sum(n for o,n in music[a:b])<=ram_bytes
    for offset,count,first in rows:
        offset,count=int(offset),int(count)
        first=bytes(map(int,first.split(',')))
        assert len(first)==first_count and 1<=count<=65535
        assert offset+stride*count<=len(audio)
        assert audio[offset:offset+first_count]==first
# Check the generated music lookup table against the encoder's transition ABI.
lut=(root/'scanlineMixer/generated/spiram_adpcm4_music_lut.inc').read_text()
values=[]
for line in lut.splitlines():
    if '.byte' in line:
        line=re.sub(r'/\*.*?\*/','',line)
        values.extend(int(v.strip(),0) for v in line.split('.byte')[1].split(';')[0].split(','))
assert len(values)==512
for state in range(16):
    for code in range(16):
        new,delta=adpcm4_fast16_transition(state,code)
        assert values[state*32+code*2:state*32+code*2+2]==[delta&255,new]
assert len(encode4(bytes([128])*8))==4
assert len(encode_precedent(bytes([128])*8,2))==2
tiles=(root/'data/amoebax_tiles.c').read_text()
for tile in range(1,43):
    line=next(line for line in tiles.splitlines() if re.search(r'/\*\s*%d\s*\*/' % tile,line))
    pixels=[int(v,16) for v in re.findall(r'0x([0-9a-f]{2})',line)]
    assert len(pixels)==64 and pixels[56:]==[0]*8, ('font bottom row',tile)
print('ADPCM asset bounds, bundle, and decoder ABI: OK')
