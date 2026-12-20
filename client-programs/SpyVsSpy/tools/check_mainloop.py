#!/usr/bin/env python3
"""Compare complete native 9A43/9A52 work orchestration with original ROM.

Explicit video/pad/device callbacks exclude full source-work/NMI/audio timing.
A work iteration is not a frame. The natural loop has no artificial exit cap.
"""
import argparse
from pathlib import Path
import sys
from check_ending import SOURCES as ENDING_SOURCES
from check_time_expiry import SOURCES as EXPIRY_SOURCES
from check_ai import SOURCES as AI_SOURCES
from mainloop_oracle import run
from mainloop_vectors import cases
from rom import Rom,source_rom

FUNCTIONS=((0x9a43,'spy_gameplay_begin_9a43','continuation'),
           (0x9a52,'spy_gameplay_iteration_9a52','continuation'),
           (0x9a43,'spy_gameplay_loop_9a43',None))
SOURCES=tuple(dict.fromkeys(('src/gameplay_loop.S','src/options_menu.S','src/movement_stage.S','src/status_sprites.S',
    *(s for s in (*ENDING_SOURCES,*EXPIRY_SOURCES,*AI_SOURCES) if not s.startswith('tests/')),
    'tests/mainloop_fixture.S')))


def family(row):
    label,kind=row[:2]
    return 'begin' if kind==0 else 'timeline' if '-timeline-' in label else 'control' if kind==2 or label.startswith(('demo-','expiry-','winner-')) else 'iteration'


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    rows=cases(Rom.read(source_rom()))
    if args.suite != 'all':rows=[r for r in rows if family(r)==args.suite]
    args.extra_waits=(0xdd7e,)
    run(args,'mainloop'+('' if args.suite=='all' else '-'+args.suite),SOURCES,FUNCTIONS,rows,
        ('tools/check_mainloop.py','tools/mainloop_vectors.py','tools/ending_assets.py',
         'tools/time_expiry_oracle.py','tests/menu_call_fixture.S','tests/ending_io_fixture.S'),
        extra_flags=('-DSPY_WRAP_GFX=1','-Wl,--wrap=spy_gfx_service_8f37'))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    p.add_argument('--limit',type=int);p.add_argument('--match')
    p.add_argument('--suite',choices=('all','begin','iteration','timeline','control'),default='all')
    main(p.parse_args())
