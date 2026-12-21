Source167: persistent SPI layout and lossless menu font migration
==============================================================

Goal ACTIVE: implement the entire playable game in ONE padded dependency
.UZE, normal controller progression, emulator verification and hardware
validation. Previous source166 goal turn was progress. This turn completes
all29 fresh image builds needed before installing persistent world history.
No new game bundle or native game progression; last verified game is158.
No subagents. All game167 staging outputs remain unexecuted/unfrozen.

Shared layout and font
----------------------
spi_world_layout.h reserves SPI1 boss palette4E00..4E7F, known masks
4E80..4F7F (256bytes), header4F80..4F9F (32bytes), tile/attribute history
5000..57FF (2048bytes). Framebuffer ends4D00; boss circular history occupies
4D00..4DFF. Boss reward palette backup moves from5000 to4E00. Full-game
computed-write/lifecycle qualification is still needed before relying on
this layout across SPM, warps and resets.

All chained combat owners stop loading unused FONT.DAT. CHAIN_IMAGE0
frontend uses packed_menu_font.h:560bytes at SPI0:54A0..56CF, in the gap
after the scene and before music5800. Field reuses this transient gap for
shovel/HUD and never enters the frontend. SPI1:5800 is the world index,
NOT an alternate font placement. All64 glyphs reproduce2048bytes/4096pixels
exactly; glyph53 is ink2, glyph58..63 use two bits/pixel. Decoder uses
existing32-byte scratch,222 isolated AVR text/0static SRAM. A shared Python
packer derives this data at packaging time for a new frontend consumer;
legacy FONT.DAT consumers remain supported. Actual packrom dependency test
passes both cases, padded UZE/program intact/source FONT unchanged/no extra
runtime files. Synthetic packaging programs are never executed.

Frozen real-AVR/SPI diagnostic
-----------------------------
default/font167/native-harness/FONT167.UZE is61952bytes, SHA
60deee41f2cb675697eb9503e286f206c6bfc45184c35d4cd2beb72547fc8721.
NEVER rebuild it. Its15-file frozen.json was recorded before execution.
default/font167/native1/results.json PASS actual64glyphs/2048bytes,
in-place guards/SP/R1/all128KiB SPI comparison, readonly font decode, boss
palette writes only128bytes at4E00,2432bytes BG masks/header/history intact.
This is isolated diagnostic proof, NOT actual menus, SPM or boss-fight proof.

Fresh all-owner build and fixes
------------------------------
tools/build_layout167_programs.py builds all29 roles with extended archive
support, checks60KiB application limit/static SRAM and absent old font name.
default/layout167/builds.json is the authoritative per-image table. Root
61416flash/3765SRAM leaves24bytes. Tail61084/3784 leaves356; Bottle61392/3635
leaves48; Bottle2 61316/3689 leaves124; Bottle3 61306/3693 leaves134;
Genie60768/3722 leaves672; Trendy59744/3794 leaves1696. Plain private shake
owner58992/3756 leaves2448; maze60344/3754 leaves1096. Static SRAM fit alone
is NOT stack or gameplay timing proof.

Compiler choices are local to combat.o/explicit roles, never cycle-counted
assembly; no --relax. Probe reports retain failed alternatives. Make does
not detect flag-only changes: move ONLY your unexecuted staging combat.o
aside before rebuilding a changed role. Never rebuild frozen158/164/165.
SfxMask for channels0..2 uses channel?channel<<2:1, preserving masks1/4/8
and saving32Root bytes. Full compiled shared/private SFX movie regression
passes. Crow rock glue now uses CROW_OBJECTS/PHYSICS aliases (SUPPLY already
maps them to supply constants), fixing undefined supply constants in Crow
build. Rock native source test fixture now supplies constructor tile scratch;
224pickup/carry+64render+144guarded fields PASS. All29 roles compile.

One full-build attempt hit an externally filling filesystem. Only our
unexecuted staging intermediates were temporarily moved to /dev/shm; all
paths are restored, no temporary symlinks remain. Failed logs retained.
Frozen1582169files and frozen164/165/font167 manifests rehashed exact;
158game22263906bytes SHA
b413caf747f029f4938625d287c101d068778b9678dc0a76b64a6fcbbb690b69
unchanged. Public release unchanged. No new gameplay claim.

Next actual implementation
--------------------------
Install known masks/header/source BG ring with full newfile/SPM/warp lifecycle.
Track source SCX/SCY and source mutations (cuts/digs/doors), not canonical
metadata as invented hidden history. BGHIST.DAT256*640 requires32-bit seek.
Then source166 animation/global clock, real private shake edge publication,
offscreen OBJ, source164 key6/C0 collision/223timer/status/audio+70tail/
patches and entrance. Embed BGHIST and extended KEYHOLE data INSIDE the
single future bundle. Current source166 data/helpers are still uninstalled.
Some images remain near-full: use genuine optimization or additional internal
images within the same UZE as necessary; do not drop authored features.
Freeze fresh game159/next before real execution, transport the earned158 key
checkpoint through actual SPM, progress using normal inputs and verify pixels,
stack guards, sound and timing. Then Key Cavern/all later game/newgame-to-
ending/menus/durable saves. Hardware SD/SPM/reset/powerloss/EEPROM/video/audio/
controllers/long-session qualification remains outstanding.
