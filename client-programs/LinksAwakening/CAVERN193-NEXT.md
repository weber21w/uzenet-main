# Cavern193: actual native terrain graphics and collision

Entire-game goal ACTIVE/unfinished. Previous192 was progress (terrain logic).
Latest playable remains181. No193 playable GAME bundle or normal fight/door
route claim. Final distribution remains ONE padded dependency UZE only.

## Actual production edits

Root combat.c now includes matching193/enemy-assets.h. CavernLoad resets the
pending terrain queue on fresh room entry. OpeningRender calls the real
CavernTerrainPaint BEFORE sprite drawing, including actual inventory-close
rendering. Native collision changes immediately on CavernTerrainQueue; its
source object/status mutation must ALREADY have been performed by the owner.
Canonical actors/object/status state is not fabricated by the paint callback.
Queue currently accepts room17's qualified floor13/passages61/62 palette only.
Other rooms need their own matching patches/palettes before enabling there.

New cavern_runtime_layout.h centralizes the unchanged50-byte combat reservation
at1FA4..1FD5 and new20-byte pending queue1FD6..1FE9 (2bits per80 visible objects,
last same-cell write wins, no small-list truncation).22 bytes remain1FEA..1FFF.
Aligned offscreen writes have no visible patch; source state effects still
belong to real source-address owners. Unsupported objects/rooms/alignment
reject. Native physics[80] AND SPI backing physics update together. Existing
combat-state ABI unchanged;5469 source lifecycle/SPI regressions passed.

Actual graphics update RAW backing BG, CPU/SPI attributes and visible SPI
framebuffer. The first PatchObject path and second streaming path each passed
240 individual/menu cases but MISSED one video field on16 simultaneous patches.
Both executed ROMs/failures retained, never rebuild them.

Final optimization caches each USED glyph once in idle pixel-cache slots0..11,
using slot12 for20 pending bytes +12 attributes, then writes adjacent backing
tiles/attributes in row runs. Reuses13 existing pixel slots, zero static CPU
RAM added. No old-BG fetch or repeated glyph read for another cell. Keeps old
vram epoch tags so normal sprite restoration fetches NEW backing pixels.
The compositor sprite[128] remains untouched. Flush only at the pre-sprite,
live_count==0 boundary; pending graphics must not be silently discarded.

## Exact assets

193/CAVENEMY.DAT39228 bytes SHA
d1bedaf666141bd62f7869149fcff12b73c182f374f3561900ea4a25a9bb4ead.
Matching193 header REQUIRED for new game packaging (root production is no
longer on187). Appends396 bytes of original03:68F8/6771 tile+GBC attribute
command-derived floor and both passage patches BEFORE atlas. Original192
prefix/private data/palette/atlas unchanged.768 source patch pixels exact;
existing palette covers all colors without approximation or remapping.
Private6019 ends18427 exclusive,125 bytes below OPENING_ENTITIES18552. Atlas
file27678, chip1 A000 unchanged. No external runtime DAT deployment.

## Frozen native fixtures

terrain-lab first executed failure at stress case240, ROM SHA
fc1f75c0b5430c5e23f6c26e1e358905ce19b0e8a2a80e154c656ffa5f2474b0.
Retained compressed LINKAWAK.UZE.xz; native-terrain1/failure.json240 prior cases.
terrain-lab2 second executed failure at stress240, ROM SHA
5de4654069ddafd521639b1fcbdd3dd8228686ea4ebab2b2c1008d11eea8c96a.
Its compilation succeeded once; packaging initially failed ENOSPC before ANY
execution. finalize_cavern193_lab2 verified source snapshots/ELF/bin, finished
packaging without recompiling, then froze BEFORE first execution. It was not
restarted because of a timeout. Native-terrain2 failure retained.

terrain-lab3 FINAL executed PASS, ROM SHA
a3f7a418c703a34a299fd6067337a9994e5bc28c98e35a592789604000572e61.
One padded22845756-byte UZE,118 embedded entries; prior117 payloads/offsets exact.
NEVER rebuild ANY executed/frozen fixture, including failures.

Native-terrain3:241 complete native frames (all80 cells x3 objects, plus16-change
stress),80 ACTUAL inventory opens/closes with pending updates,80 sprite128-byte
preservation checks,4935680 source BG+OAM pixels plus163840 actual IRQ screenshot
pixels exact. Normal/flash sprites overlap changed tiles and restore correctly.
Shared combat50 bytes +remaining22 bytes, actors832+meta64, facts104 and hero
preserved; object/physics only expected cells change, private/atlas exact.
No new missed fields/audio underruns, FLASH/frozen files exact, SRAM guard88.
One controlled IRQ screenshot was also visually inspected (case001).
Not controller progression, full game combat fit, other-room palette proof,
source HUD oracle, crowded OAM allocation or physical hardware validation.

Timing on unchanged frozen final lab: after-Vsync through16 queues and full
OpeningRender204568 elapsed AVR clocks, paint156062; no missed field. Prior
lab2 paint479341 includes the missed blank-video IRQ and is NOT an uninterrupted
CPU comparison. All timing includes its actual IRQs. These are controlled
render-only bounds, not hero+16 AI+FX/terrain ownership/health field budget.

Final unexecuted production link probe cavern3:49358 text+188 data=49546 flash,
3752 static CPU bytes, same RAM as188; no playable bundle built. Lab3 is49600
text+188 data,3756 diagnostic static bytes. Source actor/update/FX callbacks
are not linked into actual CavernFrame yet; do not infer their final fit.

## Storage/evidence recovery

Unrelated jobs repeatedly exhausted the disk. Initial checker script write
failed BEFORE emulator launch; its empty/truncated script was rewritten before
first execution. Lab2 package write also failed before frozen.json/execution;
only its unexecuted15048704-byte partial UZE was removed before finalization.
Reports/logs retained. Final code/source/native/timing jobs terminal; final
passing runs exit0, earlier failures remain recorded.

Only redundant generated root vectors189/190/191 were removed after exact
comparison with immutable frozen harness copies (2342784 bytes). All original
source bytes remain in those harnesses and their prior verified archives;
regenerate with source test or copy back for a NEW harness. Old188 failed lab1
and passing lab2 ROMs were losslessly compressed after verifying FULL original
bytes against frozen SHA and durable188 archive. Failed193 lab1 was compressed
only after its compressed copy was durably written and byte-verified. None of
these images was rebuilt/changed. Original paths recover with xz -dk <file.xz>.
Latest playable181 and188 render-lab3 remain expanded/unchanged. See three
compression JSONs and duplicate-vector-cleanup.json for hashes/paths.
New archive193 verifier reads compressed equivalents when original path is
absent, always checking ORIGINAL frozen SHA. Older scripts assuming expanded
ROMs need lossless restoration first. Parent archive chain remains required.

## Next real integration

CavernFrame still pot/warp-only/error9 for enemies. Connect189 shared scheduler,
190 results,191 explosions and192 terrain to actual hero/sword timing/health,
frame gates, source globals/flags selected-file ownership and193 Queue callback.
Then actual normal controller room17 fight/chest from earned181 checkpoint.
Do not suppress drops/children/FX/actors to manufacture a pass. Implement item
AI/pickup, type5 block debris rendering/retirement, real kill-order/masks and
room flags, transition hook, original transient16-pool/OAM24 ring/scanline budget,
player-bomb interaction/damage-type state, ordinary fuse/body/carry/outdoors.
Chest event61 content1A grants at OPENING with correct stored/current flags and
presentation. Keep entire game scope. Compile/measure FULL composed owner early:
controlled16 terrain paint now fits but real source updates add work/stack.

Other-room palette/priority, later dungeons, newgame-to-ending, save/reset/power
loss and physical SD/SPM/video/audio/controllers/EEPROM/endurance remain
unfinished/unverified. Goal not complete.

ARCHIVE193 VERIFIED:2532 members/278 identical hardlinks/8903035 bytes, SHA8fbe036fa54dcc0b5ebae4825d3887eadd4ffbc685ae4e63e3fccb7f7c1786c4. Parent192 chain required; every member read back.181/180 runtime/source and all frozen diagnostics through193 reverified, including original SHA of losslessly compressed diagnostic ROMs. Latest checkpoint f6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8 unchanged. All own jobs terminal; final native3 passed, earlier failures retained. Goal ACTIVE/unfinished. Next priority actual composed enemy/hero/drop/FX/chest integration and normal controller progression; no playable193 release.
