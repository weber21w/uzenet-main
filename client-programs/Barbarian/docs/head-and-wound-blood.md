# Head droplets, wounds, rounded pools and music balance

This extension follows build 9. Its measurements below describe
the pre-blade version. The subsequent [blade/neck update](blade-blood.md)
adds per-fighter stains and changes the memory budget. Both form build 10.

The flying head emits two small animated droplets from beneath the head.
Its original contact pose (head image 3) selects a larger six-droplet splash
with upward arcs. The head's canonical coordinates, bounce timing and the
gnome's football behavior are unchanged. Offscreen heads stop emitting.

Ordinary sword reactions emit four small droplets over 24 game ticks.
The original `sangA/B` flags distinguish sword wounds from kicks and headbutts,
including fatal blows. Blood appears for the original hit and fall reaction
states and sword knockouts; blocked or missed swings do not trigger it.
The smaller airborne effects come from canonical reaction age or head pose,
so rollback selects the corrected masks without preserving a predicted event
queue. These temporary droplets do not permanently stain the background.
Decapitation blood, rounded body pools and sparse drag stains remain baked
into the clean background as before.

Pools grow as seven-row rounded lobes at ticks 72, 96, 120, 150 and 180.
Their top and bottom rows are narrower than the middle, removing the long
horizontal upper edge once the body is pulled away. Eight seeded variants
and the existing scattered deposits remain.

All masks are prepared by `tools/build_blood.py`; there is no AVR particle
physics or gameplay RNG consumption. The existing 264 body/trail masks are
followed by 28 small shared masks: 12 sword, eight head drips and eight bounce
splashes. The blood asset is 6,954 bytes. Blood composition restores airborne
damage before drawing the current effects; the ordinary settled-floor path
still restores only eight rows when no airborne effects are active.

To fit flash, the 34 ordered head-football branches were reduced to a small
deadline table in `barbarian_head.inc`. The original block is frozen in
`tests/reference/head-football.inc`. `tests/check_head_football.py` compares
all state bytes in 612,054 cases, including every signed clock value and
different reference clocks and flow gates. No canonical state fields changed.

Music gain is 32 instead of 64, about 6 dB quieter. Both effect gains remain
88. Every possible three-lane input sum is bounded to 24..229, and deliberately
excessive inputs still saturate without wrapping. See [audio headroom](audio-headroom.md).

Application flash is 61,380/61,440 bytes; static SRAM is 3,584/4,096 bytes.
The resident graphics/runtime bank is 33,062 bytes. SPI reservations total
125,271/131,072 bytes, leaving 5,801 bytes in gaps. The 132-byte rollback
state, raster assembly and interrupt mixer are unchanged.

Host blood checks compare 5,120 original spray/deposit cases and 1,776 new
effect cases, covering sword eligibility, both victims, clipping, head contact
poses, offscreen cleanup and canonical-state immutability. Native evidence is
written under `build/head-blood-final` by `tests/check_startup.py --ending
--drag --motion --cadence --audio --performance --music-cues --emulator PATH`.

The final native suite passes 104 fixtures. Actual source damage cases include
ordinary and fatal sword hits, kicks and headbutts; only the sword cases emit
the new wound masks. Both head masks, offscreen cleanup, all eight palettes,
endings, drag trails and rewind reconstruction pass the pixel/state checks.
The combat sample measures 50.2 game ticks per second, zero raster misses and
zero audio underruns. Cadence records 100 updates over 120 video fields, with
at most two idle fields and three updates in a catch-up burst. Both corpse
types retain a maximum one-pixel drag step. The measured stack uses 355 bytes,
leaving 157 untouched. Linked audio checks cover 34,560 input cases and verify
the gain bound for all 16,777,216 possible input triples.

Current ROM SHA-256:
`f25794a40cf6cfcfc4c87fcba9450beb5dd1d9930f084a2b3344fc599ecb7622`.
