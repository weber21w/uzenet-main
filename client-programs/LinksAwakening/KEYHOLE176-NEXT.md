# Playable B5 keyhole unlock, shake and opened-room retention

Whole-game goal ACTIVE/unfinished. Previous175 turn was progress (AVR clock
qualification and owner-space/routing), not playable gate completion. This turn
integrated and executed the actual earned keyhole unlock sequence. Worktree:
/home/datastream/dev/uzebox-master/demos/M14Test-kiki-bridge-work.

## Current bundle and earned continuation

ONE padded default/keyhole176/LINKAWAK.UZE,22550081 bytes,
SHA256 1f9eac3934992dc1a159874b229db9bc3fa60fea6485ccdeddbb31cb1bffe736.
packrom dependency embeds30 program images (root+29children) and85 assets,
114 entries, zero loose runtime companions. Eight Field owners rebuilt and
new GATE.UZE owner30 plus KEYHOLE.DAT appended. Other21 programs/all84 previous
assets inherited byte-exact174;112 previous payload offsets retained. Root
program/padding unchanged; dependency-size header field necessarily changes.
Never rebuild executed176,174,175 phase diagnostic or older frozen artifacts.

Latest PRIMARY earned checkpoint:
default/keyhole176/native-reentry2/checkpoints/Link_s_Awakening_DX/slot_8.czs
SHA256 346ffacc2d83c82f93374548d7ff32e6fcbdfb47532bb943c56873b32ce0fc25.
B5(96,90),UP,HP5,key6,B sword/A Feather. Gate status16/opened door E3 and
native physics3 atcell16. Current source/render gate contact ignores repeat
contact. Key Cavern entrance traversal and content are still NOT implemented.
Independent replay has a separate checkpoint; it does not replace this lineage.

## Native implementation

slime_keyhole_native.h connects source leading collision points/C0 object
contact to exact leaves/key6 (not consumed), per-file session status16, separate
16-slot transient pool,223-step source scheduler, source sound requests0/62/214,
input/inventory/action blocking, patches at countdown24/8, shake and delay80 at
timer10. Default music5 resumes70 updates after rumble ends, frame292 from the
first scheduled update. SFX48/49/50 use original payload streams (11/192/78
frames, channels2/2/0); exact analog samples/hardware audio remain unverified.

Gate load stages5697-byte KEYHOLE payload at bank0:12408..18104 and384 decoded
BG edge pixels18105..18488. B5 source has no placed actors; ordinary inventory,
player equipment, BowWow/carried objects/dynamic loot remain. GATE58936 flash,
3755 SRAM,2504 flash bytes free. Eight other Field sizes unchanged175.

IMPORTANT finding: actual earned incoming history at relativeorigin96,0 has
all three margins known and NONE uses source animation tiles108..111. Its384
BG edge pixels are independently decoded from original VRAM/palettes and match
actual native cache exactly. This legitimately qualifies STATIC BG on this
route without inventing a global clock. No claim for animated margins on other
histories or general offscreen OBJ: Bow0,placed0,carried/rock inactive here.
Global clock helpers175 remain qualified but UNINSTALLED. Both global animation
and possible offscreen OBJ composition still need full-game fidelity work.

Private IRQ shifts+1/-2 and keeps HUD fixed. Full432-byte tail begins at
pixels+57*32-432; first384 bytes carry playfield edges and48 ignored HUD bytes
follow. Main republishes the384 pixels after HideoutFinish while live_busy1,
so ordinary composition can retain its full tile cache. Opening/music scratch
uses first512 bytes and cannot overwrite that tail after publication.

Source BG history receives the original two fill commands at the transported
map origin. Final patch updates source object backup1:EF27 and native NAV
object16, plus native physics and its bank0 backup; revisits queue the opened
patch again. The patch is applied at a normal render, not synchronously at the
SPM arrival marker; checks must allow the first actual rendered preparations.

Logical reservations: session schema1:18D0..18D6 (magic+3flags), after FieldTravel
whose real compiled structure now asserts end<=18D0; transient pool1:5FB0..5FF0,
exactly after912 physical-item bytes from5C20 and below font6000. Only GATE uses
its private scene payload; other room scene loaders overwrite it intentionally,
and GATE reloads it on return. reservation-audit.json is logical interval and
route evidence, NOT exhaustive all-game/hardware/newfile/EEPROM proof. Like
existing session inventory, new-file/EEPROM migration is still unfinished.

## Controller and emulator evidence

All game input/state progression came from actual174 earned B5 state; only
VFAT host file metadata was refreshed for the larger ROM (every CPU/SPI/game/
SD-hardware/input chunk retained byte-exact). Read-only hardlink runner verifies
cluster2 before loading checkpoints and unchanged ROM hashes after exit.
No player HP, position, quest or FLASH injection. Free SRAM canaries are tests.

- game1:40 preparations, wrong exit column blocked at104,96; preservedSlot0.
- game2:371 preparations/two physical SPMs into new FIELD then GATE. Checker
  tried an unbounded lateral move at solid boundary100,112. Saved actual state
  through API then interrupted only own checker. Preserved interrupted.json.
- game3:24 preparations; bounded test still aligned too close to wall atY104.
- game4:87 preparations; physical keyhole contact104,90,68 source rumble
  updates pass, then pixel check used wrong capture lag at first shift. Real
  transient timer155/HP5/key6 retained inSlot0; no restart of earned progress.
- game5 continues that exact checkpoint:155 remaining source updates +70-tail,
  normal movement,227 preparations PASS;15 full IRQ captures345600 pixels,
  162 untouched free-SRAM guard. All104 quest bytes/HP5/key6/video/errors retained.
- Independent native-replay1 uses actual earned pre-animation game4 Slot2,
  explicitly a regression replay separate from primary continuation:295
  preparations,ALL223 updates/70-tail,19 captures437760 pixels PASS, both first
  shift directions/transitions/HUD/patches,162 guard. Max rumble preparation
  69211<212800cycles. Music resume loader includes SD/yields (~1519013cycles),
  excluded from ordinary-frame budget; do not call that a steady gameplay frame.
- reentry1:30 preparations/two full-FLASH-verified physical SPMs; assertion too
  early at arrival with keyhole_patch2 queued, physics1/objectC2 not painted yet.
  Read-only reentry-observation confirms queued patch and retained flag16.
- reentry2 continues actual failed reentry checkpoint, settles3 real neutral
  preparations:48 preparations/two further full-FLASH-verified SPMs, opened
  source/native patch restored,40held-Up updates cannot retrigger,all3fileflags/
  104questbytes/HP5/key6 retained,167 guard PASS. Latest PRIMARY Slot8 above.

Capture timing is fixed, not flexible: at preparation N begin the CUzeBox
capture contains N-2's published image, as original165 IRQ fixture established.
Successful checks snapshot framebuffer/palette/attributes/margins at N-2 and
compare all23040 DAC pixels with that exact fixed lag. Never accept either
current or previous pixels interchangeably. Passed IRQ captures also exercise
live cache publication after real sprite composition, unlike175 timing model.

frozen.json/compiled-dependencies.json/source176 freeze program inputs BEFORE
execution; source176 tools include the original checker version. Exact corrected
executed checkers are retained beside each run and in the evidence archive.
verified-summary.json supersedes conservative pre-execution builder flags.

## Next full-game work

Implement original Key Cavern entrance traversal and the dungeon itself, then
remaining game content/progression. Need source warp record/destination/return,
new owned program and bundled assets while preserving current opened B5 state.
Do not expose an exploration shortcut as normal progression.

Keep ONE padded packrom dependency .UZE for all images/data. No per-dungeon
runtime downloads/files. Preserve176 and use177+ for any changed executed gate
image. Continue from PRIMARY reentry2 Slot8 with ordinary controller input.
Global animation/lifecycle mapping, general margins with OBJ, full newgame/menu/
file/reset/EEPROM persistence, remaining RPATH movement/equipment fidelity,
all later dungeons/finale still unfinished. Hardware SD/FAT latency, SPM/reset/
powerloss, EEPROM, analog audio/video/controller and long sessions unverified.
Public canonical release unchanged; this is a development continuation bundle.
