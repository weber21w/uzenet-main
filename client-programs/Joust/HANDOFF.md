# Joust development handoff - November 5, 2026

Read this before continuing. This is the authoritative project at
`/home/datastream/dev/uzenet-master/client-programs/Joust`, transferred from
`C:\uzenet-master\client-programs\Joust`. Older Joust demo checkouts are not
current. Do not overwrite Gauntlet or work on a shared kernel.

## Objective and authorization

The final production game and private kernel must be standalone assembly,
with no compiled C implementations. Continue in bounded, verified steps. Preserve behavioral C as noncompiled `docs/reference/*.c.txt` notes.
Inspect compile guards and linked symbols before identifying production C.
Optimize worst-case frame/tick cost; preserve 60 Hz video, 30 Hz simulation and
composition, 62 RAM tiles, and the 176-byte stack reserve. All emulator tests
must explicitly use `--stack-guard 16`; do not reduce the reserve further.
Local development is authorized. Publishing requires a separate user request.
Do not modify shared firmware, shared kernel, or production services.

## Confirmed original Beginner egg behavior

On November 5, 2026 the user explicitly requested preserving the original
7800 Beginner rule: eggs never hatch, including egg-wave eggs. See
`assets/disassembly.txt`, `AttemptToHatchEgg` (around line 1000), whose
Difficulty==0 branch exits before hatching. Production C reference and native
assembly match this rule. Do not add an egg-wave exception. An attempted local
build-148 exception was cancelled and reverted before publication. Sources,
ELF, HEX, source digest and final padded UZE were restored byte-for-byte to
verified/published build 147. Inactive experiment notes remain only under
`default/native/cancelled-egg148/` and test output directories; they are not a
new release. The subsequent build 148 fixes respawn-feet layering only; the egg exception remains reverted.

## Current local build 171; published build 147

The native game and private kernel compile only AVR assembly across
all four audio and network profiles. Network polling, score ROW decoding,
room shutdown and session storage leave the C build. The no-sample
profiles use the native sound timers without sending TIA register writes.
The checked RAM translator exits through an assembly abort routine.
Program 60044 (1396 free), 62 RAM tiles, 177 stack bytes available and
176 reserved. See docs/iteration_301_assembly_rom.md and
default/native/iteration301-verification.json.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 171.
Nothing published. Next compatibility build: 172.

## Previous local build 170; published build 147

The game entry point, renderer BSS and title/sprite assets now link
from native_entry_avr.S and native_assets_avr.S. The default ROM's only
remaining compiled game C is joust_net.c. The private kernel stays
assembly-only. The offline sample-enabled profile now compiles no C.
The no-sample development profile still uses platform_stub.c.
Program 60426 (1014 free), 62 RAM tiles, 177 stack bytes available and 176
reserved. See docs/iteration_300_native_entry.md and
default/native/iteration300-verification.json.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 170.
Nothing published. Next compatibility build: 171.

## Previous local build 169; published build 147

Native audio startup, resident FAT access orchestration, SPI copy/CRC,
boot progress and backend initialization now link from
tools/native_audio_load_avr.S. The same assembly object owns the audio
state and generated sample/synth lookup tables. Production no longer
compiles joust_audio.c, leaving joust_native.c and joust_net.c. The private
kernel still links entirely from assembly. Program 60418 (1022 free),
62 RAM tiles, 177 stack bytes available and 176 reserved.
See docs/iteration_299_audio_loader.md and
default/native/iteration299-verification.json.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 169.
Nothing published. Next compatibility build: 170.

## Previous local build 168; published build 147

The private kernel now links entirely from assembly. The three palette
tables and return-only VSYNC callback use kernel/joustVideoMode.S.
Native no longer generates or compiles uzeboxVideoEngine.c or its Mode 13
C include. The chat footer's 26-byte BSS object now comes from
tools/native_chat_avr.S and no longer requires joust_chat.c in the native
compile. The frontend and prediction reference objects also leave the
build; the offline glyph lookup now uses the existing assembly routine.
Program 60538 (902 free), 62 RAM tiles, 177 stack bytes available
and 176 reserved. The sample-enabled build still compiles joust_net.c,
joust_audio.c, and joust_native.c. See
docs/iteration_298_assembly_kernel.md and
default/native/iteration298-verification.json.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 168.
Nothing published. Next compatibility build: 169.

## Previous local build 167; published build 147

The private kernel startup, video initialization, and live UART helpers
now link from kernel/joustStartup.S. The native profiles no longer compile
uzeboxCore.c. The 25 startup I/O register/value pairs and watchdog sequence
match build 166 byte for byte. The render globals and UART RX tail retain
their addresses. Other UART storage moved within BSS. Program 60538
(902 free), 62 RAM tiles, 177 stack bytes available and 176 reserved.
The remaining compiled private-kernel C is uzeboxVideoEngine.c. Its final
ELF contributions are the three palette tables and VideoModeVsync (a RET).
See docs/iteration_297_kernel_startup.md and
default/native/iteration297-verification.json.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 167.
Nothing published. Next compatibility build: 168.

## Previous local build 166; published build 147

The sprite descriptor lookup and its 20 four-byte flash records now link
from tools/native_sprite_descriptor_avr.S. The native build no longer
compiles uzebox/joust_uzebox_assets.c. Removing the portable-only input
and score C units also reproduces the tested ROM byte for byte.
All 256 IDs match build 165,
including invalid IDs. The slowest lookup measured 54 cycles in CUEX,
down from 62 using the same call fixture. Program 60522 (918 free);
62 RAM tiles, 177 stack bytes available and 176 reserved.
See docs/iteration_296_sprite_descriptor.md and
default/native/iteration296-verification.json.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 166.
Nothing published. Next compatibility build: 167.

## Previous local build 165; published build 147

The game tables formerly compiled from src/tables.c now live in
tools/native_game_tables_avr.S. The native scaffolding reads its background,
spawn and wave tables directly from assembly. The portable C table definitions
remain as the independent oracle. The single padded ROM differs from build
164 only in the Room compatibility byte and header CRC. Both offline HEX
profiles reproduce build 164 byte for byte. The program uses 60548 bytes,
with 892 free, 62 RAM tiles, 177 stack bytes available and 176 reserved.
The sample-enabled ROM now compiles no C units from src/. Other native game
and private kernel C remains. See docs/iteration_295_game_tables.md and
default/native/iteration295-verification.json.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 165.
Nothing published. Next compatibility build: 166.

## Previous local build 164; published build 147

The sample-enabled native ROM no longer compiles `src/platform_stub.c`.
Assembly schedules, silences and mutes voices, using the original flash
tables. The no-sample development profile and portable test builds still
have the C reference. Sample and synth fallback share the native scheduler.
Program 60548 (892 free), 62 RAM tiles, 177 stack bytes available and 176
reserved. See docs/iteration_294_sound_control.md and
default/native/iteration294-verification.json.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 164.
Nothing published. Next compatibility build: 165.

## Previous local build 163; published build 147

Native RAM, scenery and Pterry tables, the background visitor, and the
score workspace alias now come from assembly. Native no longer compiles
src/ram.c, src/pterry.c, or src/view_tilesprites.c. The private linker keeps
game RAM at the end of BSS so chat stays at its prior address. Program
61046 (394 free), 62 RAM tiles, 177 stack bytes available and 176 reserved.
See docs/iteration_293_native_data.md and default/native/iteration293-verification.json.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 163.
Nothing published. Next compatibility build: 164.

## Previous local build 162; published build 147

Spawn platform display-list updates now link from native_bird_birth_avr.S.
The prior C is in docs/reference/spawn_shadow_build161.c.txt. The C packed
reader also drops out of the ROM. The test-side RAM decoder uses the
JoustNativePackedRamBytes ELF marker for new builds. A five-file allowlist
replaces the native src/*.c compile glob and reproduces the same ROM.
Program 61056 (384 free),
62 RAM tiles, 177 stack bytes available and 176 reserved.
See docs/iteration_292_spawn_shadow.md and default/native/iteration292-verification.json.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 162.
Nothing published. Next compatibility build: 163.

## Previous local build 161; published build 147

Five core C routines now link from native_frame_avr.S or native_math_avr.S:
carry get/set, display-list initialization/commit, and the native sprite
stub. Prior behavior is archived in docs/reference/core_glue_build160.c.txt.
Program 61260 (180 bytes free), 62 RAM tiles, 177 stack bytes with 176 reserved.
See docs/iteration_291_core_glue.md and default/native/iteration291-verification.json.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 161.
Nothing published. Next compatibility build: 162.

## Previous local build 160; published build 147

Local SD score load/save wrappers now ship as standalone assembly in
tools/native_sd_scores_avr.S. The old C file is retained only as a reference
in docs/reference/sd_score_wrappers_build159.c.txt. The sector data format,
tile-stack transfer, audio/display restoration and failure semantics are
unchanged. Program 61266 (174 free), 62 RAM tiles, 177 stack bytes available
and 176 reserved. Notes: docs/iteration_290_score_wrappers.md. Evidence:
default/native/iteration290-verification.json and iteration290-build160/.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 160.
Nothing published. Next compatibility build: 161.

## Previous local build 159; published build 147

The draw pass reuses the planner's flash masks. Worst replay-gate fixture
drops 128 to 101 cycles; sampled battle composition drops 114522 to 114212.
The 65-line estimate, live guards and tested sprite counts are unchanged.
Program 61290 (150 free), 62 RAM tiles, 177 stack bytes available and 176
reserved. Notes: docs/iteration_289_replay_masks.md. Evidence:
default/native/iteration289-verification.json and iteration289-build159/.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 159.
Nothing published. Next compatibility build: 160.

## Previous local build 158; published build 147

Sprite admission keeps the rollback delta base in Y for the command walk
instead of saving X and Z for each fresh cell. Worst planner fixture drops
2978 to 2522 cycles and maximum battle preparation drops 99184 to 97899.
The 65-line estimate, live guards, and tested sprite counts are unchanged.
Program 61292 (148 free), 62 RAM tiles, 177 stack bytes available and 176
reserved. Notes: docs/iteration_288_delta_cursor.md. Evidence:
default/native/iteration288-verification.json and iteration288-build158/.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 158.
Nothing published. Next compatibility build: 159.

## Previous local build 157; published build 147

Sprite admission and rollback use one eight-byte flash bit-mask table instead
of three shift loops. Worst planner fixture drops 3530 to 2978 cycles; battle
preparation drops 101278 to 99184. The 65-line estimate, live guards, and
tested sprite counts remain unchanged. Program 61312 (128 free), 62 RAM tiles,
177 stack bytes available and 176 reserved. Notes:
docs/iteration_287_planner_masks.md. Evidence:
default/native/iteration287-verification.json and iteration287-build157/.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 157.
Nothing published. Next compatibility build: 158.

## Previous local build 156; published build 147

The direct planner allows 65 estimated compositor lines (previously 62).
Live time checks, tile limits, rollback and player priority are unchanged.
Crowded respawn draws 3514 bird appearances versus 3244; the ten-bird case
draws all ten in 393 of 397 views versus 336. The tightest measured battle
frame completes at least 10122 cycles before visible output. The standard
suite and extended battle/respawn tests cover 21820 fields on both audio paths.
Hardware has not been tested; heavy scenes still defer objects.
Program 61312 (128 free), 62 RAM tiles, 177 stack bytes available and 176
reserved. Notes: docs/iteration_286_sprite_headroom.md. Evidence:
default/native/iteration286-verification.json and iteration286-build156/.
Latest single padded ROM: default/JOUST78.UZE. Both peers need build 156.
Nothing published. Next compatibility build: 157.

## Previous local build 155; published build 147

The direct object planner keeps trying later sprites after a candidate exceeds
the estimated drawing budget, rolling back only that candidate. It allows
62 estimated lines instead of 55, with live preparation and compositor
window checks, tile/command limits, and player priority unchanged. Crowded
respawn appearances rise 2692 to 3244; the ten-bird scene draws all ten in
336 of 397 views versus 77. Heavier scenes can still defer objects.
12,220 video fields pass with at least 15,075 cycles of measured lead before
visible output across sampled and synthesized tests. No hardware timing proof.
Program 61312 (128 free), 62 RAM tiles, 177 bytes available with 176 reserved.
Notes: docs/iteration_285_sprite_admission.md.
Evidence: default/native/iteration285-verification.json and iteration285-build155/.
Latest single padded ROM: default/JOUST78.UZE. Both online peers need build 155.
Nothing published. Next compatibility build: 156.

## Previous local build 154; published build 147

Build 154 removes the redundant r17 save from JoustSpriteCoverage. Full x now
survives in r22 through JoustPartitionCoverage, which masks low 3 bits internally
and still preserves r22/r23. The wrapper clips x>=248 via x>>3==31, retaining
screen/HUD behavior. A clr/lsl/rol/add/adc sequence replaces the two-times-index
multiply, maintaining full 16-bit offsets without r1 cleanup. No saved registers
are needed in the wrapper. One active stack byte and eight cycles saved per
full coverage call. The partition leaf alone adds one cycle for masking.
107456 old/current coverage cases match independent source-row C, including all
65536 xy pairs and 131 tiles x 64 alignments x 5 flip values; max 143 -> 135 cycles,
exact aggregate saving 107456*8. Partition 121600 cases pass, max 48 -> 49;
append/admission 130217 cases pass, max 1755 -> 1723. Source/palette/graphics,
production C, normal/tint kernel assembly, admission constants 12/20 unchanged.
Bird counts 493/2692 stay identical. Full-suite prep/comp 75295/96602 -> 75063/96373;
spawn prep 34029 -> 33502, respawn 43977 -> 43754. Zero room stops/physical overruns.
Program 61326 (114 free), game RAM 972/fixed 1935, 62 tiles, stack 177 available/
176 required; whole-suite peak 145/untouched 32 stays unchanged with explicit
16-byte guard. Coverage uses one less stack byte locally, not an extra global
reserve reduction. Full video, both sound backends/no-SPI, replay, Room, attract
and offline results are recorded in iteration-284 evidence. No shared kernel,
firmware or service changes. Original Beginner eggs never hatch.
Notes: docs/iteration_284_coverage_handoff.md. Evidence:
default/native/iteration284-verification.json and immutable
default/native/iteration284-build154/. Next compatibility build is 155.
ROM default/JOUST78.UZE SHA-256
d460f537408887058c2752b5f64f1160498a01be61973af2c951dbba940d2a6b.
Distribute only padded UZE with dependency= embedded payload; both peers need 154.
Nothing published; public remains 147. Continue cycle optimization and bounded
C elimination with compact flash graphics. SPI RAM stays optional.

## Previous local build 153; published build 147

Build 153 replaces alignment-mask shift loops in the normal cell and partition
coverage helpers with one 16-byte JoustLeftMasks flash table. dx 0..7 indexes
255>>dx; offset 8 selects 255<<dx. Normal flip r10 is already normalized to bit 0;
partition keeps any-nonzero flip semantics. No page alignment/padding, RAM copy,
new saved registers or stack. Source/blending/classification otherwise identical.
Code shrinks 24 bytes (normal 14, partition 10) minus 16 table = 8 total flash saved.
At dx 0, setup costs 3/5 extra cycles (normal/coverage); larger offsets improve.
Normal max 3185 -> 3175; aggregate 50171432 -> 49682872 in 40960 cases. Partition
max 73 -> 48; aggregate 7122720 -> 5836800 in 121600 cases, including flip 0/1/2/128/255.
Append/admission fixture rerun: 130217 cases, max 1855 -> 1755, exact command/work/
callback behavior unchanged. Admission constants remain 12/20. Bird counts remain
493/2692 broad/crowded respawn, zero room stops/physical overruns. Full-suite
preparation/composition maxima 75659/97488 -> 75295/96602. Spawn/respawn composition
74015/85074 -> 73486/84471. Tint, graphics, production C and gameplay unchanged.
Program 61336 (104 free), game RAM 972/fixed 1935, 62 tiles, stack 177 available/
176 required; peak 145/untouched 32 with explicit guard 16. Full video, both sound
backends/no-SPI, replay, Room, attract and offline results recorded in
iteration-283 evidence. No shared kernel, firmware or service changes.
Notes: docs/iteration_283_shared_alignment_masks.md. Evidence:
default/native/iteration283-verification.json and immutable
default/native/iteration283-build153/. Next compatibility build is 154.
ROM default/JOUST78.UZE SHA-256
a4b9000a48e7f9c75ded8e4865ac5007db83bf5ae4fade26daae165bf9545d47.
Distribute only padded UZE with dependency= embedded payload; both peers need 153.
Nothing published; public remains 147. Preserve Beginner no-hatching, 62 tiles/
176 reserve and optional SPI RAM. Continue cycle optimization with compact
flash graphics; the user rejected expensive baked color variants.

## Previous local build 152; published build 147

Build 152 optimizes the normal compressed-row assembly sprite blitter. After
rejecting fully transparent bytes and handling a transparent low nibble, a
high nibble below 15 is equivalent to unsigned packed byte below 240. Replace
mov/andi/cpi/brne with cpi/brlo. Each affected blend saves 2 cycles; fully
transparent/low-transparent paths remain unchanged. Six macro expansions save
24 flash bytes with no SRAM, stack or register-save changes. Palette blending,
transparency, flip/alias order and scenery priority are unchanged. Tint helper,
production C, admission constants and graphics remain byte-identical to 151.
Exhaustive 65536 byte-pair checks pass against independent palette C and old ASM;
40960 normal cells pass against per-pixel C with identical old/new fixtures.
Normal-cell max 3233 -> 3185 cycles; total 50822312 -> 50171432. Full-suite maxima
75985/98061 -> 75659/97488 preparation/composition. Spawn/respawn composition
74454/85469 -> 74015/85074 with identical admitted bird counts 493/2692.
Program 61344 (96 free), game RAM 972/fixed 1935, 62 tiles, stack 177 available/
176 required; peak 145/untouched 32 under explicit guard 16. Full video, both
sound backends/no-SPI, replay, Room, attract and offline results are recorded
in iteration-282 evidence. Append/admission unit evidence is inherited from
hash-verified build 151 (original build 150 fixture), with sources unchanged.
Notes: docs/iteration_282_normal_blend_cycles.md. Evidence:
default/native/iteration282-verification.json and immutable
default/native/iteration282-build152/. Next compatibility build is 153.
ROM default/JOUST78.UZE SHA-256
18018a3d9458023441c116acd2a3ecfa7c441e83d351a1f39ec78d0e5f3ee414.
Only distribute the padded UZE with dependency= embedded payload; both peers
need 152. Nothing published; public remains 147. Preserve Beginner no-hatching,
62 tiles/176 reserve and optional SPI RAM. The user wants continued cycle
optimization with compact flash graphics, rather than baked color variants.

## Previous local build 151; published build 147

Build 151 speeds up the existing assembly tint loop without baked color copies
or SPI dependency. r27 walks the four packed source bytes forward/backward per
row after X finishes resolving slots. r26 still caches both source nibbles.
The caller-clobbered dy register r18 caches uniform-tint mode in bit7; dy is
0..7 and row selection masks out the mode before choosing a destination row.
Palette blending, transparency, scenery clipping and pixel/alias order remain.
Same nine saved registers, no new SRAM/stack. Production C and graphics unchanged.
Normal/clipped max call 4658/4722 -> 4541/4543 cycles (~2.5%/~3.8%); total AVR
fixture cycles also decrease. All 61440 timed pixel cases pass, with margins
1429/2737. Admission taxes remain 12/20, so bird appearance counts are unchanged:
spawn 493, crowded respawn 2692. Heavy scenes still defer birds; zero room-guard
stops/physical overruns. Spawn/respawn compositor maxima 74454/85469, previously
74581/86035. Full-suite maxima remain 75985 preparation/98061 composition.
Program 61368 (72 free), game RAM 972/fixed 1935, 62 tiles, stack 177 available/
176 required; peak 145/untouched 32 with explicit guard 16. Full video, both sound
backends/no-SPI, gameplay replay, Room, attract and offline checks are recorded
in iteration-281 evidence. The unchanged 130217-case append fixture is inherited
from fully hash-verified build 150; production C/ASM and fixture sources match.
Notes: docs/iteration_281_tint_loop_cycles.md. Evidence:
default/native/iteration281-verification.json and immutable
default/native/iteration281-build151/. Next compatibility build is 152.
Local ROM default/JOUST78.UZE SHA-256
c460060689a0b09ba457dc4d184a6b5f7a383da065c10e3b53fa0b21debf1bea.
Only distribute the padded UZE with dependency= embedded payload. Both peers
need 151. Nothing published; public remains 147. Preserve Beginner no-hatching.
The user rejected baked color variants as too expensive; continue optimizing
cycles while keeping graphics in flash. SPI RAM stays optional.

## Previous local build 150; published build 147

Build 150 caches one packed source byte in r26 for each two-pixel pair in
JoustTintCell. Even pixels read flash and normalize flipped nibbles; each pixel
exchanges the cached nibbles, including transparent/missing-destination skips.
X is unused during the pixel walk after resolving destination row pointers.
No extra pushes, SRAM or stack; destination alias ordering is unchanged.
Measured maximum cell call falls 4850/4914 to 4658/4722 cycles (normal/clipped),
about 4%. Tint/underlay admission charges fall 16/24 to 12/20; all 61440 timed
pixel cases retain >=1250/2558 cycles of model margin. Original C tint oracle
is unchanged; prior C admission reference is retained under docs/reference/.
130217 command/admission cases pass. Broad spawn appearances 415 -> 493 in
147 views (~19%), budget stops 115 -> 67; crowded respawn 2557 -> 2692 in
397 views (~5%). Room-guard stops and physical overruns remain zero, but
crowded scenes still defer birds. More feet are admitted in the capture:
6 exposed pixels, 32 correctly occluded, all source pixels match.
Program 61358 (82 free), game RAM 972/fixed 1935, 62 tiles, stack available/
required 177/176. Runtime guard remains explicit 16; measured peak 145,
untouched 32. Full video, both sound backends/no-SPI, gameplay replay, Room,
attract and offline checks are recorded in the iteration-280 evidence.
No gameplay/Beginner egg rule/shared firmware/shared kernel changes.
Notes: docs/iteration_280_packed_source_cache.md. Evidence:
default/native/iteration280-verification.json and immutable
default/native/iteration280-build150/. Next compatibility build is 151.
Local ROM default/JOUST78.UZE SHA-256
a4eaa5a9e7a4ac4e290c340673f28c05af02e9f8ad2ee310b6800e630fc664dd.
Only distribute the single padded UZE, with dependency= embedded payload.
Both online peers need build 150. Nothing published; public remains 147.

## Previous local build 149; published build 147

Local build 149 reduces respawn-related bird omission. JoustTintCell resolves
left/right destination row pointers once per row and reuses existing registers.
Zero pointers mark missing slots (valid tile storage starts at SRAM >=0x100).
The slot array is foreground-owned and read-only during the cell call; no
callbacks/ISR write it. Destination aliases retain y/x pixel order. T holds
nibble parity within a pixel; ISR SREG save/restore preserves it. No new SRAM,
stack bytes or register saves. Existing spawn-feet scenery priority and flashing
colors remain. Admission charges 16 work units for uniform tint and 24 for
underlay/clipped feet, down from 32/40. The physical frame/blanking guard and
planning deadlines are unchanged. Per-cell measured margin is >=1968 cycles
in 61440 checks; candidate work/commands pass 130217 cases.
Focused crowded respawn draws 2557 bird appearances versus 2082 in build 148
(~23% more); broader spawn stress draws 415 versus 359 (~16% more). Both still
have budget stops, so flicker is reduced, not eliminated. Instrumented writes
confirm these are estimated compositor-budget rejections, not the preparation
room guard; actual video overruns remain zero. See new `respawn` video case.
Program 61350 (90 free), game RAM 972/fixed 1935, 62 tiles, available/required
stack 177/176; peak 145 and untouched 32 with explicit guard 16. All 11120 video
fields, 384 full-state/carry AVR replay updates, paired networking, attract,
sampled/fallback/no-SPI audio and offline builds pass. No gameplay or Beginner
egg behavior changed, and no shared kernel/firmware changes. Production changes
are bounded assembly optimization, admission constants and build ID; no compiled
C implementation was added. Next development compatibility build is 150.
Notes: `docs/iteration_279_faster_respawn.md`. Evidence:
`default/native/iteration279-verification.json`, immutable
`default/native/iteration279-build149/`. Local ROM `default/JOUST78.UZE` SHA-256
822dce07279652c1070d346336afb53269a324f2d4ed727118b0eda52c3e49f4.
Only the padded UZE is needed, with all assets/data embedded via dependency=.
Both peers need build 149. Nothing published; public build remains 147.

Local build 148 fixes feet showing through respawn platforms. Only the three
spawn-feet tiles in the rider/egg bank get scenery priority, retaining their
normal or flashing tint. Generated tile classification is alias-checked. The
special renderer accepts color bit 7 as an occlusion flag while low bits select
the existing ink. Feet use the special path even without a tint, and admission
charges 40 work units rather than 32 for their clipped rendering. Its private
register marker is masked out before publishing tile commands. No new SRAM or
stack pushes. Private Joust compositor assembly changes only; no shared kernel
or firmware changes and no compiled production C implementation added.
Program 61322 (118 free), game RAM 972, fixed SRAM 1935, 62 tiles, stack available
177 with minimum reserve 176. Peak measured 145, untouched 32, guard 16.
Baseline 147 reproduces 20 covered-foot pixel errors; 148 has zero, preserving
2 visible feet pixels in that capture. Tests include 61440 tint/priority cases,
130217 append/admission cases, 65575 dispatcher cases, 384 unchanged gameplay
AVR updates, 9520 video fields (both sound backends include the pad scene),
paired play, attract, explicit no-SPI sound and an offline build. Original
Beginner no-hatching behavior remains unchanged. Both network peers require
148. Evidence: `default/native/iteration278-verification.json`, immutable
`default/native/iteration278-build148/`; notes: `docs/iteration_278_respawn_feet.md`.
ROM: `default/JOUST78.UZE`, SHA-256
38e43e448bf34e5be9b4ac41728a44bbf3d04e7d31d2ff9c71beb7f6438b9242.
Only the single padded UZE is needed; assets/data remain embedded via dependency=.
Build 148 has NOT been published. Public build remains 147 below.

Build 147 was published November 5, 2026 at the user's explicit request.
Public ROM: https://uzenet.us/api/roms/22/download . Release/source/checksums:
https://uzenet.us/downloads/joust-v1-development-build147/ . The public catalog
download and all seven release artifacts were downloaded anonymously and matched
local SHA-256 checksums. `default/native/publish147/publication.json` records
verification, and that directory retains the exact release files. All 19 earlier
releases, including 142 and 106, remain in the catalog; all 20 stored ROMs were
hash verified. Only Joust ROM catalog and release files changed. No shared
firmware/kernel, browser deployment or service restart. Both network peers must
use build 147. Distribute only the padded JOUST78.UZE with embedded assets/data.
The iteration-277 archive and public source bundle preserve pre-publication
source/test state; their published=false / public-build-142 notes are historical.
This publication record is authoritative. Future local development is authorized;
publishing another build requires another user request.

Build 142 was published November 4, 2026 at the user's explicit request.
Public ROM: https://uzenet.us/api/roms/22/download . Release page/source:
https://uzenet.us/downloads/joust-v1-development-build142/ . The public ROM
and every release artifact were downloaded anonymously and matched against
local SHA-256 checksums. Local publication evidence and staging files are in
`default/native/publish142/`; `publication.json` records the public verification.
The published ROM is retained in `default/native/publish142/`. The newer local
ROM is `default/JOUST78.UZE` (build 171), not yet published; publish147 retains the public ROM.
All 18 prior releases, including build 106, are retained. Only the Joust catalog
and release files changed; no shared firmware/kernel, browser deployment or
service restart. Both online players must update to matching builds.

Iteration-272 test evidence and its archived source snapshot remain immutable;
their published=false / public-build-106 text records the pre-publication state.
The later publication record above is authoritative for release status. Future
local development remains authorized; another publication requires a request.

Build 147 fits 62 RAM tiles by dropping four obsolete Atari display objects,
16 bytes total at 0x1c30..33, 0x1c82..89, and 0x1f5c..5f. These objects had only
initialization writes in the native game; native scenery comes from flash.
No live timer/flag widths change. The background initializer now copies 29 rows;
its count comes from the generated include. Game RAM is 972, fixed SRAM 1935,
stack available 177 with minimum reserve 176. Measured peak 145, untouched 32;
all emulator tests explicitly use guard 16. Program is 61272 (168 free).
Old map is preserved as native146_ram_layout.h; Python revision=146 selects it.
Current flag/HUD/wave offsets are 940/878/971. Room carries 975 bytes, padded to
976 (61 chunks); both online peers require build 147. All 384 AVR replay updates,
1024 initializer comparisons, 972 map addresses, 66 rejected-address fixtures,
26704 join transfer cases and 9220 video fields pass. Both sound backends cover
all 62 sprite slots; sound works without SPI RAM. No shared/private kernel or
firmware implementations changed. Nothing published. See
`docs/iteration_277_62_ram_tiles.md`, `default/native/iteration277-verification.json`
and immutable `default/native/iteration277-build147/`. Distribute only the
padded default/JOUST78.UZE, including all asset/data payload via dependency=.

Build 146 packs ten footstep animation indices into bits 5..7 of existing
flag slots 15..24, saving ten SRAM bytes. Index storage retains skid frame 4
and callback-visible 5/6. Timers remain full width. Game RAM is 988, fixed SRAM
1951, available stack 193 with required reserve 176; measured peak 145 and 48
untouched. See `docs/iteration_276_packed_footstep_indices.md`. Do not use slots
10..14 for the new indices: legacy extended skid writes can touch those bytes.
Index+10 still aliases timer[0]; the egg clear explicitly handles that sentinel.
Codes 175..184 and assembly marker 0x4005 identify the new field. The packed
prediction loader now resolves/decode fields correctly; 10240 cases pass and
an archived build-145 counterexample demonstrates the former failure. Its C
reference is `docs/reference/prediction_load.c.txt`. Current video fixture
helpers support wave fields and full three-bit foot indices.
The Makefile now uses packrom dependency= directly. Distribute ONLY the padded
`default/JOUST78.UZE`; audio/data/score sectors are embedded. JOUST-DATA.bin and
generated properties are build intermediates. Final packaging is byte-identical
to the former manual append layout for the same HEX. All 100 unit dumps (one
expected old-loader failure), gameplay replay, paired play, video and no-SPI
sound pass. Shared/private kernel implementations and firmware are unchanged.
Nothing was published. Room payload is 991 bytes, wire 992 with one zero padding
byte, 62 chunks. Both online players need compatibility build 146.

Build 145 packs eight wave/result flags into one byte, saving seven SRAM bytes.
Game RAM is 998; fixed SRAM is 1961. Tiles remain 61 and stack reserve 176;
available stack is now 183, measured peak 145, minimum untouched 38. Explicit
assembly bit accessors preserve neighboring flags. Codes 0..7 extend the encoded
access API; object field encodings remain unchanged. See
`docs/iteration_275_packed_wave_flags.md`. All timers retain their widths.
The raw Room state is 1001 bytes; wire size rounds to 1008 (63 chunks). Upload
emits seven zero padding bytes and download ignores them, allocating no padding
in SRAM. Commit uses JOUST_ROOM_STATE_BYTES. Do not restore the old exact-fill
assertion or index extra frame bytes into adjacent memory. Compatibility is 145.
WaitVsync follows native_net_accessors in the link list to retain short flag calls.
All 50 unit dumps, 384 native replay updates and 9220 video fields pass, along
with paired play and no-SPI audio. No shared/private kernel or firmware source
changed; nothing was published. Footstep packing remains a separate future step.

Build 144 compacts the sprite planner rollback list from 25 to 15 stack bytes
(count, twelve low cell bytes, and a two-byte high-bit shift register). It also
delays r16/r17 saves until after the deep visitor. Current measured peak is 145
bytes, down from 150, with 31 untouched; reserve stays 176 and tiles stay 61.
The new peak is a vertical-blank ReadControllers interrupt over sprite rendering.
See `docs/iteration_274_compact_rollback_stack.md`. All 65536 planner transactions,
5520 exhaustive cell/slot recorder cases, 384 AVR replay updates, paired play and
9220 video fields pass. The change costs 22 flash bytes and 430 observed maximum
preparation cycles; composition maximum is unchanged. Shared/private kernel and
firmware implementations are unchanged. No publication in this continuation.

Build 143 fits 61 RAM tiles, as requested, by removing exactly 32 unused
native RAM bytes. The 176-byte stack reserve and all live timer/flag widths
remain intact. See `docs/iteration_273_61_ram_tiles.md`. Game RAM is now
1005 bytes; fixed SRAM is 1968. Do not remove input aliases 0x 5a/0x 5b:
enemy spawn slots 8/9 read them through P0CurrentFire+slot. Obsolete native
Atari sound shadows are removed, while active voice and fallback audio state
remain. Full retained-RAM parity passes 384 AVR updates, all 1005 map addresses
and 32 rejected-address traps pass, and both audio backends cover all 61 sprite
tiles against source pixels. The maxpool fixture now includes a third bird to
ensure the 61st cell contains sprites. The previous native map is archived as
`include/joust7800_native142_ram_layout.h`; Python selects it with revision=142.
No shared kernel or firmware changes. No publishing in this continuation.

Build 142 moves UpdateDLWithBackgroundSprites into
`tools/native_background_init_avr.S`, with original native C retained in
`docs/reference/native_background_init.c.txt`. See
`docs/iteration_272_background_init_assembly.md`. The routine links at 82 versus
166 C bytes, saving 84 overall. Its 198-byte scatter table replaces six 33-byte
C tables. The bird/rider palette tables remain shared; the generic packed writer
still links for other callers. No SRAM, local stack or callee-saved saves added.

`tools/native_background_init_codegen.py` derives the scatter table from original
C tables and the native map, rejecting any four-byte span outside one mapped
region. Rows keep their order; distinct palette spans copy directly, then count
and dirty become 255/0. There are no callbacks or interrupt masks. Retain this
source before palette/WaitVsync in the linker list: otherwise the flag calls grow.
Final WaitVsync remains 30 bytes, and UART reader calls stay short. C fallbacks
remain for portable rendering and unpacked native fixtures.

All 1024 comparisons pass: four RAM pattern families exercise every initial byte
value at every position, all carry-byte values, full physical RAM and both guards,
and r1. The C oracle uses original tables and the production generic writer and
checked translator. All four ELF/HEX/SRAM fixtures are archived and independently
audited. Worst fixture cost is 1208 versus 68006 C cycles in each batch. These
are initializer measurements, not frame timings. The finalizer independently
reconstructs all 198 scatter bytes from the build-141 ROM's original linked tables
and archived RAM map, checks both shared palettes, and validates every fixture's
complete final guarded memory. Private/shared kernel and firmware are unchanged.

Build 141 moves JoustWritePackedRam from compiled C into
`tools/native_packed_ram_writer_avr.S`. See
`docs/iteration_271_packed_ram_writer_assembly.md`. The routine links at 86
versus 106 C bytes; changed call distances cost ten bytes, for ten saved overall.
It subtracts successive interval bases in place, preserving full unsigned word
comparisons. Packed writes tail-call the existing encoded writer. Direct writes
restore the original address, save only r22 across the unchanged checked
translator, then store. No callee-saved registers, interrupt masking or SRAM added.
JoustReadPackedRam remains compiled C, specialized by LTO to 32 bytes; do not
replace it with a larger generic reader without checking the resulting cost.

All 393216 comparisons pass: every 16-bit logical address and every flag/value
pair for all five packed fields, with rotating slots covering all 80 addresses.
The test translator defines unmapped addresses safely and records exact original
address forwarding while clobbering caller registers. Entire physical game RAM,
guards, callback count/address and r1 are checked per case. All 48 ELF/HEX/SRAM
fixtures are archived and independently audited. Packed worst fixture calls by
field are 44/52/58/70/75 vs 47/58/65/78/84 C cycles; synthetic translator maximum
is 296 vs 300. These are fixture costs, not full-frame timings. Every batch maximum
improves. Private/shared kernel and firmware sources remain unchanged.

Build-140 ram.c was absent from its source snapshot. The normalized original is
retained as `docs/reference/packed_ram_build140.c.txt`; the finalizer reconstructs
and verifies the complete build-140 source-provenance digest with that file and
the archived build script. It also verifies current provenance. This proves the
writer guard is the only semantic source change to ram.c. Current evidence is
self-contained for current tests; older test reports remain in their historical
archives, whose full manifests are reverified. No old units are relabeled current.

Build 140 moves UartReadChar into `tools/native_uart_rx_avr.S`; original C is
`docs/reference/uart_rx_reader.c.txt`. See `docs/iteration_270_uart_rx_assembly.md`.
It links at 38 versus 46 C bytes, saving eight bytes overall. The private C source
checks the 32-byte ring and excludes its implementation in native AVR builds.
The single-function assembly object uses .text and is first in the source list
so it stays near Pump/Stop; both calls remain RCALL. Do not move it behind the C
text or into a later .text.* section without checking call sizes and costs.

The RX tail is foreground-owned: initialization/cursor helpers and the reader
are foreground operations. The active audio UART ISR only writes RX buffer/head,
never tail. The generated `joust_audio_uart.inc` is archived and checked for that
contract. The reader therefore captures tail once instead of three volatile C
loads. It reads head first, retains the original empty snapshot behavior, reads
the byte before publishing tail+1 modulo 32, and returns unsigned byte or -1.
After the byte read, subtracting lo8(buffer-1) from the pointer low byte recovers
tail+1 even across a pointer-page carry. No interrupt masking, callbacks, local
stack or callee-saved registers are introduced. Keep the foreground operation
non-reentrant; a future ISR that writes tail would invalidate this optimization.

All 98304 comparisons pass across 90112 setups: every raw head/valid-tail pair,
every valid tail/returned-byte pair, two consecutive reads across all canonical
ring pairs, and every canonical head/tail pair at 64 timer-interrupt delays.
A real Timer1 ISR enqueues one byte and publishes head while the reader runs;
it never touches tail. Arrivals before/after the empty snapshot and after return
are covered, with final state compared only after that interrupt completes.
The fixture buffer starts at page offset F0 and crosses a page. Whole guarded
ring, full game canary after each setup, 16-bit result and r1 match retained C.
All 11 ELF/HEX/SRAM fixtures are archived and audited. The native map is explicit
and asserted at 1037 bytes. Data-path fixture cost is 36 vs 40 C cycles; with
producer interrupt, maxima are 106 vs 110. Every batch maximum improves. These
are fixture measurements, not full-frame timings. The empty path is unchanged.
Private core differs from build 139 only by the reader compile guard/ABI check;
private engine/video mode and all shared firmware/kernel files are unchanged.
Final runtime and unit output directories/logs use the `140-final` suffix.

Build 139 moves private-kernel SetPalette and SetPaletteColor into
`tools/native_palette_avr.S`. Original C is retained under
`docs/reference/kernel_palette.c.txt`; native AVR excludes it. See
`docs/iteration_269_kernel_palette_assembly.md`. They link at 38 and 26 bytes,
replacing 50 and 38 C bytes. Total program saving: 24. Both are stack-free leaves.
The existing 226-byte PaletteEncodingTable is unchanged and now exported for
assembly. Only palette bytes 0..225 may be written: bytes 226..255 contain game
state. The native linker requires palette page alignment, and the C source checks
extended mode, MAX_PALETTE_COLORS==15 and table size 226 at compile time.
SetPalette writes every entry, using the table's low nibble to read flash if it
is below numColors, otherwise zero. SetPaletteColor changes only matching entries;
indices >=16 leave all bytes untouched. Preserve unsigned byte inputs and 16-bit
flash-address wrap. Build source order puts palette assembly before WaitVsync so
both flag calls in the unchanged 30-byte WaitVsync still relax to RCALL.

All 204800 comparisons pass: 8192 fill-then-color sequences, every index/color
pair, every numColors byte with 256 source patterns, and every flash pointer low
byte/count pair at FF00..FFFF (including wrap into low flash). Each used source
position sees all byte values. Tests compare the entire palette page, a 256-byte
prefix guard, all 1037 game bytes and guards, and r1. The finalizer independently
checks untouched palette prefix/tail and full game canaries in all 25 fixture
ELF/HEX/SRAM dumps. The native packed map is explicit and asserted. Worst fixture
fill is 4550 vs 5680 C cycles; color is 2525 vs 3701; combined is 7091 vs 9394.
Every batch maximum improves; these are fixture costs, not frame measurements.
A pre-conversion private video source snapshot is archived as
`baseline138-video-mode.c.txt`. The finalizer proves only the compile guards and
ABI check were added around its two final setters. Private core/engine and all
shared firmware/kernel files remain unchanged. Final runtime directories/logs
use `139-final`; preliminary link-order measurements are not final evidence.

Build 138 moves private-kernel WaitVsync into `tools/native_wait_vsync_avr.S`.
Its original C remains as `docs/reference/kernel_wait_vsync.c.txt` and is excluded
from native AVR production. See `docs/iteration_268_kernel_wait_vsync_assembly.md`.
The routine links at 30 versus 44 C bytes; two now-longer Stop calls cost four
bytes, for ten bytes saved overall. It uses two local stack bytes instead of
four. The two flag callbacks and their ordering are unchanged. Zero and negative
signed int counts return immediately; positive counts consume any already-set
flag and clear exactly once per requested frame. Do not add an entry clear.

All 106641 fixture comparisons pass: 8192 mixed cases, all 32768 negative words,
all 65536 byte-count/flag-byte pairs, 144 large-positive boundary/poll cases, and
an explicit zero case. Flag zero in the ready-byte sweep is mapped to 128;
real zero polls are covered by 0..3 busy polls before every ready result. Every
nonzero ready byte is exercised. Large positive counts cover 256,257,511,512,
513,1023,1024,32766,32767 with four polling delays and four ready values.
Callbacks mutate game RAM, clobber caller registers and record an ordering digest;
exact poll/clear counts are also checked independently. All physical RAM and its
guards, callback counters/digest and r1 match retained C. Every batch maximum is
lower. Longest fixture call is 13925996 versus 14057076 C cycles, including 32767
synthetic waits; this is not a real frame/tick duration or a video-rate change.
The native map is explicitly asserted at 1037 bytes. All 23 fixture ELF/HEX/dumps
are archived and audited. A retained build-137 generated engine snapshot proves
that the private engine C differs only by the native compile guard; it is saved
as `baseline137-engine.c.txt` in the build-138 archive. Private uzeboxCore.c and
all shared firmware/kernel files remain unchanged from build 137.

Build 137 moves JoustNet_Start into `tools/native_net_start_avr.S`; original C
is `docs/reference/network_start.c.txt`. See
`docs/iteration_267_network_start_assembly.md`. Startup is 168 bytes versus
172 C bytes, and saves four bytes overall. All 139264 comparisons pass:
every phase/score-flag pair, every VSYNC word and every session-reuse byte,
plus callback mutation, full RAM, guarded state/chat and UART/GPIO checks.
Worst fixture call is 6145 versus 6150 C cycles; every batch maximum improves.
These include synthetic callback work, not whole-frame measurements. Only r16
is saved locally, versus two registers in the previous C startup.

Startup aliases the existing un_cancel.h static byte as JoustNet_SessionReusable;
Stop and Start must keep sharing it. The alias adds no SRAM. Preserve clearing
chat before conditional Stop, UART disable/PA7 release, reset order and the fresh
VSYNC sample before capturing/clearing the reuse byte. um_start gets wrapping
17*VSYNC, tail 13 and hardware 2. Set serial.phase=6 only from the captured reuse
value, after um_start; status and network phase become 1 last. Native startup
inlines the unchanged preview/UART-ring initializers. Only bytes 0..54 of net
are cleared, because preview bytes 55..56 are immediately assigned; the prior
linked C already eliminated those two redundant clears.

The private kernel's uart_rx_tail declaration now has nocommon so its newly
exported symbol stays before kernel alignment with the session byte. Without
that placement it costs an extra alignment byte and loses a tile. No private
kernel implementation or shared kernel/firmware changed. Fixed SRAM stays 2000.

Build 136 moves CreateScorePopupAtObjectLocation into
`tools/native_score_popup_avr.S`; retained C and its original six-byte table are
`docs/reference/score_popup.c.txt`. See
`docs/iteration_266_score_popup_assembly.md`. The leaf routine is 106 bytes,
replacing 156 bytes of C. The six-byte table and 24-byte unsigned division helper
are discarded; LTO shrinks JoustReadPackedRam from 64 to 32 bytes. Total saving:
112 bytes. All 139264 native-map comparisons pass: every coordinate pair, every
score byte crossed with every vertical coordinate, and every busy-slot mask
using both 1 and 255. Full physical RAM, guard bytes and r1 match the retained C.
Worst fixture call is 170 versus 250 C cycles; every batch maximum improves.
Preserve descending free-slot selection, all-busy replacement of slot 11,
Temp5F wraparound, and unsigned coordinate bands. Modulo six uses
floor(x*171/1024)==floor(x/6) for all raw byte values. No stack or SRAM is added.

Build 135 moves UpdateScoreDisplay and its static per-seat formatter from C
into `tools/native_hud_score_digits_avr.S`. Retained C is
`docs/reference/hud_score_digits.c.txt`; see
`docs/iteration_265_hud_score_digits_assembly.md`. The assembly formatter is
112 bytes, replacing a 34-byte wrapper and 126-byte helper. Fewer C call sites
also let LTO shrink JoustReadPackedRam from 96 to 64 bytes. Total saving: 80.
All 466944 comparisons pass: 8192 mixed cases plus every pair of raw score
bytes at all three pair positions for both players, and all PlayerCount bytes.
Callbacks mutate score bytes, Temp5E, PlayerCount and another RAM byte and
clobber caller registers. Both score and life unit checkers explicitly select the native
packed map and assert JO_RAM_BYTES==1037; do not omit that define and silently
select the 1213-byte unpacked fixture layout. The final native reruns pass
466944 score and 139264 life comparisons. Preserve low-nibble reloads after high glyph writes,
leading blanks and fixed terminators 1/12. PlayerCount is read after the first
terminator callback. HUD offsets remain 0/13. Raw nibble inputs are compared at
the character-stream boundary; the packed writer's canonical input domain is
unchanged. Worst fixture call is 3686 versus 3770 C cycles, with lower maxima
in every batch. These are fixture costs, not whole-frame measurements.

Build 134 moves UpdatePlayerLivesDisplayed from compiled C into
`tools/native_hud_lives_avr.S`. Retained behavioral C is
`docs/reference/hud_lives.c.txt`. See `docs/iteration_264_hud_lives_assembly.md`.
The helper is 72 bytes instead of 110; two unused two-byte tables are discarded.
All 139264 comparisons pass, including all life-byte pairs, all DemoMode bytes,
caller clobbers and callback changes to live counters, DemoMode and Temp5E.
Preserve each fresh life read and eight glyph callback boundaries. DemoMode is
checked only on entry. Each subtraction is unsigned, then tests bit 7, retaining
wraparound for unusual raw counts. Seat offsets remain 7/20, icon codes 11/22.
Worst fixture call is 922 versus 1020 C cycles; every batch has a lower maximum.
These are fixture costs, not whole-frame measurements. No SRAM is added.

Build 133 fits 60 RAM tiles without reducing the required 176-byte stack
reserve. Native game state shrinks from 1149 to 1037 bytes. Savings are:
12 HUD bytes (24 canonical glyphs become 12 packed bytes), 74 message bytes
(four ROM IDs plus two captured wave characters replace 80 text bytes),
22 unused Atari palette bytes and four unused native sound cursors.
New HUD writes and player palette functions are assembly; retained C is under
`docs/reference/`. All timer bytes and their sentinel/wrap behavior remain intact.
See `docs/iteration_263_60_ram_tiles.md`.

- ROM: `default/JOUST78.UZE`, 187904 bytes; SHA-256
  `cddfc87cf7e068a9f5e73521c00c72fc8603764c4d2fe2218ee434a108761777`.
- Program: 61294 bytes, up 220; 146 bytes free before appended audio.
- Fixed SRAM: 1951 bytes. Tiles: 61 x 32 = 1952. Available/required stack: 193/176.
  Peak measured stack: 145; 48 untouched. All ROM tests explicitly use guard 16.
- Video: 160x184, 9 cycles/pixel, 1440 active cycles, 1820 cycles/line, 262 lines.
  Keep 60 Hz video and 30 Hz simulation/composition. Do not redesign scanlines.
- Appended audio starts at 61952; four score sectors start at 185856. Both match
  build 145. Keep the single packaged UZE; do not append audio twice.
- `gameinfo.properties` keeps spiram=2 for the web emulator's 128 KB.
- Current evidence: `default/native/iteration276-verification.json` and
  `default/native/iteration276-build146/`. Every archived file is hashed.
- Retain all predecessors, including iteration275-build145, iteration274-build144, iteration273-build143, iteration272-build142, iteration271-build141, iteration270-build140, iteration269-build139, iteration268-build138, iteration267-build137, iteration266-build136, iteration265-build135, iteration264-build134, iteration263-build133, iteration262-build132, iteration261-build131,
  iteration260-build130 and public iteration236-build106/publish106. Valuable
  untracked files are not expendable. Do not publish without a user request.
- Public download: https://uzenet.us/api/roms/22/download . Public page:
  https://uzenet.us/downloads/joust-v1-development-build142/ . Published November 4, 2026.

The active native map is `include/joust7800_native_ram_layout.h`. HUD cache is
at physical offset 894, object flags at 956, and six message-state bytes at
981. Wave flags share the byte at 987. Foot indices share upper bits in object
flag slots 15..24 (physical 971..980). State+carry+frame is 991 bytes; one
wire-only padding byte makes 992 bytes, exactly 62 Room chunks. The 25 packed
object flag bytes have no trailing padding. Player ink bytes originally 0x1a0/0x1a3
are adjacent; the native bird view uses stride one. Portable C keeps its old
full-byte title/HUD/palette representation. Standalone assembly score and life formatting call the 48-byte JoustHudChar assembly writer, which normalizes glyph codes and
preserves the adjacent nibble and Temp5E increment. Its input domain is the
canonical HUD alphabet 0..22. Noncanonical BCD glyph overflow is not a supported
cache input. Packed score-row copying preserves the single-player mask and tag.

Message timers/pending flags remain four full bytes each. Active message IDs
are 0 for blank, otherwise message+1. The two wave characters are captured at
publication, not recomputed when drawing. Preserve the sequential admission
order 3,2,1,0, raw pending values, 0/255 timer underflow and high-bit skip behavior.
The ROM reader preserves original glyph ordering, alphabet remap and callbacks.
Expiry clears the active ID; stale captured wave characters are then invisible.

Python RamLayout reconstructs logical HUD and message bytes. Use revision=145
for the previous native map, revision=144 for the 1005-byte map, revision=142 for the 1037-byte map, revision=132 for that older map, trimmed=False for
build-131 packed RAM, and explicit maps for older archives. Do not decode old
SRAM using the current default. The current native comparison is
`tools/check_foot146_rom_parity.py`. All 96 fixtures and 384 AVR Frame updates
match physical game-state bytes after masking the new index bits, then all ten
decoded indices and carry against build 145. Thus all current physical bits are
checked through the corresponding maps. Portable parity
passes 19200 frames. Build-133 compact baseline evidence covers 141312 HUD writes, 262144
pending/timer pairs, 65536 wave/timer pairs and 768 palette inputs: 469760 total.
Flag/encoded-access tests pass 49920/503552 comparisons, plus 2624 scenery reads.
No compiler test references ship in the final ELF.

All 9220 video fields pass. Both audio backends independently cover slots 0..60
against original source pixels. Worst preparation is 75485 cycles; composition is 97930. Build 141 recorded 74993/97927; build 140 recorded 75003/97936; build 134 recorded 79082/100949.
These are full-suite observations, not isolated routine timings. No sync/overrun/cadence or
image-hold failures. Paired play matches 138 states through 178 steps per seat;
late join, reentry, prediction, names and BACK/QUIT pass with zero UART errors.
Physical hardware is untested. Explicit no-SPI boots with and without BL5 select
synth backend 2 and verify all 19 effects using audio scopes. Normal sample
loading remains backend 1. Audio cursors are decoded with the active RAM map.

The stress fixture no longer writes unused palette bytes. Its exit status is
now checked immediately before reading snapshots, so failed runs cannot consume
stale captures. Preserve this check and emulator SRAM &4095 wrapping. Automatic
full-pool capture selection must remain; the capture must follow a real complete
61-tile composition, and every distinct slot must be checked.

Prior evidence: ScoreRequests 354 bytes; Pump 970; Complete 250; um_write 40;
LocalBegin 42; Begin/End 34/28; FETCH 154; ScoreReplyHead 128; ScoreOpen 46;
observer 186; ScoreValue 88; Name 26; Stalled 56. Workspace/Data share the 46-byte
borrower. Borrower/converter operands relocate with the new RAM/tile addresses;
do not claim their bytes are unchanged. Live automatic TLS remains build-128
historical evidence, not a new build-146 live test. Score submission remains
unverified because CUEX's score-service adapter is absent; UI flag stays zero.

## Linux development tools and required emulator

The user explicitly requires their current CUEX for all development:
https://github.com/weber21w/cuzebox-ex . Build 146 uses commit
`70a80ad5dff491d4dab2b171fa5c2160883f5085`. Check the remote HEAD on a future
continuation and record the tested revision in evidence.

Use the isolated Joust test checkout and executable at
`/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl`. The shared source
checkout `/home/datastream/dev/cuzebox-ex` can be used by other work: its
executable had a different hash before build-120 verification and failed to
connect before gameplay. Do not rebuild that shared executable for Joust tests.
A fresh isolated OpenSSL build reproduced the earlier verified binary hash
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`, and the
unchanged game ROM connected. The isolated build is retained outside `/tmp`.

Build a clean isolated CUEX checkout with `make -j4 FLAG_OPENSSL=1`. If changing
feature flags, run `make clean` first to avoid mixed objects. Its default disables
TLS, which authenticated local Room/Identity tests require. Timer1 clock and GPIO
options stay enabled, including in Joust's headless video fixtures. Record both
source commit and executable SHA, not only a clean Git status. The room harness
handles CUEX's audit linkage without adding the audit module twice.

Persistent tools (outside the old ephemeral `/tmp` locations):

- AVR GCC 7.3.0: `/home/datastream/.local/share/joust-dev/avr/bin`.
- PackROM: `/home/datastream/.local/share/joust-dev/packrom`.
- Isolated CUEX: `/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl`.
- UzeNet source for local test services: `/home/datastream/dev/uzenet-master`.

Build 116 was reproduced byte for byte on Linux with these AVR/PackROM inputs.
System AVR GCC 5.4.0 produces different sizes; do not silently substitute it.
The original `/tmp/joust-toolchain`, `/tmp/joust-cuex` and logs may still exist,
but use the persistent copies for future work. Python test dependencies are
available on this host. Preserve full UzeNet sources for paired tests.

```sh
export PATH=/home/datastream/.local/share/joust-dev/avr/bin:$PATH
export PACKROM_BIN=/home/datastream/.local/share/joust-dev/packrom
export EMULATOR_SOURCE=/home/datastream/.local/share/joust-dev/cuex-70a80ad5-ssl
export EMULATOR_BIN="$EMULATOR_SOURCE/cuzebox"
export UZENET_ROOT=/home/datastream/dev/uzenet-master
avr-gcc --version
make -C default PACKROM="$PACKROM_BIN"
sha256sum default/JOUST78.UZE
```

The next development build is 172; update both `tools/build_native.py` and
`default/Makefile`. Keep displayed version v1 development. Compatibility IDs
are real multiplayer version IDs. Read the FINAL packaged size, not the
intermediate tile-sizing build.

## Score-service verification limitation

Build 123 attempted paired `--scores` verification. Gameplay assertions passed,
but the final database assertion found no scores. Current unmodified CUEX has
only a weak `ue_scores` hook returning zero in
`third_party/uzenet/src/un_endpoint.c`; its adapter provides no override. Opcode
42 therefore returns UE_BAD_REQUEST and no score RPC reaches the sidecar.
Authenticated submission is unverified on this build. Preserve
`score_value123-service-limitation.json`, the archived `scores-attempt.log` and
CUEX source snapshots. The final paired test uses the normal flags below.
Do not repeatedly run `--scores` expecting it to work on the unchanged binary.
Any future score-adapter development must use the user's current CUEX fork;
review and port the old private adapter fixture rather than copying it blindly.
Build 146 retains that diagnosis and source proof without repeating the unsupported
test. The exhaustive score-conversion fixture remains baseline evidence; current
map fixtures and final normal gameplay tests pass.

## Persistent live development identity

The user explicitly approved local handling of the UzeNet development certificate
in this chat despite the unavailable aws-secrets-manager skill. CUEX 4 was
re-downloaded from the signed-in account; no identity was revoked or replaced.
Its ZIP is outside the repository and 0600. Extracted files live in
`/home/datastream/.local/share/joust-dev/live-uzenet/cuex-4/` (0700 directory,
0600 certificate/key/CA files). Never print private key bytes or put credentials
in source, logs, evidence archives or ROMs.

The saved emulator config is
`/home/datastream/.local/share/joust-dev/live-uzenet/player-4.cfg` (0600).
`/home/datastream/.local/share/joust-dev/live-uzenet/run-joust.sh` copies the current
packaged ROM into that private runtime directory and launches the isolated CUEX.
It uses UART-v4, 115200 baud for the current game, saved SSL to uzenet.us:34567,
SNI uzenet.us, PKI/CA slot 4 and auth mode 3. Keep server CA/hostname verification
enabled. This is the emulated ESP; physical hardware was not provisioned.

`tools/check_uzenet_autotls.py --emulator "$EMULATOR_BIN" --config PATH --out NEWDIR
--stack-guard 16` verifies certificate/key matching, server/hostname trust and
LINK_PONG, then two full emulator boots. Build 128 passes both after 180 fields,
with SSL/transparent mode, zero UART errors and 65-byte stack use/111 untouched.
Sanitized evidence is `default/native/auto-tls128.json`. No public room or score
was created. Use private service identities for paired deterministic tests;
do not aim those matchmaking or synthetic score fixtures at production.
Live authentication is verified, but the missing ue_scores adapter still blocks
end-to-end scores independently of certificates. No shared emulator source or
executable was modified to add that bridge in this iteration.

## Verification

Run from the Joust root. Use fresh runtime output directories and never build
two profiles into the same build directory concurrently.

```sh
python3 tools/check_native_video.py --emulator "$EMULATOR_SOURCE" \
  --stack-guard 16 --require-cadence --allow-deferred-birds \
  --cases chat maxpool normal crowded dense offsets large battle landing \
          hazards tenbirds groundbirds spawn menu priority score title attract
python3 tools/check_foot_index146.py --out default/native/foot147-unit \
  --runner default/native/video_check
python3 tools/check_preview_load146.py --out default/native/preview147-unit \
  --runner default/native/video_check
python3 tools/check_ground146.py --build-dir default/native/ground147-unit
python3 tools/check_foot_map146.py --out default/native/map147-unit \
  --runner default/native/video_check
python3 tools/check_writer146.py --build-dir default/native/writer147-unit \
  --runner default/native/video_check
python3 tools/check_joust_attract.py "$EMULATOR_BIN" --stack-guard 16 \
  --out default/native/attract147
python3 tools/check_audio_runtime.py "$EMULATOR_BIN" --build-dir default \
  --stack-guard 16 --out default/native/audio147
python3 tools/check_audio_runtime.py "$EMULATOR_BIN" --build-dir default \
  --stack-guard 16 --no-spi --out default/native/audio147-no-spi
python3 tools/check_joust_room.py "$EMULATOR_BIN" "$EMULATOR_SOURCE" \
  --firmware "$UZENET_ROOT" --stack-guard 16 --steps 120 --prediction-test \
  --menu-test --reentry-test --sample-audio --out default/native/room147
python3 tools/build_native.py --with-uzenet 0 --ram-tiles 61 \
  --build-dir /tmp/joust147-offline
```

The setup fixture intentionally retains its independent build-116 compatibility
initializer. Do not change it to the production revision. For synthesized
full-pool verification, copy the FINAL production ELF/HEX, `video_config.h` and
generated `kernel/` into a fresh temporary build directory, then use
`check_native_video.py --build-dir THAT_DIR --audio-backend 2 --cases maxpool
--stack-guard 16 --require-cadence --allow-deferred-birds`. Independently verify
all tile slots 0..60 against source pixels. Keep automatic full-pool field
selection and emulator SRAM `&4095` wrapping fixes.

`tools/finalize_foot146.py` audits/archives only build 146. Final Room/parity
paths are `room146-final2` and `foot146-parity-final2`; other runtime paths use
`146-final`. Final index/ground/preview units use `foot146-final2-unit`,
`ground146-final2-unit`, `preview146-final2-unit`. The old loader failure lives
in `preview145-counterexample`. Map/writer/wave/egg units are separate folders.
Archive `iteration276-build146` contains all 100 machine fixtures, both provenance
inputs, audio/dependency intermediates, packaging identity checks and the
build-145 manifest. Every predecessor hash is rechecked. Create fresh outputs and
a separate finalizer for build 147, adapting map/fixture counts as needed.
Current fixtures assert 988 bytes; older conversion units require explicit map
adaptation. The 146 join checkers use the existing padded-wire C models and
current 62-chunk counts. Do not reuse older exact-fill join checkers.
Do not use iteration-specific finalizers for a different ROM. Preserve strict
ROM/HEX, appended-audio/score-tail, stack, paired-state and pixel checks.
Windows cleanup scripts are not Linux cleanup commands. Keep ROM/ELF/HEX/SFX,
archives and verification reports; untracked files are valuable project content.

## Next bounded conversions and retained constraints

Eight wave/result flags and ten footstep indices are now packed. Footstep timers
remain full bytes; any future narrowing needs alias and transient-state audits.
Only 146 flash bytes remain, so prioritize bounded C-to-assembly conversions
that recover flash before adding more accessors. Do not narrow the charging
timer (it reaches 250) or message timers with 255/high-bit sentinels. Retain
explicit masks/shifts compatible with the assembly objective.


Score-digit, life-icon, floating score-popup creation and native background
initialization and spawned-bird display-list updates are now assembly. Inspect
remaining C via active symbols and guards.
The six background input tables now generate the checked scatter table at build
time; edits must continue fitting each four-byte destination in one mapped span.
JoustReadPackedRam no longer links as of build 162. The test-side RAM decoder
uses the ELF marker instead. Inspect current guards and linked symbols before
removing production compile inputs.

`JoustNet_Pump` retains UART receive budget/poll/retry/flow/deadline control,
chat handling, setup/join reply dispatch and score ROW replies. Early WAIT/expired replies and ordinary room/gameplay replies are
now assembly. Score opening, initial score replies and FETCH are also assembly. A
useful next bite is ROW handling or remaining
setup/join dispatch gates. Preserve distinctions between continuing
RX, breaking RX and returning from the pump after Stop. Lifecycle wrappers,
Stop and remaining initialization are also candidates; Start is now assembly. Score request scheduling is now assembly. Score UI lifecycle sources
are now assembly; Close/Board remain disabled by the existing UI flag.
Network accessors, Begin/End gates, Workspace/Data forwarding and um_write are
now assembly. Private-kernel WaitVsync is now assembly. Other compiled C utilities remain,
including initialization and SD helpers; inspect active symbols. UartReadChar
and both palette setters are now assembly. Keep their 226-entry limit and preserve palette-tail state.
Network score conversion and local score observation are now assembly; keep its all-nibble behavior and
full u32 return, and retain the exhaustive valid-BCD fixture. Use final ELF symbols
and source guards to identify production C. `JoustNet_Complete` and the private
UART transport are already assembly. Every conversion must fit the final audio
boundary and preserve worst-case costs, not just reduce average work.
Keep the upload buffer borrowed until BOTH reply and TX finish. Preserve RX
budget 32 and refresh time after request callbacks: an entry timestamp after
VSYNC can underflow timeout age. Timestamp restoration is transfer-wide.

`tools/native_net_queries_avr.h` contains private layout/phase constants;
`joust_net.c` checks them against actual layouts, wire constants and generated
RAM size. Keep these compile-time checks. Assembly input API is
`JoustNet_ReadInputs`. Other C includes initialization/stop/lifecycle wrappers, score
service ROW reply handling/lifecycle and some private kernel/startup/SD/audio utilities;
inspect active symbols and guards before deciding what actually ships.
`tools/build_native.py` defines compiled sources and feature flags. Removing
compiled C also requires converting asset/state declarations and private kernel
utilities, then removing C translation units from this list. Retain independent
C comparison tests and noncompiled reference notes. A `.c` filename or a C-like
symbol alone is not proof of linked C: the private UART transport's `um_poll`,
`um_byte`, etc. already come from `firmware-client/client/un_minimal_avr.S`.
Do not convert or edit shared firmware as part of this work.

The network model is lockstep with bounded local input prediction, not full
rollback/resimulation. Keep prediction RAM/carry isolation. Preserve player
visibility and enemy rotation; low-priority effects may be deferred as already
documented. Do not redesign the customized compositor or score/chat scanlines.
Audio uses 128 KB SPI RAM with SD/BL5 loading and synthesized fallback.

Only use the game's private `kernel/` and `firmware-client/`. Shared firmware
is being developed elsewhere and is not authorized for edits here. Incoming
chat requires `patches/firmware-dropin-chat.patch`; shared firmware was not
patched here and no chat typing UI was added. A future chat emulator must be
based on the user's CUEX, not an older private emulator copy.
