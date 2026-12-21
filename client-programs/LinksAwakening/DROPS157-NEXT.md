# Owner-qualified item specialization157

Goal ACTIVE; previous156 and current157 continuations PROGRESS.
Source modules are UNLINKED. Native item/pool/SlimeKey integration and full
game remain unfinished. Read FIELD153-NEXT.md for rejected native outlining;
FIELD154-NEXT.md records the replacement native candidate independently.

drop_entity_ai.h now exposes DROP_ENTITY_SIDE(c), defaulting to actual source
context.side. Every current direct-state physics/render/background access
uses this hook. The generated background exporter preserves the hook, so a
future owning program may bind it to0 only after proving its entire room set
top-down. Side-scrolling owners retain the complete default implementation;
the side-view code is not removed from the game. No entity/context ABI growth.

An isolated joined item/transition/pool/dig/reset/launch AVR object drops from
3584B to3388B (-196) with DROP_ENTITY_SIDE(c)=0, unchanged compiler flags and
no new static SRAM. Native callbacks/render/storage/room metadata/link and
interrupt stack costs are excluded: this does NOT establish native fit.

Original source verification:8608 complete3A18 updates across269 actual source
maps with corrected154 constructors and transition prepass. Each source map
explicitly asserts hIsSideScrolling==0. All16 slots/map, four item types,
source terrain/awards/context and neighboring actor records compared.
Complete default both-view behavior separately rerun32768 original3A18
comparisons with corrected constructors (source153 test adapted only output
folder and constructor helper). Both pass. No original routines intercepted,
no ROM/disassembly edits, no native gameplay/CPU/FLASH injections.

Compile-only Field157 probes independently explored selective outlining,
AVR argument accumulation/register orders and scalar/early optimizations.
Most options saved nothing or grew code; all assembly remained unchanged.
Three-function outlining saved128B but native153 failed stack guards52/44;
its frozen binaries/evidence remain preserved.154 tries only DungeonEdges,
not the extra Opening/doorway frames. Do not mistake compile-only space
probes for native timing/stack proof. Full generic pool/backend, source slot
ordering/occupancy (up to10 with BowWow), complete physics/art/palette/effect/
facts callbacks, SlimeKey/KeyCavern/rest-game and hardware remain required.
