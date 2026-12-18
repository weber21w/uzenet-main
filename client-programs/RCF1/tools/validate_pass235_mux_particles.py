#!/usr/bin/env python3
"""Pass235: RAM-tile multiplexing (alternating sprite order) and particles."""
from pathlib import Path
import re, sys
R=Path(__file__).resolve().parents[1]
fails=0
def ok(n,c):
    global fails
    print(('PASS ' if c else 'FAIL ')+n); fails+=0 if c else 1
rd=lambda p:(R/p).read_text()
g=rd('RcProAm.c'); vm=rd('rcproam_spivram_mode.c'); mk=rd('default/Makefile')

ok('sprite slots: multiplexed cars first, particle slots last',
   '#define RCP_SPRITE_SLOTS (RCP_MUX_SLOTS+RCP_PARTICLE_SLOTS)' in g and 'static TestCar cars[RCP_SPRITE_SLOTS]' in g)
ok('claim order flips every frame over the multiplexed slots',
   'mux_phase^=1u;' in g and '(k<RCP_CAR_SLOTS && mux_phase)?(uint8_t)(RCP_CAR_SLOTS-1u-k):k' in g)
ok('a sprite is drawn whole or skipped (never partly)',
   '(uint8_t)(used+need)>RCPROAM_VM_RAM_TILES' in g and "spr_fr[i]=0xfeu;" in g)
ok('blits run in slot order, so particles land on top of cars',
   'for(uint8_t car=0;car<RCP_SPRITE_SLOTS;car++)' in g and 'if(spr_fr[car]>=0xfeu) continue;' in g)
ok('claim masks borrow the last RAM tile (no .bss cost)',
   'rcproam_vm_ram_tiles+RCPROAM_VM_RAM_TILES*RCPROAM_VM_TILE_BYTES-RCPROAM_VM_SCAN_ROWS*4u' in g)
ok('deadline guards: background safety, local-car safety and early logic reserve',
   'prep_lines_left()<28u' in g and 'car==local_player?16u:RCP_SPRITE_LOGIC_RESERVE_LINES' in g)
ok('RAM-tile pool size is a Makefile knob with a checked range',
   'RCPROAM_RAM_TILES ?=' in mk and '-DRCPROAM_VM_RAM_TILES=$(RCPROAM_RAM_TILES)' in mk and '16..36' in vm)
ok('palette page placed after the pool by the Makefile',
   'RCP_PAL_ADDR' in mk and '--section-start=.rcp_palette=$(RCP_PAL_ADDR)' in mk)
ok('particles: 8x8 footprint, own palette, own blitter',
   "(i>=RCP_CAR_SLOTS)?7u" in g and 'BlitParticle8(' in g and 'particle_pal[16]' in g)
px=re.search(r'particle_px\[RCP_PARTICLE_FRAMES\]\[32\] PROGMEM=\{(.*?)\n\};',g,re.S)
ok('particle art: 8 frames x 32 bytes (dust x3, tire, Pass237 badges 1-4)', px and len(re.findall(r'0x[0-9a-f]{2}',px.group(1)))==8*32)
ok('dust only from a held, pinned power slide',
   'c->speed>=52u && as+2u>=lim' in g and 'slide_frames[i]==20u || slide_frames[i]==32u' in g)
ok('particles cleared on race (re)start', re.search(r'race_start\(.*?particles',g,re.S) is not None)
ok('validator wired into make validate', 'validate_pass235_mux_particles.py' in mk)
print('FAILURES',fails); sys.exit(1 if fails else 0)
