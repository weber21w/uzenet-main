# Neck trails and persistent blade stains

This extension of the head/wound blood version forms development build 10.
The ROM, source archive and evidence are staged under
`build/publication-20261027-build10`; `tools/verify_publication.py` checks the
public catalog and download hashes after publication.

Sprite pixels are stored as packed 2bpp spans in the ROM's SD dependency data,
copied into SPI RAM at boot, and loaded into small SRAM pose caches. Flash
contains the pose directory, palette information and renderer. Both fighters
share the same original pose artwork, so changing that shared artwork would
also affect the other fighter.

Instead, each fighter has a separate stain level: clean plus three increasing
coverage stages. Successful sword damage increments the attacker's level,
saturating at three. In build 15, decapitation immediately sets the attacker to
stage three, including the offline SL shortcut. Ordinary sword hits still
advance one stage.
Kicks, headbutts, their intermediate damage redirects, blocked swings and
misses do not increase the level. Eight source damage branches call the
optional cosmetic hook after resolving the original damage flags. It never
changes original gameplay fields or consumes game RNG.

Build 15 separates exposed swords from the clothing palette. Prepared masks
cover 46 poses, painting steel with the shared bright palette slot 7; each
pixel also carries a blood threshold (clean steel or stages 1/2/3). Clothing
and the original packed 2bpp sprite pixels stay unchanged. The renderer paints
this mask while composing its actor, before subsequent actors can occlude it.

Masks are ordered by source row. A byte stores six-bit x and two-bit blood
threshold. Reserved x values mark row changes; common diagonal/vertical
row-plus-pixel transitions share a single byte. Row bounds skip the body rows
without blades, and decoding stops after the requested row. Empty masks cost
one byte. This avoids duplicating fighters or introducing another full sprite
color plane. `data/steel-masks.json` and `data/blade-masks.json` provide the
independent host pixel oracle. The source PNGs and their silhouettes are
unchanged; flipped blades and each opponent clothing palette are checked.

Stains persist when the fighter changes pose. Round reset and startup clear
both levels. Two cosmetic bytes follow the original 132-byte state and scene
in each existing 256-byte UzeNet snapshot slot. Rollback restores these levels
before replaying damage hooks, so predicted strikes do not leave permanent
extra blade stains. Canonical game state and its checksum remain unchanged.
Snapshots now use 135 bytes of each reserved slot; no extra SPI region is needed.

The drag emitter follows the filtered corpse position at its neck: nine pixels
from the unmirrored cell anchor, seventeen for the mirrored 43-pixel corpse.
The deposited pattern has three tiny drops instead of two, constrained to a
four-pixel neck neighborhood at floor rows 110..114. A two-droplet airborne
mask at the neck makes emission visible while dragging. Both corpse types use
the same attachment and keep their existing smooth movement. Rewind restores
the pristine floor and reconstructs the trail from its actual first neck
position, rather than from the old upright death anchor.

To recover flash space, 108 repeated body-coordinate setups now use the
existing shared helpers, and four repeated hit-sound ladders use one shared
helper. The original assignment and sound order are retained; the source
oracle still compares 2,642,784 complete passes and ordered sound events.

Application flash is 61,380/61,440 bytes; static SRAM is 3,606/4,096 bytes.
The graphics/runtime bank is 33,804 bytes. SPI reservations total
126,013/131,072 bytes, leaving 5,059 bytes in gaps. The largest fighter pose
cache is 474 bytes; the first fighter shares the existing 512-byte work buffer.
Music remains at gain 32 and both effects at 88. Raster and mixer assembly
are unchanged.

Checks cover original sprite pixel preservation, all stain stages, attacker
credit, saturation, excluded kick redirects, 2,736 blade/pose/clip cases,
1,800 compositor histories including actor overlap, both round-reset levels,
and 1,536 mocked rollback comparisons with stain-level restoration.
Native results are under `build/blade-final`; fully stained walking cadence
is recorded separately under `build/blade-cadence-stained`.

The final native suite passes 113 fixtures, including successful sword-hit
credit, all four visible levels for both fighters, round clearing, neck drips,
dragging and rewind cleanup. A 144-tick headless drag changes position 64 times,
with a maximum one-pixel step and 12 new floor pixels after moving beyond the
original pool. The knockout sample adds six floor pixels and also has a
one-pixel maximum step. Fully stained combat measures 50.0 game ticks/second,
zero raster misses and zero music/effect underruns. The separate fully stained
walking cadence check has at most two idle video fields and three updates in
a catch-up burst. Stack measurement leaves 132 bytes untouched (358 used).

Two native consoles pass five settled checkpoints over 320 simulation updates,
with matching cosmetic levels and no music underruns. The older intermittent
pregame backend timeout is not claimed fixed by this passing run. Host blood
checks include 640 filtered-neck position/facing cases in addition to 5,120
spray/deposit and 1,776 other effect cases.

Current ROM SHA-256:
`0bdff126c30e3630cde1fd7cbb0201bb1480f21fe45dc97ba165384cdaed2a8e`.
