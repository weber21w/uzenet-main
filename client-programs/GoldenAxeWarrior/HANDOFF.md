# Golden Axe Warrior development handoff

Updated 2026-11-01 for the move from Windows to Linux. This file describes the
last validated development state; no gameplay changes were made for this handoff.
Start here, then read README.md and the latest entries at the end of
game/PORTING.md. Older entries in PORTING.md are historical, sometimes superseded.

## Objective and decisions already made

Continue the native Uzebox port, currently finishing the first dungeon. The
user's most recent development request was to finish the remaining dungeon
items. This handoff request does not authorize publishing another release.

- Reference hardware/design: ../Zelda3/, ATmega644 at 28.63636 MHz, 128 KiB SPI
  RAM, SD via resident Bootloader 5 (5.0.6+). Native C/AVR assembly, not SMS
  emulation. Original Z80 execution is an offline asset/behavior oracle only.
- Custom HSYNC SMS PSG mixer, no FM; accuracy sufficient for this game's music
  and SFX. Stream music from SPI RAM. Music/assets are appended to the UZE bundle.
- Preserve the full 256x160 field, with three HUD rows: 256x184 displayed.
- Co-op: independent screens, authoritative shared battle when together, no
  player damage to other players. Trust a guest's reported enemy hit even if
  the owner's enemy position or phase has since changed. Share quest rewards;
  personal ordinary drops, wallets and stats. Death/retry must retain live facts.
- Old development save/format compatibility is unnecessary; no need for migration.
- Published UzeNet catalog build 1 is immutable. Main local build 2 is separate.
  Do not publish just because the user says Continue.
- Keep shared kernel, BL5, reference demos and emulator/firmware sources unchanged;
  use private copies for fixtures. No Git repository was present in this workspace.

## Verified artifacts (hashes rechecked on handoff)

| Artifact | SHA256 | Resources |
| --- | --- | --- |
| default/GAW.UZE | c93976f89c0b526bf82e84a1f04a3198e4b1f13bf9b36297d04410c2ae529270 | 358,912 bytes; gameplay 60,110 flash / 3,592 static SRAM |
| default/dungeon-preview/GAW.UZE | 765dd546146d74d408bb585e966a4e7b2f4a91601e1025f177bcea9017282689 | 328,192 bytes; 44,508 flash / 3,271 static SRAM |

The campaign has 39 connected outdoors plus 3 interiors, 161 spawns and 13
overworld enemy types. It has title/story, solo/live UzeNet selection, shops,
NPCs, checkpoints, death/retry, inventory and PSG music/SFX. Save tag 21 uses
60 bytes in two EEPROM blocks. Main gameplay flash has only 1,330 bytes free.

The dungeon is a SEPARATE native workbench, not reachable from the campaign.
It starts at local room 14 / source 228, (136,144). Controls: D-pad move,
A attack, Start pause/retry after defeat, Select next debug room, B previous.
It has 16 streamed maps, actors 67/71/95, all three scripted key rewards, the
room-164 clear gate and room-181 bridge. Facts persist across room revisits
in RAM. It has NO EEPROM saves, live UART session, catalog marker or title.
Debug room cycling does not prove a naturally traversable completed dungeon.

Private atlas: 207 background/UI/font tiles; sprites 5,664 SPI bytes; music
89,984 bytes; map cache [95648,96416). Metadata starts at 100000. Last focused
AVR emulator fixture measured 825 bytes stack gap; not a bound for future boss
or live networking. See default/dungeon-preview/preview.json for build metadata.

## What to transfer to Linux

Copy the entire game directory INCLUDING hidden default/.build, assets, tests,
tools, the two UZE artifacts and this file. There is no VCS history to recover
untracked local work from. Preserve the surrounding uzebox-master layout:
tools/build.py resolves the kernel as ROOT.parents[1]/kernel.

Keep ../Zelda3/ and ../SpiRamTiles/ (SMB3 sprite approach) as references. Keep
the actual private emulator sources in default/.build/network-test/emulator/.
The network fixture builder currently copies its reference from
../Amoebax/default/network-test/emulator/ (despite its older LinksAwakening
docstring). Network host fixtures also depend on C:/uzenet-master/custom-firmware;
copy that source separately if continuing those tests. Do not copy credentials
into these notes or assume an ESP module needs reprovisioning.

Important generated material to retain:

- default/.build/probe/: original SMS snapshots, including lab1-entry,
  lab1-room-*, lab1-cleared-164 and lab1-cleared-181. Each snapshot is a set of
  .json/.cpu/.ram/.sram/.vram files, plus an image. This is expensive evidence.
- default/.build/dungeons/lab1/: LAB1.DAT, oracle.bin, combat-assets.json,
  geometry.json, combat-source.json and other source comparison outputs.
- default/.build/game_assets.h, asset_meta.h, bundle_layout.h, music_meta.h,
  dungeon_combat_meta.h, dungeon_geometry_meta.h, GAWAST.DAT, GAWMUS.DAT,
  game_layout.json, build_flags.json, gameplay.uze and frontend outputs.
- default/.build/dungeon-preview/: application.uze, symbols.json, native ELF,
  and emulator/results.json plus reviewed images (gate-open.png, bridge-open.png).
- default/.build/network-test/emulator/bootloader_builtin.h: real 4 KiB BL5
  fixture used by tools/bl5_fixture.py. Never add that firmware to production.

ROM: assets/Golden Axe Warrior (1991)(Sega).bin, 262,144 bytes, SHA256
164223b3c2e0e081f7908a6a6828b23f0e75934f215e98b1094958bb96ec51a4.
This is the locally supplied extraction input, not a redistributable source asset.

## Linux setup and known portability work

Linux has NOT been tested in this session. Python 3.12+, host GCC, AVR GCC,
binutils-avr and avr-libc are needed. Set CC=gcc; AVR_BIN can select the AVR
tool directory, otherwise tools/build.py searches PATH. Match compiler versions
when assessing flash-size/hash differences; LTO/toolchain changes can matter.

Use a Linux virtual environment and install requirements-audio.txt. Do not use
the copied Windows native Python extensions: rom_machine.py prepends
default/.build/python to sys.path, so replace that directory's Windows packages
with Linux installations or move it aside before using the venv. Requirements
are z80==1.1.0 and Pillow>=10. Preserve the z80 version for raw CPU snapshots;
verify snapshot compatibility on Linux, or regenerate source captures if needed.

build_flags.json contains absolute Windows include paths from the last campaign
build. Regenerate it or carefully rebase its -I entries before the private build.
A full tools/build.py regenerates it but also REBUILDS default/GAW.UZE; archive
the validated artifact first. The private builder itself assumes the production
headers, asset records, music and completed bundle already exist.

The emulator fixture is presently Windows-specific:

- tools/build_network_test.py hardcodes MinGW, SDL2 Windows flags/libraries,
  bcrypt crypto, peer.dll and the firmware path. It needs a Linux build path.
- tools/check_dungeon_preview.py expects
  default/.build/network-test/emulator/cuzebox.exe and prepends
  C:/mingw32/bin; to PATH. Use a native API-enabled CUzeBox executable and an
  OS-appropriate PATH. The .exe suffix alone is not the substantive problem.
- tools/check_network.py and other emulator checks have similar assumptions;
  audit those before running. SDL2 development libraries will be needed for a
  native emulator. Full network host tests also need a Linux crypto/library build.
- A host test executable named *.exe can still be a Linux ELF produced by GCC;
  distinguish harmless filenames from actual PE binaries and Windows APIs.
- Preserve the fixture startup sequence: launch GAW.UZE, connect API, then
  LOAD_ROM WAIT services.hex. Starting directly on the hex previously produced
  a false MUSIC_NO_RAM startup failure. That was not an SPI implementation bug.

Do not modify the game to paper over tool/fixture startup failures. On Windows
CoreCLR and disk/commit pressure were sometimes limiting; the faster Linux host
should help. No known owned fixture processes were left running.

## Validation order

All paths below are relative to the game directory. Adapt the emulator tooling
first as described above. Do not run asset/header readers concurrently with the
private builder: it temporarily changes three production generated headers and
restores exact original bytes in finally. A forced kill can bypass that cleanup.

```sh
export CC=gcc
# With valid production prerequisites and rebased build_flags.json:
python tools/check_dungeons.py                 # if bank/captures need regeneration
python tools/build_dungeon_preview.py          # includes all 768 private loot cases
python tools/check_dungeon_combat_source.py
python tools/check_dungeon_preview.py           # after native emulator setup
python tools/check.py                          # existing main regressions/mixer timing
```

Do not casually regenerate everything before retaining the transferred evidence.
tools/build.py is the full production bootstrap if prerequisites are missing;
tools/trace_audio.py is part of the documented full regression preparation.
See README.md for individual campaign source/emulator checks.

Last development validation, recorded before this handoff:

- Source/native dungeon: 248 movement fields, six guard steering choices,
  400 type-95 proximity/random choices, four reversals, protected appearances,
  three real key scripts, gate/bridge source travel and 32,805 bat hitbox cases.
- Private build: 768 native loot outcomes compared with original death code.
- Host dungeon protocol: state/timer validation, malformed-message atomicity,
  trusted hits, shared key duplicate suppression and geometry authority takeover;
  dungeon-profile network/co-op AVR compilation passed.
- Real BL5/SPI/AVR fixture: all 16 maps, 655,360 base pixels, 40 source actor
  poses through linked RAM-tile compositor, combat/death/retry, all three keys,
  gate/bridge source pixels and collision/travel/reload, controls, full height,
  audio and 217/66-cycle mixer timing. Hash-bound results.json says passed=true.
- Existing main tools/check.py regressions passed, including gameplay/assets/
  dialogue/co-op and all compiled mixer paths. These were NOT rerun merely to
  write this handoff. Main and private artifact hashes were rechecked instead.

## Code map and current dungeon facts

- game/dungeon_combat.c/.h: native 67/71/95 AI, room-clear rewards, monotonic
  quest merging and flash-backed map/collision patches.
- game/dungeon_preview.c: standalone main, debug room selection, retry and
  elapsed-video-tick handling. Button counters preserve one-field taps through
  long renders. No live network/event transport in this program.
- game/core.c and render.c: conditional GAW_DUNGEON_COMBAT integration;
  original hitboxes, poses, per-room palettes, spawn HP and appearance handling.
- tools/extract_dungeon_combat.py: original SAT pose/loot capture, per-room
  palettes, source clear mutations and generated combat/geometry headers.
- tools/build_dungeon_preview.py: isolated native image; asserts production UZE
  unchanged and restores production headers. Both PREVIEW and COMBAT defines.
- game/coop.c/.h and network/network.c: conditional private protocol v9;
  default campaign protocol remains v8. Bank kind table {0,67,71,95}; no splits.
  Unused 14-byte outdoor terrain payload carries two quest bytes plus zero
  reserved bytes. Entire message validated before state changes, max 128 bytes.
  Host tested only for dungeon; live cross-program integration is pending.
- game/dungeon_bank.c/.h: callback-based validated GAWDNG1 bank reader, not
  integrated into main. Original LAB1.DAT: 42,514 bytes, SHA256
  ad846f235b578a61df3a64c5b99e3d9317ce7c17fd7a5b095b19fa0a3ba790fd.

Local/source room order:
0/117, 1/132, 2/133, 3/147, 4/148, 5/164, 6/165, 7/179,
8/180, 9/181, 10/182, 11/196, 12/197, 13/212, 14/228, 15/229.
The geographic +/-16 and +/-1 neighbors are candidates, not a fully proven
door graph. Retargeting the source loader for captures does not prove access.

Quest bits 0/1/2: keys from source 229/197/147 at (128,96), once each. Scripted
key occupies slot 6, outside encounter actors. Only room authority creates it.
Key collection merges receipt once; ACK reward is zero to prevent double award.
Bit 3: clear all three type-95 monsters in 164, open north into 148.
Bit 4: clear all five actors in 181, create bridge (before southward Y96 stop,
after Y136). Mask is 31. These are RAM-only facts in the workbench.

IMPORTANT correction: type 95 is NOT a spring trap. It is a killable monster
with 6 HP, 8 contact damage and ordinary hitbox 5. Old trap-95 notes are wrong.
Actual spring hazards are tile/script based. Type 67: 6 HP/4 damage, quarter-
pixel 32-field legs. Type 71: 2 HP/2 damage, eight headings. Type 95: half-pixel
16-field legs, asymmetric proximity decision and reversal. Native RNG and bat
rest behavior are adaptations; type-95 windup restarts a 33-field clock while
the source carries prior animation phase. Appearance is protected for 30 fields.

## Next implementation work

Recommended next bounded chunk: source-proof and implement type 74, including
sprites, loot, hitboxes, state validation, host tests and linked-emulator poses.
Then finish the first dungeon's locks/torch/chest/Battle Axe, boss 104 and crystal.
Spring hazards and remaining clear-door/trap scripts also remain. Do not label
the dungeon complete until natural traversal and rewards have been exercised.

Integration afterward needs two outdoor rooms (source 184/185), global room IDs
and state capacity (currently 42 rooms in capacity 48; adding 16+2 gives 60),
BL5 program-bank transfer, persistent save facts/equipment, and live co-op
handoff preserving Game/Coop/UART/module state, timeouts and authority. Main
flash is nearly full; separate program banks are required, not just more assets.
Dungeon death/retry currently resets a solo RAM run; it is not the campaign's
live co-op retry behavior. Rebuilt campaign compatibility IDs hash source bytes.

Verified source entrance: campaign local 41/source 183 east at (240,64) ->184;
184 east at (240,112) ->185; 185 Up at (136,104) ->namespace 2/source 228,
music 0x83; 228 south ->185. Both west returns verified. This is distinct from
source 98's final temple. Natural 228->212 and return were also verified.

## Original ROM research pointers

Use tools/rom_machine.py SmsProbe and existing tools/check_*_source.py patterns.
The source probe's VDP timing is coarse; direct routine/captured data comparisons
are evidence, not a claim of complete SMS emulation accuracy.

- Actor common update: 0x26B6..0x2767; dispatch table 0x2B63 + 2*kind.
  Stats bank 12 at 0xA0EA+(kind-32)*4; room spawns at
  0xA34E+(room+256*dungeonIndex)*8. First dungeon index 1, namespace 2.
- Type 74: stub 0x4F44 -> bank-2 table 0x9A1B. Subtype 74 sets actor+32=0;
  subtype 75 sets it to 1 and has extra hit/cloning logic. Do not add 75's
  behavior to 74. Common appearance 0x984F; animation 0x9251, rate 5/two frames.
  Choose 0x9A58 via 0x4AB7; descriptor 0x9B0D: 16 fields at 1 pixel.
  Move 0x9A66: wall/random<2 ->choose, otherwise rest32/state8.
  Rest 0x9A92: random<2 ->choose, otherwise another rest32.
- Boss 104: stub 0x51AE, state table 0x51B7. Init 0x51CB at (128,56),
  dir1, timer64, animation 0x9B6A rate20/two frames. Descriptor 0x548A:
  half-pixel, 16 fields/eight directions; attacks/dashes need further proof.
  HP12, armor2, contact4, box38. Verify starting-axe damage/armor interaction.
- Hitboxes bank 2 at 0x8100+4*box: signed left,width,signed top,height.
  Box5 [-7,13,-15,13]; bat46 [-8,16,-16,8]; boss38 [-13,24,-24,24].
- Room script table bank 2: 0xB762+2*(room+256*dungeonIndex).
  147/197 key 0x5ECD; 164 clear gate 0x5EB1; 181 bridge 0x5E75;
  148 torch script 0xB5AA (BC014C ->0x5E45);
  179 script 0xB640 (E3 ->0x5F2B then0x5F0D);
  180 script 0xB649 (E3 ->0x5EB1);
  182 chest script 0xB64F (BC0264 ->0x5D59);
  229 script 0xB6FE (E2 ->0x5F2B then0x5ECD); 228 exit 0x654D.
- Generic key locks 0x5BB4: source key count C0DE/master key C0EF; Up at Y40,
  west X32, east X224, flags&E0==A0. Consume 0x5C56. North bit5 via0x5C63,
  west bit6 via0x5C68, east bit7 via0x5C7F, including opposite neighbor bits.
  Source 164 gate is a room-clear gate, not this key-lock mechanism.
- Chest 0x5D59; equipment 0x5D99..0x5DE8. Source 182 (B6) goes via0x5D8D
  to0x5DCC, C0E1 0->1, dialog4: Battle Axe. C060/BC0264/BC014C refer to
  name-table BYTE offsets, not metatile indices; computed by0x2CF8.
- To clear source rooms, inject pending lethal damage into each original actor:
  +24=1 HP, +29=2 pending damage, +30=0, +31=C3 attacker, +6=0, +26=0 armor;
  run normal frames with protected player. Do NOT erase slots: that bypasses
  encounter-count decrement, death, loot and room-clear scripts.
- check_loot_source.call(p,address) sets PC/SP with breakpoint0x4000. Do not
  resume ordinary p.frame afterward without restoring execution/breakpoints.
- For quick offline disassembly: from z80 import Z80Machine;
  Z80Machine._disasm(bytes(p.mem[address:address+4])).

game/PORTING.md is CP1252. Append ASCII via bytes or explicitly preserve its
encoding; do not accidentally rewrite the historical document as UTF-8.
