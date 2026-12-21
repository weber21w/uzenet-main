#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
mk=(R/'default/Makefile').read_text()
extra=(R/'tools/rebuild_extra_maps.py').read_text()
# PASS367: map2/igloo_fg.png is IGLOO's live foreground source; only the
# SOUTH POLE copy is obsolete.
assert 'map27/igloo_fg.png' not in mk
assert 'igloo_fg.png' not in extra
assert '../data/graphics/map27/igloo_bg.png ../data/graphics/map27/foreground.png' in mk
assert "GFX/'map27'/'foreground.png'" in extra
print('PASS: obsolete SOUTH POLE igloo_fg.png is ignored even when left behind by an overlaid ZIP; active build uses foreground.png only')
