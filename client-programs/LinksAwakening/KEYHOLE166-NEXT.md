Source166: original background history and B5 animation data
=========================================================

Goal ACTIVE: whole playable game in ONE padded dependency `.UZE`, normal
controller progression, full verification and eventually physical hardware.
Previous goal turn was progress: complete private shake ISR with223native
diagnostic updates and460800actual captured pixels. This turn resolves its
background-data prerequisite. No new playable gate or game159 execution.
No subagents. Source166 helpers/assets remain uninstalled.

Source history adapter
----------------------

`world_bg_ring.h` preserves Game Boy BG map0 as1024tile IDs plus1024CGB
attributes in caller-supplied SPI storage. It implements original00:2941
and2991 command modes: normal row/column copy/fill, transition copy that
ignores fill bit and skipsEE, horizontal wrap within32columns, and actual
nonwrapping column addresses. During transition a skipped ROW byte does
not advance the destination; a skipped COLUMN byte does. Map1 writes remain
caller-owned, rather than accidentally wrapping into mirrored map0.

It decodes source signed tile IDs, both VRAM banks, palettes and XY flips.
Edges are ordered right160,left-2,left-1, with SCX/SCY modulo256. These are
BG colors only; original offscreen OBJ composition remains a separate gate.

`tools/test_keyhole166_bg_ring.py` PASS:
-2560 comparisons against the unchanged original draw routines, all modes,
 both banks,32column starts and boundary lengths. Whole64KiB host backing
 image and source pointer consumption exact per command.
-65536original-VRAM pixel decodes and786432edge pixels across2048views,
 including tile-aligned and unaligned SCY cases.
-EE-writing and unsigned-tile negative controls rejected.
-Aligned edge views use96metadata reads instead of768;384two-byte graphics
 reads remain. No permanent SRAM cache. A general fallback preserves the
 unaligned cases.
-Isolated AVR generic command+edges772text bytes,0static SRAM. The explicit
 source-rest aligned entry point is482bytes total (command180+edges302),
0static SRAM. Source world resting SCY is0/128. A future native caller must
 check/transport this origin before selecting the aligned entry point.
 Includes neither actual SPI/graphics/color backends nor lifecycle hooks.

History evidence from original room transitions
-----------------------------------------------

`tools/probe_keyhole166_edge_history.py` executes original02:7B7F target
configuration,00:2209 region generation and00:2927 both-bank command
application into B5.256cases cover4incoming neighbors,8reachable horizontal
origins,2vertical origins and4controlled previous hidden-map contents.
All163840visible tile/attribute checks match the original B5 map.9216
original commands executed;98304edge pixels recorded.

Horizontal B4/B6 entries each produce one margin image independent of those
origins/hidden cells. Vertical entries each produce32different margin
images. This proves a canonical fixed edge image is not a general substitute
for map history. The hidden maps are controlled source-routine fixtures,
not a claim that every fixture represents a reachable original playthrough.
Complete original world/warp history and native travel remain unverified.

Data prepared for actual game integration
-----------------------------------------

`BGHIST.DAT`:163840bytes,256canonical status0 room records, each320original
tile IDs followed by320original attributes. Exported through original room
load/overlay/object writers, never reconstructed from native DAC pixels.
SHA256 `04598187b30f9c1e69ba9301618d47dd8f56f1535feb2f23459202bacb2868ea`.
`tools/export_keyhole166_world_bg.py`, `world-bg-source.json` and
`world-bg-assets.h` record all room offsets/hashes. Use32-bit seek arithmetic
for room*640; the final file exceeds64KiB. Runtime cut/dig/door/object
mutations must also update history; this base dataset alone is not that hook.

Original1A:6576 was called for all256overworld rooms. Every1024-byte object
attribute group (262144bytes scanned,40unique bank/address groups) has BG
bank bit3 clear. B5's complete256bank0 background tiles are fully written
by its loader, so no inherited background graphics bytes are needed for
that bank. All overworld source object attributes therefore select bank0.
Do not generalize this to indoor maps, menus or OBJ graphics.

Extended staged `KEYHOLE.DAT`:5697bytes,
SHA256 `903a9a5d97eb891654ae291e1b892f7a4bf704b024f89487ce577eaaf999a4e6`:
-Original1313-byte patches/text231/sound prefix EXACT source163.
-4096raw BG bank0 bytes for source8800..97FF at file1313.
-32source BG palette DAC colors at5409.
-Four64-byte original village animation frames at5441.
Source166 `assets.h` has offsets; this does not overwrite source163 assets.

Candidate B5-only allocation of the entire5697-byte payload at bank0:12408
ends18105; an additional384-byte prepared BG-edge cache ends18489. Both end
before entity data18552 and all cut/extra/chest/block data. Hero art uses
PARTS_BASE6C00 and Bow art60940. Source B5 has no placed NPCs. This is still
a candidate: all runtime writers/dynamic actors and published cache lifetime
need an actual native audit. Do not overwrite the cut metadata to fit art.

Both BGHIST.DAT and extended KEYHOLE.DAT must be appended INSIDE the one
padded `.UZE` using packrom dependency support. Existing111offsets can remain
intact; adding both assets makes113entries, within extended192capacity.
Never distribute loose runtime SD files. No game bundle was repackaged yet.

Animated graphics are required, not just static edge pixels
-----------------------------------------------------------

B5 uses source animation group3. Its changing BG IDs are6C..6F. B5 has16
visible6Ctiles, and B6 also uses6D extensively, including possible old edge
history. A static4096-byte graphics copy is insufficient during the223
rumble sequence.

`world_bg_village_animation.h` preserves count/offset and requests a64-byte
copy each16updates, using the original offsets0/64/128/192. The source
counter/offset are GLOBAL state, not counters to reset on B5 entry.
`tools/test_keyhole166_village_animation.py` compares every initial8-bit
counter and all4source-constructed offsets for223updates:228352original
Vblank-animation calls,14272copies, whole4096-byte BG graphics exact each
update, including count wrap. Isolated AVR26text bytes,0static SRAM.
Actual native animated-cell redraw and global clock transport still pending.

Memory/installation next steps
-------------------------------

1. Install persistent2048-byte map0 history across Field owners. The
   source-model candidate1:5000..57FF is currently FONT.DAT, loaded by each
   program boot. It is NOT free today. Field normally uses TEXTFONT6000 for
   dialogue, but Root/title/file/font and indoor-return lifecycle must be
   audited/migrated before claiming that region. Do not silently overwrite
   history on SPM, menu, new-file, warp or reload. Source origin/count/offset
   and validity need explicit lifecycle fields. FieldTravel source fields
   currently total42bytes ending18CA; a header near18D0 is a candidate only,
   requiring native static bounds checks and an all-writer audit.
2. Load BGHIST640-byte room records and apply original transition placement
   into history; feed runtime mutation commands into it too. Preserve source
   room origin across owners. Establish original reset/reseed semantics for
   warps and inventory rather than assuming a clean hidden tilemap.
3. Use B5 raw graphics/colors/animation to build actual BG edges in the
   candidate SPI cache. Recompute when relevant animation/history changes.
   Integrate animated visible B5 cells as well. Qualify and composite any
   offscreen original OBJ pixels (BowWow, carried object, bomb, etc.).
4. Wire source164separate transient storage, actual C0 collision/nativeUP1,
   key6,223input/menu gate, per-file status, source SFX/music including70
   post-rumble updates, patches24/8, C2->E3/object backup and true entrance.
   Republish source165432-byte idle cache tail after tile flush and before
   clearing live_busy. Fresh full-game159 must be frozen before native
   controller progression. Current staged159 has59074flash/3756SRAM/2366free;
  482BG+26clock+592transient isolated text is1100bytes, excluding IO/hooks/
   final linking. No whole-gate fit claim yet.
5. Verify the normally earned Slime Key-to-gate route and all entry/reentry
   contexts, then Key Cavern, remaining game, full entity lifecycles, saves,
   newgame-to-ending and physical hardware. The full goal is unfinished.

Preservation and disk cleanup
-----------------------------

The verified game remains native158 ONE22263906-byte padded dependency UZE,
29programs83assets111entries/no runtime companions, SHA256
`b413caf747f029f4938625d287c101d068778b9678dc0a76b64a6fcbbb690b69`.
No game or private renderer execution/rebuild this turn. The source165
frozen video diagnostic and current private renderer remain byte-identical.
Existing5125targeted GAME preparations remain the latest gameplay proof.

The shared disk nearly filled during other ongoing work.26identical old
original evidence states were consolidated with verified hard links,
reclaiming19279872allocated bytes.3292identical immutable snapshot/profile
files through158 were likewise consolidated, reclaiming363327488allocated
bytes. Every path/content preserved, current source/159/165/166 untouched.
All29frozen manifests through158 were then rehashed:49935files exact,
40565distinct inodes. Reports: originaldefault/cleanup-20261213-historical-
state-duplicates.json and currentdefault/keyhole166/frozen-dedup-report.json.
Never rebuild/edit those shared immutable historical files in place.
