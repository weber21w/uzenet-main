# Corrected constructor stacks and physical-slot bindings154

Goal ACTIVE. Prior153 PROGRESS; this154/Native151 continuation PROGRESS.
No source ROM/disassembly/shared kernel/video edits. No subagents.

A real HOST FIXTURE BUG was found while binding native actors: the offline
extractor AssetGB.call uses CFFF as stack top, overlapping live CF00..CFFF
room-clear history. Constructor37FE/398D nested calls scribble high-room masks
and suppress original placements. This is distinct from actual native code.
Historical142 outputs/archives remain unchanged, but MUST NOT be used as
canonical occupancy for affected rooms or allocation policy.

`tools/field_drop_source154.py` now executes original constructor37FE/398D
with the game's documented DFFF stack, asserts balance and restores extractor
SP for unrelated helper calls. All current269 source maps/4304 physical slots
re-extracted by export_field_drops154.py. Source original instructions and ROM
bytes unchanged, no actor/quest grant injections. Standard47 fields plus
C5D0 thrown direction and four actual D580 hitbox bytes =52B/slot,833B scene
record including art variant. Record blocks78 scenes each, sizes64974,64974,
64974,29155. Full byte/seek readback. DROPART.DAT552B IDENTICAL to142;25 placed
pickables in19 scenes retain B1/B2 physics,hitbox29,[8,7,6,10], verified against
actual corrected constructors. All files remain uninstalled intermediates.

Seven baseline rosters change: REF,RF3,RF4,RF8,RFB,RFD,I04 (indoorEF). Maximum
occupancy is NINE (I04), not eight. Earlier source component tests establish
behavior given their fixture states; they do not prove correct high-room
initial occupancy. Source154 is the new authoritative roster basis. Repeated
joined entity/map and C6 source lifecycle tests use corrected constructors;
see entity-maps.json/key-lifecycle.json and final run logs.

`export_drop154_slot_bindings.py` reads ACTUAL embedded native151 assets,
original ROM placement lists and corrected constructor load_order/type. All
246 native placed actors bind uniquely to source physical slots across269
maps. Not a live-XY proximity heuristic. Every original occupant reserves its
slot, including NPCs not yet rendered/ported natively. `SLOTMAP.DAT`2152B:
8B/scene =occupied mask u16 LE +six native-index->source-slot bytes (FF absent).
All records read back, explicit reserved non-native slots in slot-bindings.json.
These bindings are NOT installed in native151, and no item pool is allocated.

Native151 separately implements a lossless four-byte FAT record cache and
moves forest cache to5C00, freeing512B SPI and28B flash per Field image. Read
FIELD151-NEXT.md for its immutable package, native checks and source freeze.
This source occupancy correction does not change native actors/assets or
retroactively change native150/151 evidence. Proper generic item integration
must use corrected154 data and per-file facts/clear-room history.

Next: audit and bind native shared16-slot pool, native6 actor mapping/free/
spawn/death order, preserve unported occupied slots, data/palette/effect/text/
physics residency, callback and render stack/timing. Native151's newly spare
bank1 region is not allocated yet. Do not assume33B projection implements all
non-item states or all omitted fields are disposable. Add transition prepass
at correct cache-before-motion point. Full generic native items/SlimeKey and
later game remain unfinished. One padded packrom-dependency UZE deployment;
never require the source DAT/child files on SD. Hardware/full ending/save
validation remains pending.
