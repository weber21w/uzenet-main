#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
render=(R/'render.h').read_text()

# Manual gameplay owns a compact sprite list. Keep the legacy MAX_SPRITES scan
# only for automatic/menu processing where old direct-slot users can exist.
assert 'manual_sprite_processing?spritecount:MAX_SPRITES' in vm
assert 'if(sprite_end>MAX_SPRITES) sprite_end=MAX_SPRITES;' in vm
assert re.search(r';i<\s*#if MAP == 2 \|\| MAP == 9 \|\| MAP == 27\s*scan_end\s*#else\s*sprite_end',vm,re.S)

# Both igloo stages have the same explicit front sprite layer for airborne
# bombs. Their second pass is demand-driven and restricted to the observed
# airborne-bomb range, not a second MAX_SPRITES traversal.
assert 'front_first=255,front_last=0' in vm
assert 'if(front_first==255)' in vm
assert 'scan_start=front_first;' in vm
assert 'scan_end=(unsigned char)(front_last+1U);' in vm
assert 'sprite_pass<(foreground_gameplay_active?2U:1U)' not in vm

# SOUTH POLE now shares IGLOO priority: keyed foreground over ordinary sprites,
# with thrown bombs composited in the compact second pass afterward.
assert '#if MAP == 2 || MAP == 9 || MAP == 27' in vm
assert 'Map27OverlayAlignedForeground(foreground_prepared_end);' in vm

# Per-frame static anchor probes were redundant once gameplay gating became
# authoritative.
assert 'Map1IglooActive' not in vm
assert 'Map8HideSeekActive' not in vm

# Expensive address fallback is only legal for proactively-created dynamic
# foreground RAM tiles. Ordinary sprite-created RAM tiles use their original
# foreground tile ID or skip the lookup entirely.
assert 'visual==255 && r<prepared_end' in vm
assert vm.count('prepared_end') >= 8
assert 'if(r>=prepared_end)' in vm

# PASS367: IGLOO's whole shell is foreground.  The prepare list (packed y:x
# nibbles, no /6 or %6) is exactly the shell cells that carry foreground pixels
# and are not one of the eight occlusion cells (rel 24..31).
m=re.search(r'Map1FgPos\[26\].*?=\{(.*?)\};',vm,re.S); assert m
vals=[int(x,0) for x in re.findall(r'0x[0-9a-fA-F]+|\b\d+\b',m.group(1))]
ig_rel=[0,1,16,17,3,4, 2,14,24,25,15,5, 34,18,26,27,20,35,
        19,30,28,29,31,21, 6,7,22,23,10,11, 8,9,32,33,12,13]
inc2=(R/'data/graphics/map2/foreground.inc').read_text()
mi2=re.search(r'IglooFgMaskIndex\[36\].*?=\s*\{(.*?)\};',inc2,re.S); assert mi2
fgidx=[int(x) for x in re.findall(r'\b\d+\b',mi2.group(1))]
want=[(n//6)*16+(n%6) for n in range(36) if fgidx[ig_rel[n]]!=255 and not 24<=ig_rel[n]<=31]
assert sorted(vals)==sorted(want) and len(vals)==26,(vals,want)

# SOUTH POLE's prepare list is exactly the walkable foreground-bearing subset
# of the generated 6x8 mask map, packed as y:x nibbles.
m=re.search(r'Map27WalkFgPos\[22\].*?=\{(.*?)\};',vm,re.S); assert m
packed=[int(x,0) for x in re.findall(r'0x[0-9a-fA-F]+|\b\d+\b',m.group(1))]
locals_from_table=[(v>>4)*6+(v&15) for v in packed]
inc=(R/'data/graphics/map27/igloo_map.inc').read_text()
mi=re.search(r'SouthFgMaskIndex\[48\].*?=\s*\{(.*?)\};',inc,re.S); assert mi
mask=[int(x) for x in re.findall(r'\b\d+\b',mi.group(1))]
assert len(mask)==48
want=[]
for local,mv in enumerate(mask):
    cx=(local%6)>>1; cy=(local//6)>>1
    solid=(cy in (1,3) and cx in (0,2))
    if mv!=255 and not solid:
        want.append(local)
assert locals_from_table==want

# Once RAM tile capacity is exhausted, foreground prepare must stop rather than
# scanning the rest of the authored cells knowing no more can be allocated.
assert vm.count('if(free_tile_index>=tile_limit)\n                    return;') >= 2
assert 'if(free_tile_index>=tile_limit) return;' in vm

# RING OF FIRE is deliberately not a foreground map. It must have no ring
# sampling/masking work in ProcessSprites().
assert 'ring_fire_active' not in vm
assert 'Map10OverlayRingFire' not in vm
assert 'Map10RingSubTileAddr' not in vm

# Foreground pixel/row loops are now unrolled in AVR assembly. Exact pixel
# behavior is exercised by tools/test_foreground_mask_avr.py in the simulator.
assert 'void MaskTileRows(' in render
maskasm=(R/'kernel/videoMode3/foreground_mask.s').read_text()
assert '.rept 8' in maskasm and 'sbrc r18,(7-mb_fg_x)' in maskasm
assert '.Lfg_empty' in maskasm and '.Lfg_full' in maskasm
assert '0x80>>x' not in render

print('PASS: foreground compositor scans only emitted gameplay sprites, shares compact thrown-bomb front priority across keyed foreground stages, prunes address probes, packs coordinates, and leaves RING OF FIRE foreground-free')
