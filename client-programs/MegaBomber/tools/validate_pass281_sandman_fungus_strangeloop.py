#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import hashlib
R=Path(__file__).resolve().parents[1]
logic=(R/'logic.h').read_text()
strings=(R/'data/strings.inc').read_text()
bundle=(R/'tools/build_uze_bundle.py').read_text()
assert '"SANDMAN\\0"' in strings and '"SAND MAN\\0"' not in strings
assert '"SANDMAN"' in bundle and '"SAND MAN"' not in bundle
assert '#define SANDMAN_MOVE_TILES_FAR     4' in logic
assert 'static u8 Map4SandManDirectionDistance(u8 dir)' in logic
assert 'return (step>SANDMAN_MOVE_TILES)?SANDMAN_MOVE_TILES:0;' in logic
assert 'sandman_dir=(u8)(dir|((dist==SANDMAN_MOVE_TILES_FAR)?SANDMAN_DIR_FAR:0));' in logic
assert '#define FUNGUS_HOP_FAST_FRAMES 8' in logic
assert 'mb_pl[p].x-ARENA_START_X' in logic and 'mb_pl[p].y-ARENA_START_Y' in logic
assert 'mb_pl[p].frame?FUNGUS_HOP_FAST_FRAMES:FUNGUS_HOP_FRAMES' in logic
assert 'mb_pl[p].frame=1; /* later rebounds use the short bomb-like hop */' in logic
im=Image.open(R/'data/graphics/map13/leveltiles.png')
assert im.size==(16,656),im.size
assert hashlib.sha256((R/'data/graphics/map13/leveltiles.png').read_bytes()).hexdigest()=='7e4a11ce2a8010267ef48e3a07e780f74ff28c9a5f79cbfd7791c893ab305744'
print('PASS: SANDMAN name + 1/2-metatile travel, aligned/accelerated FUNGII hops, and replacement STRANGE LOOP leveltiles are present')
