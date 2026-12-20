#!/usr/bin/env python3
from pathlib import Path
import importlib.util

root = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("generate_tiles", root / "tools" / "generate_tiles.py")
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

# Normal garbage is a compact TA-like 9-slice: four true slab corners in the
# legacy IDs plus five appended edge/fill slices.
q = mod.garbage_metatile(False)
extra = mod.garbage_extra_slices()
assert len(q) == 4
assert len(extra) == 5
# Each corner has exterior frame on the correct sides, but no frame on the
# interior tile seam. The repeating fill is present in the center slice.
ul, ur, bl, br = q
assert ul.getpixel((0, 0)) != ul.getpixel((7, 7))
assert ur.getpixel((7, 0)) != ur.getpixel((0, 7))
assert bl.getpixel((0, 7)) != bl.getpixel((7, 0))
assert br.getpixel((7, 7)) != br.getpixel((0, 0))
center = extra[4]
assert len(set(center.getdata())) >= 3
# Edge slices must be distinct from the center and from each other.
assert all(e.tobytes() != center.tobytes() for e in extra[:4])
assert len({e.tobytes() for e in extra}) == 5

# Gray garbage intentionally retains the old compact 16x16 metatile art.
q = mod.garbage_metatile(True)
panel = mod.Image.new("RGB", (16, 16))
panel.paste(q[0], (0, 0)); panel.paste(q[1], (8, 0))
panel.paste(q[2], (0, 8)); panel.paste(q[3], (8, 8))
pix = panel.load()
assert pix[0, 3] != pix[7, 3]
assert pix[15, 3] != pix[8, 3]
assert pix[7, 3] == pix[8, 3]
assert pix[3, 7] == pix[3, 8]

print("generated garbage metatiles: ok")
