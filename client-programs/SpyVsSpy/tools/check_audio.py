#!/usr/bin/env python3
"""Verify native original NMI audio sequencing and ordered register requests.

Explicit audio ticks use supplied APUSTATUS. Synthesis, length/frame counters,
source-work timing and actual NMI integration remain separate work.
"""
import argparse
from pathlib import Path
import sys
from check_ending import SOURCES as BASE_SOURCES
from audio_oracle import run
from audio_vectors import cases
from rom import Rom,source_rom

FUNCTIONS=((0xcd06,'spy_audio_tick_cd06',None),(0xcd4b,'spy_audio_counters_cd4b',None),
 (0xce5a,'spy_audio_list_ce5a',None),(0xce9d,'spy_audio_list_ce9d',None),
 (0xcec1,'spy_audio_list_cec1',None),(0xcee5,'spy_audio_list_cee5',None),(0xce7e,'spy_audio_list_ce7e',None),
 (0xcf0b,'spy_audio_note_cf0b',None),(0xcf71,'spy_audio_note_cf71',None),
 (0xcfa7,'spy_audio_note_cfa7',None),(0xcfdd,'spy_audio_note_cfdd',None),(0xcf41,'spy_audio_note_cf41',None),
 (0xd013,'spy_audio_pitch_d013',None,'a'),(0xd07d,'spy_audio_pitch_d07d',None,'a'),
 (0xd0b2,'spy_audio_pitch_d0b2',None,'a'),(0xd048,'spy_audio_pitch_d048',None,'a'),
 (0xd0e7,'spy_audio_emit_d0e7',None),(0xd10d,'spy_audio_emit_d10d',None),
 (0xcd06,'test_audio_ticks_cd06',None,'ticks'))
SOURCES=('src/audio_tick.S',*(p for p in BASE_SOURCES if p!='tests/ending_fixture.S'),'tests/audio_fixture.S')


def family(row):
    label,kind=row[:2]
    return 'timeline' if kind==18 else 'pitch' if 12<=kind<=15 else 'device' if kind>=16 or kind<2 else 'sequence'


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    rows=cases(Rom.read(source_rom()))
    if args.suite!='all':rows=[r for r in rows if family(r)==args.suite]
    args.extra_waits=(0xdd7e,)
    run(args,'audio'+('' if args.suite=='all' else '-'+args.suite),SOURCES,FUNCTIONS,rows,
        ('tools/check_audio.py','tools/audio_vectors.py','tools/audio_assets.py',
         'tests/menu_call_fixture.S','tests/ending_io_fixture.S','tests/ending_fixture.S'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    p.add_argument('--suite',choices=('all','sequence','pitch','device','timeline'),default='all')
    main(p.parse_args())
