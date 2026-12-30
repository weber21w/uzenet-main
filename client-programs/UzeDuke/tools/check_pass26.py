#!/usr/bin/env python3
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
g=(root/'tools/gen_iwad_map.py').read_text()
m=(root/'default/Makefile').read_text()
c=(root/'UzeDuke.c').read_text()
v=(root/'kernel_overrides/videoMode23/videoMode23.s').read_text()
sfx=(root/'UzeDukeSounds.c').read_text()

# Jaguar WAD support is implemented in the normal compact map generator.
for needle in ['jaguar_lzss_decode','be_num,be_ofs','compressed=bool(jaguar','--display-name','DOOM_MAP_SOURCE_JAGUAR']:
    assert needle in g, needle

expected={
 'doom_map_e1m1.h': (399,204,203,82,5,29,196),
 'doom_map_e1m2.h': (842,397,396,191,10,66,440),
 'doom_map_e1m3.h': (804,377,376,157,9,72,350),
}
macros=['DOOM_VERTEX_COUNT','DOOM_SSECTOR_COUNT','DOOM_NODE_COUNT','DOOM_SECTOR_COUNT',
        'DOOM_DM_START_COUNT','DOOM_PICKUP_COUNT','DOOM_NAV_EDGE_COUNT']
for name,vals in expected.items():
    t=(root/'maps'/name).read_text()
    assert '#define DOOM_MAP_SOURCE_JAGUAR 1' in t, name
    assert '[Jaguar WAD]' in t, name
    for macro,want in zip(macros,vals):
        mo=re.search(rf'^#define {macro}\s+(\d+)u',t,re.M)
        assert mo and int(mo.group(1))==want,(name,macro,mo.group(1) if mo else None,want)

# Deathmatch starts survived the console-map conversion.
assert '#define DOOM_DM_START_COUNT 5u' in (root/'maps/doom_map_e1m1.h').read_text()
assert '#define DOOM_DM_START_COUNT 10u' in (root/'maps/doom_map_e1m2.h').read_text()
assert '#define DOOM_DM_START_COUNT 9u' in (root/'maps/doom_map_e1m3.h').read_text()

# Regeneration is explicit and the copyrighted Jaguar IWAD is not bundled.
for needle in ['JAGUAR_WAD ?= ../iwads/doom_jaguar.wad','jaguar-doom1-maps','--map MAP01 --display-name E1M1','--map MAP02 --display-name E1M2','--map MAP03 --display-name E1M3']:
    assert needle in m, needle
assert not (root/'iwads'/'doom_jaguar.wad').exists()

# Keep Pass25's working zero-copy pointer flip. Pass26 intentionally does NOT
# introduce the speculative frame-latched flip after the user confirmed video
# only failed once the ROM crossed the packed-size limit.
assert 'vm23_flip_pending' not in v
assert 'VM23_LATCHED_POINTER_FLIP' not in c
assert 'lds r18,sBuffer' in v and 'sts sBuffer,r20' in v and 'sts front_buffer,r18' in v

# Other recent build fixes/options stay intact.
assert '#include <stddef.h>' in sfx
assert 'TELEPORTS ?= 0' in m
assert 'PACKED_ROM_LIMIT ?= 61440' in m
assert '%.uze: $(TARGET) check-size' in m
assert '\t-$(UZEBIN_DIR)packrom' not in m
print('PASS: Pass26 Jaguar Doom geometry, DM starts, regeneration target, and unchanged zero-copy Mode23 flip')
