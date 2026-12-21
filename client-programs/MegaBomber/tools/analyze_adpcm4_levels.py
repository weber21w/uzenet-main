#!/usr/bin/env python3
"""Offline level/headroom report for MegaBomber's ADPCM4 edition.

This deliberately does not run on the AVR.  It re-encodes and decodes the exact
music/SFX source slices used by build_adpcm4_music.py, applies the scanline
mixer's integer gain equation, and reports the worst independent music+aux peak.
Use while tuning levels; it is not part of bundle-adpcm4.
"""
from pathlib import Path
import sys

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import adpcm_assets as b2
import build_adpcm4_music as b4
from adpcm_codec import encode_precedent,decode_precedent

MASTER_NORMAL=255
MUSIC_GAIN=lambda v: v-(v>>4)  # 15/16; must match adpcm4_audio.c
AUX_GAIN=lambda v: v-(v>>3)    # 7/8


def mix_scale(sample,volume):
    """Exact unsigned sample scaling performed by soundMixerSpiRamAdpcm4.s."""
    return ((sample*volume)>>8)+128-(volume>>1)


def extrema(data):
    return min(data),max(data)


def decode_music_parts(parts):
    out=bytearray()
    for raw in parts:
        for seg in b4.split_raw(raw):
            p=b4.encode4_continuous(seg)
            out += b4.decode4_continuous(p,len(seg))
    return bytes(out)


def main():
    music_dir=ROOT/'data/music'; sfx_dir=ROOT/'data/sfx'; voice_dir=ROOT/'data/voice'
    pcm={k:b2.decode_pcm(music_dir/v) for k,v in b2.SOURCES.items()}

    title=b4.align8(pcm['title'][b2.TITLE_LOOP_START:b2.TITLE_LOOP_END],False)
    pregame=b4.align8(b2.trim_edges(pcm['pregame'],True),True)
    trophy=b4.align8(b2.trim_edges(pcm['trophy'],True),True)
    draw=b4.align8(b2.trim_edges(pcm['draw'],True),True)
    bomb_intro=b4.align8(pcm['bomb'][:b2.BOMB_LOOP_START],False)
    bomb_loop=b4.align8(pcm['bomb'][b2.BOMB_LOOP_START:b2.BOMB_LOOP_END],False)
    extreme=b4.align8(pcm['extreme'][b2.EXTREME_LOOP_START:b2.EXTREME_LOOP_END],False)
    bombcrit=b4.align8(b2.trim_edges(pcm['bomb_critical'],False),False)[:b4.CRITICAL_LOOP_SAMPLES]
    extcrit=b4.align8(b2.trim_edges(pcm['extreme_critical'],False),False)[:b4.CRITICAL_LOOP_SAMPLES]

    tracks={
        'TITLE':[title], 'PREGAME':[pregame], 'TROPHY':[trophy], 'DRAW':[draw],
        'BOMB':[bomb_intro,bomb_loop], 'EXTREME':[extreme],
        'BOMB_CRITICAL':[bombcrit], 'EXTREME_CRITICAL':[extcrit],
    }

    music_gain=MUSIC_GAIN(MASTER_NORMAL)
    aux_gain=AUX_GAIN(MASTER_NORMAL)
    track_stats={}
    track_raw_stats={}
    print(f'ADPCM4 offline level report: master {MASTER_NORMAL}, music gain {music_gain}, aux gain {aux_gain}')
    print(f'music             decoded       mixer@{music_gain}')
    for name,parts in tracks.items():
        d=decode_music_parts(parts); lo,hi=extrema(d)
        track_raw_stats[name]=(lo,hi)
        slo,shi=mix_scale(lo,music_gain),mix_scale(hi,music_gain)
        track_stats[name]=(slo,shi)
        print(f'{name:17s} {lo:3d}..{hi:3d}      {slo:3d}..{shi:3d}')

    aux_stats={}
    aux_raw_stats={}
    print(f'\naux               decoded       mixer@{aux_gain}')
    for kind,entries,directory in [('SFX',b2.SFX_SOURCES,sfx_dir),('VOICE',b2.VOICE_SOURCES,voice_dir)]:
        for name,fn in entries:
            raw=b4.align8(b2.trim_edges(b2.decode_pcm(directory/fn),True),True)
            packed=encode_precedent(raw,2); d=decode_precedent(packed,2,len(raw));lo,hi=extrema(d)
            aux_raw_stats[f'{kind}:{name}']=(lo,hi)
            slo,shi=mix_scale(lo,aux_gain),mix_scale(hi,aux_gain)
            aux_stats[f'{kind}:{name}']=(slo,shi)
            print(f'{kind+":"+name:17s} {lo:3d}..{hi:3d}      {slo:3d}..{shi:3d}')

    tlo=min(v[0] for v in track_stats.values()); thi=max(v[1] for v in track_stats.values())
    alo=min(v[0] for v in aux_stats.values()); ahi=max(v[1] for v in aux_stats.values())
    mix_lo=tlo+alo-128; mix_hi=thi+ahi-128
    print(f'\nworst independent music+aux envelope at music/aux gains {music_gain}/{aux_gain}: {mix_lo}..{mix_hi}')
    print(f'headroom: {mix_lo} counts above 0, {255-mix_hi} counts below 255')
    if mix_lo<0 or mix_hi>255:
        raise SystemExit('FAIL: theoretical music+aux peak can saturate the 8-bit output')

    # Also classify the former NORMAL_VOL=128 uniform mix. If that was already
    # safe, persistent "clipping" points away from the final saturating add.
    old=128
    old_tlo=min(mix_scale(lo,old) for lo,_ in track_raw_stats.values())
    old_thi=max(mix_scale(hi,old) for _,hi in track_raw_stats.values())
    old_alo=min(mix_scale(lo,old) for lo,_ in aux_raw_stats.values())
    old_ahi=max(mix_scale(hi,old) for _,hi in aux_raw_stats.values())
    old_mix_lo=old_tlo+old_alo-128; old_mix_hi=old_thi+old_ahi-128
    print(f'former uniform gain 128 theoretical envelope: {old_mix_lo}..{old_mix_hi}')
    print('PASS: final DAC summing has numeric headroom; use this tool to tune gains without AVR runtime instrumentation')

if __name__=='__main__': main()
