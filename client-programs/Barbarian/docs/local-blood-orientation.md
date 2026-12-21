# Local blood orientation and drag changes

The supplied original `reference/amiga-remake/barbarian.c` selects the initial
head arc from position, not facing. The `tetesvolantes` block flies right
unless `xA > 19 && xB > 20`, then branches to `teteaLeft`. Left/right death
poses both use that choice. The later gnome football kicks advance right.
These source rules are unchanged.

Corpse sprays, floor pools and final draining effects now use the opposite
mirror choice. Ordinary sword-hit sprays retain their existing orientation.
Both dragged-floor deposits and airborne drag droplets share a neck anchor:
local x=36 on the final wide corpse, reflected to 27-36=-9 around the sprite's
normal anchor when mirrored. This includes the wide-sprite displacement and
uses the smoothed position, rather than the former central-body offsets.

Drag effects now emit four two-row droplets instead of two one-row marks.
Permanent small deposits occur every other packed column, four times the
former density. When the body passes a large pool, a rounded mask stretches
it along the drag path. Detection samples row 115 twelve pixels behind the
neck; streaks occupy rows 110..113 and ordinary drops stop at row 114. Smears
therefore cannot detect themselves and propagate indefinitely. The existing
foreground clip, floor backup and rewind reconstruction remain in use.

The small effects bank grows by 24 bytes. Runtime assets remain below the
fixed sound bank; resident poses continue to split across both SPI banks.
The old combined single-bank limit in the runtime packer was obsolete and is
replaced by a runtime-boundary check; full allocation checks remain in
`tools/prepare_layout.py`. No gameplay state, head arc, random-number sequence,
rollback snapshot or extra framebuffer is introduced.

The local ROM is `default/BARBARIN.UZE`. Tests were not rerun, following the
user's preference for these revisions. Public build 20 remains unchanged.
