#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
defines=(R/'data/graphics/map11/defines.inc').read_text()
logic=(R/'logic.h').read_text()
vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
bot=(R/'bot.h').read_text()
intro=(R/'intro_main.c').read_text()
mk=(R/'default/Makefile').read_text()
need=lambda ok,msg: (_ for _ in ()).throw(SystemExit('FAIL: '+msg)) if not ok else None

def val(name):
    m=re.search(r'^#define\s+'+re.escape(name)+r'\s+(\d+)\s*$',defines,re.M)
    need(m is not None, name+' missing')
    return int(m.group(1))

need(val('RING_L_X')==6 and val('RING_R_X')==22,'ring X footprint changed')
need(val('RING_T_Y')==4 and val('RING_B_Y')==16,'ring did not move up one renderer tile for ARENA_START_Y=0')
# Authored gameplay cells x=3..11/y=2..8 -> renderer coordinates *2 at arena origin zero.
need((val('RING_L_X')>>1,val('RING_R_X')>>1,val('RING_T_Y')>>1,val('RING_B_Y')>>1)==(3,11,2,8),
     'renderer ring no longer maps to authored gameplay cells x=3..11/y=2..8')
need('*by=(u8)(RING_T_Y+' in logic,'ring restore is not anchored to shared RING_T_Y')
need('Map10MetaOverlapsRing' in logic and 'Map10RingSubTileBase' in logic,'ring overlap/restore helpers missing')
need('Map10RingSubTileAddr' not in vm and 'Map10OverlayRingFire' not in vm,'RING OF FIRE incorrectly still has a foreground compositor')
need('BotRingMapCell' in bot and 'RING_T_Y' in bot and 'RING_B_Y' in bot,'bot danger ring is not tied to ring constants')
# Keep the requested loader cadence in the combined tree.
need('#define LOADER_VISIBLE_FIELDS 15U' in intro and '#define LOADER_CYCLE_FIELDS 60U' in intro,
     'pass335 1/4-on 3/4-off loader cadence was lost')
need('python3 ../tools/validate_pass336_ring_arena_zero_y.py' in mk,'pass336 validator is not in validate-adpcm4')
print('PASS: RING OF FIRE maps authored rows 2..8 to renderer Y=4..16 at arena origin zero; pass335 loader cadence retained')
