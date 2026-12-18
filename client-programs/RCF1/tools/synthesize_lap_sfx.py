#!/usr/bin/env python3
"""Reconstruct NES SFX $0A and append its shared-lane ADPCM record as slot 5.

Local rcproam_disasm: RaceProgress_UpdateAllCars_A9DD queues $0A on a player
lap wrap. Sfx_ProgressScoreTick_C8A3 is A2 08 01 followed by ten F0 events
alternating period lows 55/AA. A2 selects 50% pulse duty and a three-frame
event interval. Model its looping envelope and smooth the ideal pulse edges.
This is a synthesis from the script, not a recording of the original APU.
"""
import argparse
from pathlib import Path
import re
import struct
import wave
import math
from adpcm_codec import encode_precedent, decode_precedent

ROOT=Path(__file__).resolve().parents[1]
CPU=1789773
FPS=60.0988138974
PERIODS=(0x55,0xaa)*5

def synthesize(rate, amplitude=34):
    pcm=bytearray(); phase=0.0; filtered=0.0
    for i in range(round(rate*30/FPS)):
        t=i/rate; event=min(9,int(t*FPS/3))
        frequency=CPU/(16*(PERIODS[event]+1))
        phase=(phase+frequency/rate)%1
        envelope=max(0,15-int(t*FPS*4/16))/15
        sample=amplitude*envelope*(1 if phase<0.5 else -1)
        filtered+=0.72*(sample-filtered)
        pcm.append(round(128+filtered))
    pcm+=bytes([128])*((-len(pcm))%8)
    return bytes(pcm)

def wav(path, pcm, rate):
    with wave.open(str(path),'wb') as out:
        out.setnchannels(1); out.setsampwidth(1); out.setframerate(rate); out.writeframes(pcm)

def finish(rate):
    """Decode the supplied finish jingle; no temporary tune is synthesized."""
    from build_finish_jingle import source_pcm
    return source_pcm(rate)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source-only',action='store_true')
    args=parser.parse_args()
    source=synthesize(15720)
    (ROOT/'assets/lap.raw').write_bytes(source)
    wav(ROOT/'audio/lap_source.wav',source,15720)
    (ROOT/'assets/finish.raw').write_bytes(finish(15720))
    if args.source_only: return
    pcm=synthesize(15180)
    packed=encode_precedent(pcm,2)
    decoded=decode_precedent(packed,2,len(pcm))
    peak=max(abs(v-128) for v in decoded)
    assert peak<=52
    assert all(abs(a-b)<=128 for a,b in zip(decoded,decoded[1:]))
    image_path=ROOT/'audio/title.ad4'; header_path=ROOT/'audio/title_adpcm4.h'
    image=image_path.read_bytes(); header=header_path.read_text()
    music_count=int(re.search(r'M18_ADPCM_SEG_COUNT (\d+)U',header)[1])
    records=[tuple(map(int,m)) for m in re.findall(r'\{(\d+)UL,(\d+)U,(\d+)UL\}',header)]
    effects=records[music_count:music_count+5]
    offset=max(o+p*2 for o,p,n in effects)
    effects.append((offset,len(packed)//2,len(pcm)))
    out=bytearray(image[:offset]+packed)
    from build_finish_jingle import encode_finish
    cue=finish(15180); cue_packed,cue_decoded=encode_finish(cue)
    effects.append((len(out),len(cue_packed)//2,len(cue)))
    out+=cue_packed
    cue_decoded=decode_precedent(cue_packed,2,len(cue))
    assert max(abs(v-128) for v in cue_decoded)<=52
    wav(ROOT/'audio/finish_2bit_preview.wav',cue_decoded,15180)
    padding=(-len(out))%512
    if padding<8: padding+=512
    out+=bytes(padding); out[-8:]=b'M18AD4!3'
    struct.pack_into('<I',out,12,offset+len(packed)+len(cue_packed)-512)
    struct.pack_into('<I',out,20,len(out)); out[36]=7
    image_path.write_bytes(out)
    header=re.sub(r'M18_ADPCM_FILE_BYTES \d+UL',f'M18_ADPCM_FILE_BYTES {len(out)}UL',header)
    header=re.sub(r'M18_ADPCM_SFX_COUNT \d+U','M18_ADPCM_SFX_COUNT 7U',header)
    descriptors='#define M18_ADPCM_SFX_INIT '+chr(92)+'\n    '+(', '+chr(92)+'\n    ').join(f'{{{o}UL,{p}U,{n}UL}}' for o,p,n in effects)+'\n'
    start=header.index('#define M18_ADPCM_SFX_INIT')
    end=header.index('#define M18_ADPCM_SFX_FIRST_INIT')
    header=header[:start]+descriptors+header[end:]
    firsts=', '.join(f'{{0x{out[o]:02x},0x{out[o+1]:02x}}}' for o,p,n in effects)
    header=re.sub(r'#define M18_ADPCM_SFX_FIRST_INIT[^\n]*','#define M18_ADPCM_SFX_FIRST_INIT '+firsts,header)
    header_path.write_text(header,encoding='utf-8')
    wav(ROOT/'audio/lap_2bit_preview.wav',decoded,15180)
    print(f'Lap SFX: {len(pcm)/15180:.3f}s, decoded peak {peak}; audio package {len(out)} bytes')
    # Reinstall all supplied cues and refresh compact runtime descriptors.
    from build_menu_audio import main as install_supplied_audio
    install_supplied_audio()

if __name__=='__main__': main()
