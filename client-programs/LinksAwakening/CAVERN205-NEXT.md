# Cavern205 — native pixel packing and failed-frame presentation gate

Whole-game goal ACTIVE/unfinished. Always ONE padded .UZE with all concatenated
programs/assets through packrom dependency=. No extra runtime SD files.

## Implemented and selected

cavern_source_oam_mode14.s implements CavernSourceOamPackRow, a110-byte AVR
routine. It packs eight validated native inks0..15/255 into four destination
bytes. Native0 is opaque;255 retains the old nibble. Reads the complete eight
indexes without modifying them, writes only four bytes, uses call-clobbered
registers/no stack/no static state and preserves R1. Bind the optional header
macro CAVEN_OAM_PACK_ROW and link the object; the existing C fallback remains.
The selected measured variant is default immutable-token painter + AVR packer.

An optional in-place painter maps the core's disposable eight-token span into
native inks using a resolved-position bitmask, resolving each distinct token
once. It removes the local8-byte index array, retains opaque0/transparency and
all exact-colour/error checks. It MUTATES the supplied temporary span even on
partial failure; never pass immutable OAM/assets. The core overwrites it before
the next cell. The actual adapter checks p==sprite+40 and passes that owned
mutable pointer. The complete frame still uses120/128 existing sprite bytes.

The in-place candidate is not the selected fastest path. It recovers stack
margin (83B guard vs71B) but is slower than immutable+ASM over this fixture.
Do not substitute a slower path without a real combined-frame RAM requirement.
All three frozen candidates retained; never rebuild their executed paths.

## Failure/publication proof

The controlled production-renderer hook now returns immediately on live_error,
leaving live_busy set. After the79 positive frames, each candidate loads the
40-sprite grid, commits its first16 scanlines, then a required BG owner fails
at a later band. All later framebuffer rows remain the prior clean background,
earlier committed bands remain exact, no actors/objects/hero bytes change.
The render returns error9 with live_busy1. Two actual IRQ frames later the full
160x128 field is blank; the partially updated framebuffer is never displayed.
A previously committed partial update is not rolled back. This qualifies the
controlled renderer adapter's fail gate, not a full game's save/error recovery.
The live gameplay caller still needs this gate when the renderer is integrated.

## Evidence

Each of C, immutable+ASM, and mutable+ASM passes79 original/synthetic full frames,
1,617,920 native framebuffer pixels,430,080 normal IRQ pixels and20,480 failed
field black IRQ pixels. Hero/actors/objects preserved, R1zero, stable end stack.
Both ASM variants also execute73,984 exhaustive native packing rows before asset
loading: all17x17 pairs of allowed inks/transparent and all256 old-byte values,
all four destination positions, source/destination guards and source immutability.
In-place host1784 pixel-line +64 full-frame tests and owner/cache failure cases
match the independent source-pixel model. Exact original sprite colours retained.

Paired measured clocks (same79 frames, band commits and failure-read branch):
C24,429,905; immutable+ASM23,232,677 (4.90% reduction); mutable+ASM24,194,048
(0.97% reduction vsC). Normal preparation misses39/36/40, original72 misses6/4/6.
Guards94/71/83B. No new audio underruns; initial audio underruns0 for all variants.
The 40-grid and stagger cases in selected ASM still cost5,381,516/8,141,594 clocks:
this is NOT a full-game frame budget or crowded-scene gameplay-ready claim.

All variants are22,895,808B single padded dependency.UZE files with119 entries,
prior117 payload bytes/offsets unchanged. Selected oam-asm SHA
d369ed3df34018c6d48a8b410fde200335bbf5a9468f85760e122a6b57f2df2b.
Its fixture .text51424/.data200/.bss3589 includes diagnostic self-test and two
new diagnostic flags; it is not the final combined production link. ASM itself
adds no persistent RAM. Self-test runs before the normal timing/audio baseline.

## Next actual work

Prioritize real integration: native hero/sword/actor OAM emitters, real source
entry/file/fact/health ownership, asset/palette/BG-zero-mask changes and correct
menu/scroll/room restoration. Connect202 terrain commands, remaining ground/side/
motion callbacks and the complete player/enemy/health frame. Keep exclusive
source sprite ownership and the failure/publication gate. Current controlled
assets still replace an idle shared-menu atlas; no live binding/menu restore or
normal route claim. Continue reducing native row/span costs as combined-frame
timing is measured, without shrinking the40-entry pool or palette fidelity.
Then earn room17 fight/chest using normal controls and continue the full game.

Normal playable181/checkpoint unchanged; unsupported north still error9. ROM SHA
0298201bfafce1fb972751daa03e8e8d039452f3f4decbc2fc032a2a08abd9a5;
checkpoint SHA f6cd67c6397be1e2be8826c13df52062780a59558091ef0faf1e1d1420f3c1e8.
No playable205 release. New-game-to-ending, later dungeons, save/reset/powerloss
and physical SD/SPM/video/audio/controllers/EEPROM/endurance unverified.

205 evidence delta verified: /home/datastream/dev/uzebox-master/demos/M14Test/default/evidence/cavern205-avr-pack-publication-gate-delta-20261213/evidence.tar.gz, 24907517B, 2651members/271hardlinks, SHA 2e3fcdc518e36a238ffaefa8d403de62e2834ded1ccab1d4717a234f8fb9035a. Parent204 7c381317652be5332609b5daa4963fc29e04eea7b241fbcee8ddba43faf6eee2. All frozen diagnostics through205 and181/180 runtime/checkpoint reverified. Goal remains active; live205 progression, full-game timing and hardware incomplete.
