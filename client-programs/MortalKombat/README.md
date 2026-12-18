# Mortal Kombat Enhanced â€” Uzebox port

## Current public release: build 8 (2026-10-26)

Published at https://uzenet.us/api/roms/24/download under the existing catalog
entry 24 / MKSCALE1. UZENET title selection and rollback remain enabled.
Both players must update to build 8.

Includes the SFA2 assembly renderer improvements and measured jump-kick victim
reactions documented below. Forced-pan throughput improved about 18%; scripted
walking/attacking measured 54.3 draws/sec and walking/idle 58.8. These are
scenario averages, not a locked 60 FPS claim.

All 42 integrated suites and 12 browser/WASM Goro cases passed (43 required
release reports), including local TLS/UDP relay/direct rollback tests. The
public catalog entry and complete 38,369,679-byte download were verified.
SHA-256: `0df3376b8aa28a9e3780fe26469a573b6e7abc208d4783113128537726a3c07f`.
Release evidence: `build/actors/deploy-20261026-build8/`.


## Jump-kick reaction revision (included in build 8)

Targeted validation passed: recovery (including all seven new trajectories),
close-special contact/block/damage, finish transitions, and rollback state.
SHA-256: `dac0118e2b0e6c03f89cd2c36e0349daf67b59b4bbd42c9e6ae4fe0bd936da1c`. This revision is now included in public build 8.
Evidence: `build/actors/jump-reaction-validation.json`.

Diagonal jump kicks now use measured victim flight, camera-independent pushback,
and per-fighter recovery (64-77 fields) from the enhanced v2.6 reference.
The generic flight previously lasted about 14 fields; measured flight lasts
32-36 fields in these seven captures. Diagonal kicks apply 23/120 native health
damage, while vertical kicks apply 8/120 and use a standing reaction against
a grounded opponent. Airborne victims and unmorphed bosses retain their
existing special reactions. Resident compact recovery artwork is reused.

This is not complete jump-kick parity: attacker contact hang/fall and the
generic active-hit window still need refinement. The new data occupies
1,908 bytes before the existing punch-art bank, adding 2,266 ROM bytes with
padding. Static SRAM stays at 3,721 bytes; flash is 61,188 bytes.
Regenerate with tools/probe_jump_reaction.py and tools/install_jump_reaction.py
after the base recovery exporter, then tools/build_actors.py.

## Previous public release: build 7 (2026-10-26)

Repeated high/low punch presses now branch into the measured alternating-arm
animations after 12-13 logic fields. Holding a button does not auto-punch.
Connected jump kicks and close knees knock down; standing guard still blocks
jump kicks. Goro's walking, striking, leap and grab artwork now uses separate
native action ranges, and his CPU selects boss actions directly.

The new arms reuse retired sprite IDs and storage, with a 17,380-byte overflow
bank below announcer audio. Native strike lookup tables now live in SPI RAM;
Reptile's precolored bank shares identical images. Flash is 61,050 bytes and
static SRAM remains 3,721 bytes. Build 7 is live with UZENET enabled on the title screen.
The public catalog and complete 38,367,413-byte download were verified against
the SHA-256 below. Both players must update. Release evidence:
`build/actors/deploy-20261026-build7/`.

The browser crash reported during jumping/Goro's stomp has not been reproduced.
Local WASM testing covers 12 overlap cases; the native emulator stress fixture
covers 36 overlap cases plus 3,840 fields of CPU combat. Reports and logs are
under `build/actors/`. Native extraction uses `tools/export_punch_chains.py`;
`tools/install_punch_chains.py` installs from `combat-fix-baseline` while
preserving runtime movement, diagonal kick, slide, recovery and throw data.
For boss-only reexports, retain the saved Reptile masks with
`tools/export_bosses.py --reuse-reptile-masks build/actors/combat-fix-baseline`.

Validation: all 42 regression checks passed for SHA-256
`50e3b02dda05e1e3ff1bfb405d5e4d5cfa84c8b49bd5a495dadd6f16d4ad96e5`, including paired rollback and live local TLS/UDP relay/direct tests.
The separate 12-case browser/WASM stomp test also passed. Stage rendering
averaged 37.4-40.7 updates/sec in the test; logic remains 60 Hz.

Remaining combat work: close-punch pushback still uses the older response.
The Sub-Zero reference moves the victim 34.5 source pixels (17.25 at the
horizontal scale) over the hit reaction; reproducing that requires matching
the stronger reaction timing rather than instantly shifting the victim.
Goro's exact per-state timing also remains a parity refinement.

## Previous public release: build 6 (2026-10-26)

Build 6 was published at https://uzenet.us/api/roms/24/download. The complete public
download and catalog were verified against SHA-256
`02dbf5b8617bea3bce51ba5f71a8f63a9dd4745102388fc749b3aa72f9215309`.
The ROM is 38,436,397 bytes, down from 80,432,324 bytes (52.2% smaller).
All 41 release checks passed, including paired rollback gameplay and live local
TLS/UDP relay and direct-peer tests, each with 1,280 matching simulation steps.
The initial concurrent network run was interrupted by a WSL restart; retained
logs document the interruption. Sequential reruns completed successfully.
UZENET remains enabled on the title screen; both players must update and use
compatible custom ESP firmware. Physical hardware and public Internet gameplay
remain unverified. Evidence: build/actors/deploy-20261026-build6/.
Earlier release/candidate notes below describe their historical validation state.

## Previous public release: build 5 (2026-10-26)

Build 5 was published at https://uzenet.us/api/roms/24/download with UZENET enabled
on the title screen. All 41 release checks passed for SHA-256
`236e10e2bbc2adf79e9209a6581ad4a71f7a30e6231cf5708db4e51b35fae91d`.
The public catalog and complete downloaded ROM were independently verified.
Both players must update; compatible custom ESP firmware is required.
Evidence: `build/actors/deploy-20261026-build5/`.

This release includes the recovery/rendering and boss/versus changes described
below. Release validation also caught and repaired a recovery-art allocation
overlap with the throw timing table, without increasing asset storage.
Rollback, local mutual-TLS/UDP relay and direct-peer checks each confirmed
1,280 simulation steps, including fatality/rematch and disconnect-to-title.
One concurrent relay run returned ESP not-ready; the isolated rerun passed.
Original failure diagnostics are retained; host-stall connection reliability
remains an open concern. Hardware and public Internet play remain untested.
Scrolling drawing averaged 37.62-40.42 updates/sec in emulator checks;
active fatalities still fall below 30. Exact parity remains unfinished.
Earlier build/candidate notes below describe their historical validation state.

## Local compact fatality archive (2026-10-26)

The runtime ROM now packages FATAL_PACK.DAT instead of the exporter/source
FATAL.DAT. Original captures and intermediate actor sprites remain available
locally for regeneration and independent pixel checks. They are not shipped.
The runtime archive retains the throw-victim records, 70 matchup sector maps,
and a pool of shared 4 KiB blocks (addressed as 512-byte sectors).

During match loading, the sector map is temporarily loaded into the existing
fatality map area. Each original bundle page is reconstructed into unused
fighter storage and its disk mapping replaced with the resident SPI mapping.
Fatality playback therefore uses the same bundle bytes and renderer, without
runtime decompression or SD access. Static SRAM stays at 3,721 bytes; firmware
uses 61,382 of 61,440 bytes. Sources must be regenerated before build_actors;
pack_fatal_runtime runs automatically before the cold metadata cache is built.

The full ROM falls from 80,432,324 to 38,436,397 bytes (52.2% smaller).
The fatality archive falls from 73,245,847 to 31,249,920 bytes, including
3,411,968 bytes of throw records and 172,356 bytes of matchup maps.
An initial 512-byte deduplication experiment was smaller, but caused too many
backward FAT seeks. Sharing 4 KiB runs preserves sequential reads instead.
Build 5 remains the public release; this packing change is local.

Targeted validation passed for ROM SHA-256
`02dbf5b8617bea3bce51ba5f71a8f63a9dd4745102388fc749b3aa72f9215309`:
all 70 reconstructed bundles, 35,000 actor-frame entries, 15,400 Pit frames,
12 real loading cases, endurance transitions, all 14 player/CPU fatalities,
and both Pit uppercut directions for all seven victims. Mean loading time
across the same 12 emulator cases improved from 24.91 to 23.22 seconds;
all individual cases improved. Hardware timing and the full release suite
have not been rerun. Details: build/actors/fatal-runtime-validation.json.

## Uzenet development copy

Development now lives in `C:/uzenet-master/client-programs/MortalKombat`.
The original `C:/uzebox-master/demos/MortalKombat` is retained unchanged.
The Uzenet reference source is `C:/uzebox-master/demos/SFA2` (the Uzenet
client-programs directory currently contains only its packaged SFA2 ROM).

Select **UZENET** on the title screen, then select your fighter using the
first controller on each console. Matching builds exchange fighter choices
and run two-player versus with SFA2-style rollback: up to four predicted
60 Hz simulation fields, corrected by restoring and replaying late inputs.
The selection screen stays visible while waiting for the peer. Online matches
use the seven normal fighters on one fixed arena; campaign and bosses remain
available in offline modes. Start + Select leaves the connection.
The integration uses the shared
`custom-firmware` UART v4 client and SFA2's raster UART service. It requires
compatible Uzenet firmware; firmware installation is separate.

The rollback protocol and AVR assembly state walkers come from SFA2's
`fifo_display` implementation. This is its GGPO-style implementation, not
upstream GGPO. Eight 512-byte slots in SPI bank 63 hold the 203-byte canonical
simulation state. Resimulation skips drawing and mixer playback; round
transitions settle predictions before changing assets, and confirmed state
CRCs are exchanged every 64 fields. Online pause is disabled because offline
pause/versus scratch shares that SPI region.

Frozen-fighter recoloring now streams directly from SPI through an AVR
assembly compositor, avoiding the previous scratch-buffer pass. Snapshot
save/restore and canonical CRC traversal also run in assembly. The compiler
uses SFA2's link-time optimization settings; strike durations are packed
losslessly and pause masks reside in the existing presentation cache.

Normal fatalities use independently positioned transparent attacker/victim
sprite tracks, anchored to the actual fighters. The Pit still uses its
existing scene animation. Scorpion's teleport uses clean sprite frames and
signed movement through the screen edges; the captured stationary duplicate
is excluded. These changes are steps toward parity, not a claim of completion.

Finishers are now preloaded with the selected matchup. Ordinary fatalities
and the Pit read resident SPI memory during playback; they do not seek or read
the SD file. The preload uses sectors belonging to fighters absent from the
match, while endurance reserves both opponents. Pit frames use lossless 8x8
tile deduplication. This moves the extra transfer into the match loading screen.
`export_fatal_cache.py` builds the 70 matchup bundles, and
`check_fatal_cache.py` compares every cached frame with its original payload.

Forward and backward jumps now use captured somersault sprites and their own
field-by-field height and movement traces from Arcade Edition Enhanced v2.6
for Genesis. Neutral jumps and endurance entrances retain their separate
timing. The extra jump art reuses retired sprite storage and the unused tails
of the presentation banks; movement tables reside in SPI memory to leave
firmware space for the preload code. `export_directional_jumps.py` runs after
the other combat exporters in `BuildActors.ps1`.


Run `python tools/build_actors.py` after exporting changed assets. Run
`python tools/validate_actors.py --no-publish` for the regression suite, and
`python tools/check_rollback_state.py` for snapshot/replay and assembly pixel
checks. In WSL Ubuntu-22.04, run `python3 tools/check_network_rollback.py` for the two-emulator
UART test. Also run it with `MK_NET_SOCKET=relay` and `MK_NET_SOCKET=direct`
for the required live local TLS/UDP checks. The network tests require the SFA2 Linux test emulator, a C compiler and
OpenSSL. `python tools/publish_actors.py` publishes only when all reports
match the built ROM. `RunActors.cmd` launches the published build.

Network validation uses emulated AVR consoles and the real endpoint code;
physical hardware and Internet play remain unverified. The 30 drawing
updates/sec target and exact gameplay parity remain open.

Build 4 was published to uzenet.us on 2026-10-26. All 37 release checks passed
for SHA-256 `39c530a89659dce35174ed76560a9344d94719a2c7f4afcebe3ddb8b6b4a7ab7`;
the public catalog and full downloaded ROM were verified. Both players must
update. Evidence is in `build/actors/deploy-20261026-build4/`.

The release passes 112 corrected four-field replay windows, 1,280 delayed/relay
network fields and 2,560 direct network fields. Frozen blitting uses about 50%
fewer cycles; scrolling arena tests average 38.15-40.82 drawing updates/sec
(not locked 30 FPS). Goro's landing stomp now hits on either side when his
leap crosses the opponent; both directions passed the boss-move regression.
One earlier direct-peer protocol failure remains unexplained despite later
successful runs. Its original development evidence is retained in
`build/actors/rollback-development.json`; it refers to the pre-release ROM.

## Local recovery/rendering candidate (2026-10-26)

Uppercuts and sweeps now use measured per-field knockdown heights and recovery
durations (100-116 and 65-80 simulation fields respectively). Compact floor/rise
drawings replace the abrupt return to idle; intermediate flight/crouch art is
reused. Raiden retains normal-color resident drawings instead of holding a white
impact flash. Standing/walking proportions are unchanged. Winners finish their
jump before entering the victory animation, including when Up is held.

The pause menu uses white/black text with an inverted selected row. The Pit sky
retains clouds without the split moon. Red banners use a streaming AVR mask
compositor instead of a temporary buffer and C pixel loop. Ordinary fatalities
darken a 10,240-byte scenery cache once at entry; actors and banners retain their
colors. Pit playback still recolors its moving background. Once a fatality ends,
both display buffers receive its final image once; result banners then animate
over the retained scene instead of forcing full redraws.

Recovery data reuses retired/duplicate sprite storage. The allocator verifies
retained ending, movement and special-move tables and unrelated sprite payloads
before writing assets. Rebuild order is prepare_recovery, probe_recovery,
export_recovery, install_recovery, then export_fatal_cache and build_actors.
The check_recovery regression is required for future publication. This candidate
has not replaced public build 4; full release validation is separate from the
targeted development checks.

Targeted emulator checks passed for candidate c6b5616faf26229a38fbaf39c015c9c741a41110d7450c5afdafae493fc59864.
Scrolling combat averaged 37.92-40.81 drawings/sec, ordinary winner banners
55.22, and post-fatality winner banners 57.83-60.05. Active fatality playback
still averaged 14.6-17.0; full-screen composition remains its bottleneck.
These are emulator averages, not a hardware or locked-frame-rate guarantee.
Evidence and exact per-check ROM revisions are recorded in
build/actors/recovery-render-validation.json. The candidate uses 61,408 flash
bytes and 3,720 static SRAM bytes. Full release/network validation is pending.

## HUD and close-strike accuracy

The lifebar strip at rows 2â€“9 now has an opaque black background, following
SFA2's dedicated HUD approach. These rows no longer read stage pixels. Clean
HUD rows also bypass scenery, fighter, projectile and blood composition;
health, timer, round markers and full-buffer refreshes still invalidate them.
The Pit fatality retains its existing full-screen rendering path.

The independent HUD pixel reference checks the entire strip while the camera
and stage animation move. Character-select miniature composition also reserves
SPI bus time, preventing scanout from corrupting a miniature row.
Frontend composition refills audio before returning to frame waits, including
the reveal after returning from pause to character select.

FINISH HIM/HER now remains active after a lethal hit: the defeated fighter's
existing zero health no longer immediately resolves the round again. A new
finishing contact or the existing timeout ends the window.

Close punches and close low kicks still select within 24 logical pixels, but
their contact reach now follows source measurements: 30â€“37 logical pixels,
depending on fighter and move. Controlled source trials select the close move,
move the opponent away before contact, and bring them back at each candidate
field/distance. All fourteen moves have a single-field contact window.
`probe_close_windows.py` retains the trials and source-state hashes;
`check_close_special.py` checks late-entry and reach boundaries in both facings.

Run `python tools/validate_actors.py` after building exported assets to run the
release checks and publish only a passing ROM. Per-check logs are retained in
`build/actors/validation-logs/`. Add `--no-publish` to review captured previews
before explicitly running `tools/publish_actors.py`.

Gameplay parity remains an open development target. Outstanding work includes exact throw phase alignment, bonus-match victim art,
special commands/cadence and contact-dependent recovery, boss
behavior and campaign progression. Existing source measurements and emulator
checks establish specific covered cases, not complete gameplay equivalence.



Graphics-first port based on the supplied Mega Drive Arcade Edition Enhanced

v2.6 ROM. Run `RunActors.cmd`; the latest verified build is always

`default/MORTALK1.UZE`. It requires the 4 MB SPI RAM configuration used by SFA2.

The archive is embedded in the UZE; no sidecar files are needed.



## Startup commercial



Startup streams the supplied `assets/commercial.mp4` using SFA2's buffered

movie/asset-interleave approach. The uploader's subscribe ending is excluded:

the export keeps the original commercial through its fade to black at 29.5 s.

The source MP4 is preserved. A trimmed viewing copy is available at

`build/commercial/commercial-trimmed.mp4`.



The replacement source includes its soundtrack, streamed as mono 15,180 Hz
4-bit ADPCM through SFA2's music decoder. Each video packet carries 506 audio
bytes in unused padding; the temporary soundtrack uses the stage-music slot.
Playback and skipping stop this stream before the title music starts.

The movie uses 160x120 pixels inside the 160x128 raster, per-frame 16-color

palettes, a 32-frame SPI queue, and a 15 fps real-time clock. Start on either

controller skips it. Low-buffer pressure defers preload work; late video frames

are skipped to preserve the clock instead of slowing the commercial.



The native emulator measured 442 frames in 29.46 seconds with zero drops or

video deadline misses. Three resident-data sectors per video packet preload

670,956 bytes (about 655 KiB) of title/selection graphics during playback.

The red/white loading bar completes the remaining startup graphics/audio;

skipping the commercial still completes those loads correctly. RAM sizing runs

once before preloading because its probe writes test bytes into SPI memory.

The startup sector buffer reuses inactive fighter bounds and adds only four

persistent SRAM bytes. `commercial-*-checks.json` verifies full playback,

Start skip, forced low-buffer recovery, exact preload/audio bytes and the title
handoff. The sound build has zero audio underruns; sampled A/V clock error is
under 14 ms.



## Menus and controls



The title retains the red gradient and animated gold/red logo, without its

border or Start prompt. Up/Down chooses SINGLE, VERSUS or UZENET. Left/Right

sets EASY/MED/HARD on SINGLE; A/Start confirms. UZENET selects your local
fighter, then connects to a matching two-player session (see above).



SINGLE selects a CPU opponent after player 1 confirms. VERSUS allows either

pad to select player 2. Selection shows the portrait grid and miniature fighter

animations in the bottom corners, without names, help text or a heading.

Equal-sized red P1 and green P2 borders alternate every video field, including

when both players select the same fighter. The following versus screen retains

the original portraits and red MK-font names. B goes back.



| Control | Action |

| --- | --- |

| D-pad Left/Right | Walk |

| Down / Up | Crouch / jump; combine Up with a direction |

| Y / X | High punch / high kick |

| B / A | Low punch / low kick |

| L or R | Block; combine with Down for low block |

| Down+Y or B | Uppercut |

| Down+X / Down+A | Crouching high / low kick; Cage uses nut punch on Down+X |

| Back+X / Back+A | Roundhouse / sweep |

| Y or B / X or A in air | Air punch / air kick |

| Forward+B at close range | Throw |

| Start (either pad) | Pause menu: BACK, character select, QUIT |

| Select (P1) | Cycle arenas |

| Select+R (P1) | Toggle automatic movement test |

| Select+L / Select+Y (P1) | Freeze/resume P1 / P2 idle/walk animation |



Forward/Back are relative to the opponent. Specials use directional commands:



| Fighter | Projectile | Other moves |

| --- | --- | --- |

| Johnny Cage | Back, Forward+B | Back, Forward+A shadow kick; L+B nut punch |

| Kano | Hold L/R, Back, Forward | Hold L/R, Forward, Down, Back, Up, Forward roll |

| Sub-Zero | Down, Forward+B | Back+X+A slide |

| Sonya | Y, then Back+B or Back+Y | Forward, Back+B square flight; Down+B+A leg grab |

| Raiden | Down, Forward+B | Back, Back, Forward torpedo; Down, Up teleport |

| Liu Kang | Forward, Forward+B | Forward, Forward+A flying kick |

| Scorpion | Back, Back+B | Down, Back+B teleport punch |



## Combat and arenas



The package contains all seven fighter sets: Cage, Kano, Sub-Zero, Sonya, Raiden,

Liu Kang and Scorpion. Native animations distinguish high/low punches and kicks,

uppercuts, roundhouses and crouching kicks. Source damage is converted from

120 points to 100: both standing punches deal 7, kicks 14â€“18, uppercuts 25,

roundhouses 19â€“22 and crouching kicks 5 or 13. Cage's nut punch deals 22.

Other attack damage, collision boxes and trajectories are authored for the port.



Uppercuts launch the victim with gravity and recoil, including KOs. Sweeps

immediately enter the actual falling sequence instead of standing hit poses.

Airborne knockdowns hold a falling pose until landing. Unblocked damaging hits

emit native blood masks; uppercuts and roundhouses use a larger spray.



Rounds include a 99-second timer, first-to-two scoring, ROUND/FIGHT, FINISH HIM,

FLAWLESS VICTORY and winner announcements, native victory/knockdown animations,

and automatic round reset. Further get-up and source-physics refinements
remain open. CPU difficulty controls decision cadence and defense;

CPU inputs pass through the same combat rules as human input.



All seven source arenas are included: Courtyard, Palace Gates, Warrior Shrine,

the Pit, Throne Room, Goro's Lair and Pit Bottom. They span 256 output pixels,

with camera-following parallax from separate native planes. Per-row scroll

rates are measured from source-ROM camera motion and quantized to quarter-speed

increments and two-pixel alignment. Crowd, palace details and eyes use deduplicated

animated row strips; Pit clouds scroll independently. Captured animation loops

and authored cloud speeds approximate the source scheduler.



## Renderer, audio and memory



SFA2 supplies the SPI compositor, buffer publication, red-on-white loading bar,

4-bit ADPCM music and two independent 2-bit ADPCM SFX lanes. Adapted runtime

code retains GPL-3.0-or-later licensing. No files in SFA2 are modified.

Sega CD music is used. Three existing stage tracks are reused across seven arenas.



The renderer targets 30 completed drawing updates/sec. Gameplay advances at

the source video-field rate independently of drawing. `build/actors/world-checks.json` records measured AVR cycles

between completed framebuffer publications, not CUzeBox FPS or vsync rate.

With both fighters moving and the camera scrolling, the current seven-arena

benchmark measures **18.58â€“19.69 completed updates/sec**, with no missed video

deadlines or audio underruns. The 30-update target is not yet reached.

Physical hardware is untested.



Frontend assets use 1,216,772 temporary SPI bytes and are replaced for combat.

The fighter/sequence bank is 2,456,182 bytes; pose descriptors now live in SPI

RAM to save flash. The world archive is 261,376 bytes, but only one arena bank

is resident. Its slot begins at 3,895,296; the largest bank uses 55,296 bytes,

ending 47,104 bytes before framebuffer bank 61. Old background data in the

fighter bank remains a further compaction opportunity.



Music/effects use 518,388 resident bytes plus one stage track in the slot at

2,949,120; the largest track ends at 3,894,736. Combat buffers use 20,480 SPI

bytes, plus a 10,240-byte frozen pause screen. Exact linked flash/SRAM sizes,

archive size and SHA-256 are recorded in `build/actors/build.json`.



## Build and validation



`BuildActors.ps1` captures native VDP state, extracts graphics/audio, builds with

the AVR toolchain, runs checks and publishes the same testing target. Python

requires NumPy and Pillow; set PYTHON if using a different interpreter.



`check_world.py` validates menu controls, animated selection references, all

seven scrolling arenas against an independent pixel compositor, both fighters

moving, uppercut/sweep reactions and all CPU difficulties. Mixer/stream tests

execute linked AVR instructions; audio/menu and round tests use CUzeBox.

`published.json` identifies the exact build and checks used for publication.

Earlier attack/blood and preview reports describe earlier ROM hashes and are

historical evidence, not current frame-rate measurements.



The original full-frame preview remains in `default/preview/`. Source ROM and

music/SFX remain user-supplied under `assets/`; their hashes and extraction

metadata are recorded in the generated manifests.

Player select now extends the gray ROM texture to the bottom, behind the animated
fighters. Single-player shows only P1's miniature. P2 Start joins from selection,
the versus preview, gameplay, or pause with a NEW CHALLENGER announcement. Joining
an existing CPU match retains P1's fighter, lets P2 select, and starts a fresh
versus match. Held join input is consumed so it cannot also confirm selection.
Round, fight, finish, flawless, draw, and winner banners use palette index zero,
the same full-bright red as blood; the original glyph silhouettes and alternating
scanline entrance remain intact.

## Finishers, timing, and blood
Gameplay follows elapsed video fields independently of drawing publications.
`tools/export_physics.py` measures the supplied enhanced Genesis ROM's 16.16
actor coordinates, subtracting the stationary opponent to cancel camera rebasing.
Forward walking is 1.875 source pixels per native update; backward is 1.5.
The port preserves the captured update/hold cadence with Q4 positions and a 1/2
horizontal scale. Diagonal jumps travel 60 logical pixels across 40 native
physics updates. Jump height uses the source actor position at a 4/7 vertical
scale (45-pixel peak), rather than sprite-foot bounds. Neutral jump/recovery
sequences last 58-62 source fields; directional jumps use their own captures. Holding Up repeats jumps, as in the ROM.

`tools/probe_contacts.py` runs controlled native attacks and bisects contact
distance and late opponent entry. `tools/export_contacts.py` uses these results
for all 56 normal attack windows/reaches, and reads native actor-state transitions
for recovery instead of waiting for artwork to settle. Recovery captures have
two-field precision; horizontal reach is rounded down to a logical pixel.
Fractional normal damage preserves the source's 120-point cumulative health
totals on the 100-point HUD. `tools/check_native_physics.py` compares per-step
motion, attack poses/recovery, and hit/miss boundaries with those references.

This is still a custom engine, not a port of the original executable. Directional
jumps now use separate native somersault artwork. Point-blank attack variants, crouching/airborne
hurtboxes, special-move physics, block stun, chip, knockback, AI, and stage bounds
still need source-matched work. Measurements target the supplied Genesis ROM,
not the arcade executable. The finish window is four real seconds,
with a separate one-second direction-input grace period for fatality commands.
The source capture in build/finish-timing records the original prompt disappearing
before the dizzy victim's remaining finishing window ends.

Seven character fatalities have been extracted for all 49 winner/victim pairs.
The Pit uppercut has seven additional victim clips. Normal fatalities stream
two transparent sprite layers through a 22 KB scratch area in bank 63, preserving
music and arena RAM. Each layer follows its fighter's live starting position.
The Pit retains its full-scene frame stream.
The last completed picture remains visible while the next frame loads. The supplied
Fatality announcer clip is played before the winner sequence. The CPU positions
itself and enters the same commands; on the Pit it uses the uppercut finisher.

Commands use directions relative to the opponent and the existing SNES controls:

| Fighter | Command | Range |
| --- | --- | --- |
| Johnny Cage | Forward, Forward, Forward, Y | Close |
| Kano | Back, Back, Back, B (also Back, Down, Forward, B) | Close |
| Sub-Zero | Forward, Down, Forward, Y | Close |
| Sonya | Forward, Forward, Back, Back, L/R | Any |
| Raiden | Forward, Back, Back, Back, Y | Close |
| Liu Kang | Hold L/R; Forward, Down, Back, Up, Forward | Any |
| Scorpion | Hold L/R; Up, Up | Sweep distance |
| The Pit | Down + Y or B | Close |

Block may be held during direction entry; release it for the final punch or
Sonya's final block press. Native capture inputs and ROM/VDP hashes are retained
under build/fatal-pair-*/. Temporary raw snapshots are removed after packing.
The native Genesis command reference is
https://icemantraveler.github.io/mkksg/mk1/default_genesis.htm ; all extracted moves
were reproduced against the supplied ROM rather than inferred from that list.

Blood sprays animate briefly after a hit and disappear. Persistent floor stains
have been removed; there is no floor-mask storage or floor overlay pass.
Static parallax rows with identical layer rates are combined offline without
additional SPI storage. All camera positions would need 49 x 10240 = 501760 bytes
per stage before animations, which is too large for the remaining resident space.
The title now keeps its original gold lettering over black.

## Testing builds and stage presentation

The commercial is omitted by default for faster testing, including its 5.2 MB
archive. `python tools/build_actors.py` builds this variant from exported assets.
Use `python tools/build_actors.py --with-intro` (or `./BuildActors.ps1 -WithIntro`
for the complete pipeline) to include it again. The optional movie retains its
audio, original trimmed duration and interleaved preload stream, in a centered
106-by-80 box on the 160-by-128 display (4:3 rounded to packed-pixel alignment).

The Pit uses one scrolling plane, retaining the animated cloud bands. Goro's
Lair retains parallax with three eye states; Courtyard retains four unique frames
per layer. Unchanged animation phases do not invalidate background rows.
All seven arenas are available: Courtyard, Goro's Lair, The Pit, Palace Gates,
Warrior Shrine, Throne Room and Pit Bottom. Press Select during active combat
to cycle through them.

Single-player selection shows the original scrolling BATTLE PLAN stone tower,
including Shang Tsung, Goro, three endurance rounds and the selected mirror match.
It ends on the selected CPU opponent and
can be skipped with a fresh Start/A press. P2 Start joins from this screen too.
The campaign now includes all three endurance matches before Goro and Shang.
Versus selection continues directly to the VS screen.

Character select opens through shrinking horizontal black bands over roughly half
a second. The effect changes scanout row addresses and keeps music playing.

## Hidden fighters and finishing fixes

On the title, enter **Down, Up, Left, Left, A, Right, Down**. Release each button
between presses. A confirmation sound enables Goro, Shang Tsung and Reptile in
the three previously empty portrait positions for both players. The unlock lasts
until reset. The code's A press does not leave the title midway through entry.

Goro now has dedicated boss attacks: Y/B punch, X/A kick, Up leaping stomp,
and Forward+B at close range (or Forward, Forward, Y/B) grab-and-pummel.
Down, Forward, Y/B fires his projectile. Punch/kick knock down; the grab holds
its victim through six blows and a final throw. Goro has no generic crouching,
blocking or airborne normal attacks. These are authored gameplay rules using
native ROM animation, not a cycle-exact recreation of the original engine.

Unmorphed Shang Tsung walks and fires skulls with Y/B; he cannot jump, duck,
block, punch or kick. Tap L+R to cycle through the seven original forms;
L+R+Up returns to his own form. Morphed forms regain their normal moves.
His soul-release defeat sequence has not been extracted or implemented yet.
Reptile retains Scorpion's spear and teleport, and gains ice with Down, Forward, Y.
Bonus-character matches currently end with ordinary KOs; paired fatality clips
cover the original seven fighters only.

Boss graphics temporarily occupy the title/select music allocation. Original
fighter graphics, stage music and announcer effects remain resident. Returning
to a menu restores the frontend music. Reptile uses native costume masks and a
small pose cache so skin colors are preserved within the shared 16-color palette.

Entering FINISH HIM/HER resets knockdown animation indices before using the
shorter dizzy sequence. Frozen rendering also preserves the open FAT file handle
needed by subsequent streamed fatalities. Dedicated emulator regressions cover
lethal uppercuts/sweeps for all seven fighters and freezing before a fatality.


## Source-measured close attacks and specials

Standing Y/B switches to each fighter's native close punch at 24 logical pixels
(48 source pixels) or less; A switches to the native close low kick/knee.
Both players and the CPU use these rules. Thirty additional trimmed poses are
shared/deduplicated against existing art; animation sequences live in SPI RAM.
Native contact/recovery and damage come from controlled one-field captures in
`tools/probe_close.py`. Close punches do 15/120 native health (Kano: 18/120),
and close low kicks do 18/120. Fractional damage carries into subsequent hits.

The verified projectile cast recoveries now match source action-state traces for
Cage, Kano, Sub-Zero, Raiden and Liu Kang. Confirmed projectile damage is 19/120
(Cage, Kano, Raiden, Liu Kang), with Scorpion's spear at 6/120. Confirmed rushing
hits are 23/120 for Cage/Kano/Raiden and 19/120 for Scorpion's teleport punch.
Older cast measurements use two-field sampling; the slide captures below use
single fields.

Remaining accuracy work includes exact special-update cadence and hit/block-dependent recovery. This is still a custom engine guided
by the supplied enhanced Genesis ROM, not the original executable running on AVR.
`tools/check_close_special.py` checks both facings, proximity boundaries, close
pose/contact/damage/recovery, measured cast recoveries and special damage cases.
Audio allocations use 1 KiB alignment (SPI reads cross banks), leaving room for
the added art without evicting any of the seven original fighters.


## Paired throws and special dynamics

Close X (high kick), or Forward+B, now starts a paired throw within 24 logical
pixels against an eligible standing opponent. The seven native attacker sequences
use 64 additional deduplicated poses. Victim positions, lift height, damage drain,
and both characters' separate recovery times follow one-field ROM traces.
Original-roster matches now use each victim's captured held/rotated throw poses
for all 49 attacker/victim combinations. Independent captures are matched to the
existing trajectory by native action, attacker pose, health and root position;
this alignment is not proof of exact global scheduler parity. Extraction keeps
the displayed tile contents for each capture field: animation-script pointers
can change before the visible sprite is uploaded. Bonus-character
matches still use the generic fall-pose fallback. Throws release safely on
interruption and KO.

Two 68 KiB victim caches occupy the otherwise unused frontend-music allocation
during original-roster combat. Match loading fills both from records appended
to FATAL.DAT, and returning to the frontend restores its music. Throws require
no SD reads. Cache identity prevents stale artwork after a fighter changes.
`check_throw_art.py` verifies both initial cache records and 490 independent
full-frame comparisons across all 49 matchups and both throw directions.

Background row addressing now keeps offsets in 16 bits and precomputes animation
row bias per presentation, reducing repeated 32-bit work in the span compositor.
The 30 drawing updates/sec target remains unmet.

Seven projectile velocities and six rush velocities now use measured native 16.16
values scaled by one half, retaining fractional movement. Projectile release
fields are measured as well. The update scheduler repeats the observed 10/11
cadence; it is not yet the original global collision/hit-stop scheduler. Sonya's
ring now has a recovered command, native cast artwork and measured velocity.
Scorpion's teleport now uses measured retreat speed and height, offscreen
wrapping, clean individual poses, and gradual boundary recovery. Exact
contact-dependent timing remains open.

Ice stun is 202 simulation fields. Spear holds for 39 fields before pulling at
three logical pixels per native update, then leaves 78 fields of victim recovery
and 23 fields of attacker recovery after arrival. At the measured 77-pixel gap,
first pull, arrival, attacker release and victim release occur at fields
39, 58, 81 and 136 after contact. Both facings are checked in the emulator.

Old stage images and animations in MK.DAT are unused by the seven-stage renderer.
That space now stores throw art plus ending/mechanics animation lookup tables.
The combat address space stays at 2,456,182 bytes; match loading now fills only
shared data and the fighters required for that match. Rebuild through BuildActors.ps1 to preserve this export order.


## Campaign reference work

`tools/probe_endurance.py` and `export_endurance.py` establish the first and
second opponents for all seven original players at ladder indices 7, 8 and 9.
The first KO awards no round and opens no FINISH window. The second opponent
enters with full health; the player keeps health, fractional damage, and the
remaining timer. Each new round restarts the pair. Goro and Shang follow at
indices 10 and 11. Endurance matches preload four 68 KiB throw records, so the
handoff requires no SD transfer. Bonus-roster matches keep these caches disabled
to protect the boss graphics bank, including morphed Shang. `check_endurance.py` checks all 21 pairs and
compares all four resident records; `check_match_flow.py` checks late progression.

The corpse now disappears after its knockdown completes, followed by the native
40-process-tick wait from routine $637a. The replacement jumps inward at 2.25
source pixels per update (18 scaled Q4), with control locked until landing or
interruption. Existing knockdown timing and neutral jump artwork/vertical traces
are reused.
The entrant now starts at native viewport roots -30 / +350, scaled to actor
positions -39 / +151, with signed coordinates through rendering and collision.
Exact directional art and phase-dependent scheduler
stalls still need matching. Native KO-to-appearance varies from 62 to 70 video
fields. Timeout rules and Shang's defeat also remain incomplete.

Sonya's ring command is high punch, then Back plus punch within the input window
(SNES Y, then Back+B or Back+Y). The enhanced ROM checks the previous punch
history, which the earlier Back+punch trials omitted. `probe_ring.py` captures
successful native casts: 6.25 source pixels per update, 19/120 damage, and 5/120
block damage, including chip KO. The miss trace releases at field 18 and recovers at field 58;
other phases give release at 17 and recovery from 55 to 59. Seven displayed
cast poses and native ring pixels replace the authored effect. The ring is
aligned with her hands at row 70, with independent erase history per framebuffer,
using 13,390
reclaimed bytes without increasing the combat pack. Both facings have input,
cast, release, damage and framebuffer regressions. The repeated 10/11 travel
cadence and fixed cast duration still approximate the source global scheduler.

`probe_special_commands.py` and `probe_ring_charge.py` retain unsuccessful
command investigations separately from the successful reference captures.

The enhanced-ROM Sub-Zero slide command is Back plus both kick buttons (X+A on
SNES). Controlled captures establish six source pixels per update, scaled to
three logical pixels, 10/120 damage, 59 fields of miss recovery and 39 fields
from a confirmed hit to recovery. Two native slide poses replace the previous
crouching-kick placeholders using 3,414 reclaimed SPI bytes. A blocked slide does 3/120 chip damage, can cause a KO, and recovers 19 fields
after contact. Travel still uses the approximate global cadence, and
collision-dependent motion remains unverified. `check_slide.py` covers both facings, the physical command,
pose selection, velocity, damage, and miss/hit recovery.

Goro and Shang Tsung idle animation now uses complete measured 30- and 36-field
cycles. The native samples are two fields apart, so this does not establish
single-field transition accuracy or improve the remaining authored boss attacks.


Repeated stage row rules now have a lossless run representation: 896 row entries
(1,792 bytes) become 43 runs plus seven offsets (136 bytes). The renderer advances
through these runs in scanline order and caches the current rule, preserving
parallax and opaque/transparent-plane decisions without extra SPI transfers.

Boss projectile speeds now use native samples: Goro travels at 9 source pixels
per update (72 in scaled Q4), while Shang travels at 7.875 (63 in scaled Q4).
Shang samples exclude his morphed Goro state. Controlled miss captures now supply
Goro's 60-field cast with release at field 13 and Shang's 108-field two-skull cast
with releases at 26 and 67. Each skull charges for 21 fields before moving.
All displayed cast fields replace the old ten-field samples, which incorrectly
included an earlier Goro attack. The cast lookup also avoids per-frame duration
scaling. Both directions have release, charge and recovery regressions.
Seed-controlled native captures establish two to four skulls, separated by 41
fields. The port now uses the source PRNG/range reduction for this count, with
108/149/190-field casts. Its RNG stream is separate from the other authored AI,
so it does not reproduce the source's full random decision sequence. Longer
bursts repeat the sampled charging art. Cast interruption and boss collision
windows remain incomplete. The native projectile initializer at `$a298` selects
one fixed slot per fighter (`$cc92` or `$cd92`); later skull releases replace the
previous shot in that slot. The port preserves this behavior. These field
timings match the captured miss case, not all native scheduler phases.

`probe_skull_contacts.py` records fifteen native hit/block/miss trials. Skull
contact is enabled once at age 12, then from age 22 onward (the runtime stores
age after its step, so tests observe 13 and 23). Connected skulls deal 24/120
native damage, or 20 scaled points, even against held block. The 34-field
victim launch uses captured heights scaled by 4/7 and 0.75 logical pixels of
horizontal movement per field, beginning one field after the initial lift.
Boss projectile types persist independently of the owner's current morph, so
charging, speed and artwork survive a transformation. The native guard-dependent
hurtbox gap, landing artwork/recovery and exact movement cadence still need
work; the existing periodic movement skip remains an approximation.

The pause panel now stores unique bitmap rows plus a row index (448 bytes,
previously 1,024), with a byte-for-byte reconstruction assertion in the exporter.
This saves flash without changing paused artwork or adding combat drawing work.

Bounds clipping now visits only each actor's occupied vertical extent instead
of scanning every row. HUD rows remain background-free. Performance is measured
by `check_world.py`; neither simulation ticks nor video fields are counted as
completed drawing updates.


`probe_boss_casts.py` retains WRAM and actual VDP contents for controlled misses.
It identifies projectile lifecycle separately from velocity words, which remain
stale after deletion. `probe_hitstop.py` compares high punch and high kick misses,
hits and blocks for all seven original fighters at three input phases (126
trials), recording process return PCs and wait
counters. High kick contacts wait 18 native process ticks at $7c2e; high punches
use a different path. Native rendering stalls add variable video-field holds.
This evidence is retained in `hitstop-reference.json`. Standing high kicks now
replace their remaining miss window with an 18-tick attacker contact hold on
hit or block; the defender, projectiles and clock continue. High punches retain
their measured miss path. The sampled pose/recovery stream and shared native
scheduler still limit exact phase parity. `check_hitstop.py` verifies hit, block,
miss and punch control cases for all seven fighters, all Shang morphs and
Reptile in both directions.

Walking's 868 repeated speed bytes are now represented by 112 bytes of activity
bits. Export asserts that all 868 reconstructed speeds are unchanged. This
recovers flash space for timing work without adding SPI reads or changing the
measured native walking holds. It is a size optimization, not a claim of reaching
30 drawing updates per second.

Nine animated courtyard rows now combine their static companion plane during
export. Each animation phase retains the same nibble-composited pixels while
the renderer performs one fewer SPI read/blit on those rows. Boss sequence
indices live in the resident boss bank, freeing program space for contact and
burst timing. Neither change establishes 30 drawing updates/sec.


Defeat and continue now retain the published arena frame and all resident match
assets. Native-font CONTINUE/countdown and GAME OVER text is composited into the
scratch framebuffer over that frame. Accepting continue resets the same matchup
directly, without frontend, arena, music or throw-cache loading, battle-plan or
versus screens. Returning to the title after countdown expiry still loads the
frontend because those graphics occupy the same SPI region as combat assets.
The regression compares every overlay pixel and checks a loading marker remains
untouched through defeat, retry and game over.

Entering FINISH retains the winning uppercut through its remaining recovery,
so a rapid repeat cannot become an immediate second hit. It clears pending punch/ring/motion input and waits for release of
the lethal attack buttons before accepting another attack. Block can remain held
for fatality commands. Held uppercuts and sweeps are tested through the complete
240-field finishing window, including single-player handoff. Normal, endurance
and Shang retries are checked for resident-asset reuse.


Local Uzenet verification now runs two AVR game instances through the production
custom-firmware protocol/client/endpoint code, a local Room server, mutual TLS
with temporary test certificates, and real UDP sockets. Both relay and direct
peer modes are publication requirements. Run them under WSL Ubuntu-22.04 with
`MK_NET_SOCKET=relay` or `MK_NET_SOCKET=direct` before
`python3 tools/check_network_game.py`. Each checks 1,200 matching gameplay steps,
a lost UART reply, a stalled peer, fatality/rematch and disconnect. This tests
local networking; physical ESP/UART hardware and Internet/NAT behavior remain
unverified. No hardware was connected for this run.

Fatality reads now use sector-aligned chunks of up to 512 bytes in the inactive
collision-bounds buffer. Fatalities redraw the entire frame, so those bounds are
not needed until normal gameplay resumes. This adds no static RAM. The fixed
16-publication Scorpion profile improved from 5.10 to 12.54 drawing updates/sec;
idle combat measures 29.77. This is a specific workload, not a sustained 30 Hz
claim. `tools/profile_render.py` retains cycle counts and hot functions.

Teleport landing/recovery can no longer acquire a new hit from tick 24 onward;
eight both-facing boundary checks supplement the movement and physical-command
checks. `probe_teleport_contacts.py` records native hit/block traces across five
starting roots and three input phases. The close hit recovers at fields 48–49,
block at 43–44, with native damage 19/5. The source scheduler changes field holds;
exact contact recoil, blocked chip and contact recovery are still outstanding.
The present change only corrects the inactive landing collision window.


The renderer now follows SFA2's per-back-buffer actor damage tracking. A compact
sprite descriptor holds source address, position, dimensions and palette mode.
Unchanged actors reuse their clipped bounds and do not create damage; they still
composite into spans dirtied by scenery, another actor, a projectile or blood.
Nearby spans merge across gaps of up to eight pixels to avoid another SPI
transaction pair. Reptile keeps the original artwork identity in the descriptor
while its recolored pixels come from the resident cache.

Drawing can prepare a new scene after one video field instead of two. Simulation
still advances by elapsed fields, and stage animation/clouds now follow simulation
ticks instead of presentation count. The 16-publication idle profile measures
53.38 updates/sec versus 29.77 before this refactor. This is not a scrolling-combat
or hardware 60 FPS guarantee. Camera movement still triggers a full viewport
redraw; SFA2's wider world framebuffer and assembly Row/Span remain future work.
Moving camera scenes measure 19.09–20.63 updates/sec versus 17.57–19.55 in the
previous published build. Parallax is retained. The changes use 3,740 static SRAM bytes and 61,290 flash
bytes. `check_world.py` verifies clean actors, both buffer histories, movement,
ice-palette invalidation and overlap against an independent pixel compositor.

Set `MK_WSL_DISTRO=Ubuntu` to run BuildActors.ps1's networking tests in that
installed distribution; the default remains Ubuntu-22.04. The alternate distro
was used when Ubuntu-22.04 returned filesystem I/O errors before process startup.

Loading/parallax study: `python tools/study_render_loading.py` builds isolated
variants under `build/render-loading-study/`, leaving the validated build and
launcher ROM unchanged. It compares normal layered scenery, shared camera
offsets for both layers, and a frozen precombined single plane. All retain the
current camera-triggered full redraw. The flattened variant discards animation
and depth and is only a performance experiment, not a gameplay replacement.
The harness checks 16 completed publications per measurement, renderer/audio
errors, and a background pixel row in the flattened variant. Timings are AVR
cycles, not host throughput or physical SD-card measurements.

The first match load (stage 1, normal fighters, resident effects already loaded)
takes 24.28 emulated seconds: combat artwork 14.77, music 6.85, throw artwork
1.89, arena 0.25, and setup 0.51. The arena is about 1% of that wait. The 35 MB
download is not all transferred at match start: the entire 2.46 MB combat bank
is loaded, but only the selected arena. Cold frontend loading separately takes
13.08 seconds including resident effects.

In the forced-pan workload (held fighter poses, camera moved two pixels before
every publication, seven stages), normal layers measure 12.99-16.86 updates/sec,
shared-depth layers 13.02-17.11, and the frozen single plane about 17.27-17.28.
These are different workloads from the scrolling gameplay checks above.
Flattening alone does not reach 30 updates/sec. SFA2 instead retains a 400-pixel
world framebuffer, changes scanline read offsets, and repairs actor/effect
damage with an assembly compositor. That architecture is the next rendering
target; this study does not claim a completed or benchmarked MK port of it.
Loading work should prioritize retaining/reducing combat and music transfers.
Numerical results and experiment hashes: build/render-loading-study/results.json.

Match loading now uses a 552-byte sector ownership map generated from the final
sprite metadata and cross-fighter animation references. Shared data is always
loaded; normal matches request their two fighters, mirrors request one, endurance
adds both opponents, and either side selecting Shang Tsung requests all seven.
Boss fallback poses and Reptile's Scorpion artwork are included. Both sprite
facings keep their original SPI addresses, so rendering does no extra work.
The map is appended after the existing asset sections and staged temporarily in
unused arena-bank space. Existing sprite, audio and movie offsets are unchanged.

`tools/check_fighter_loading.py` checks the real loader without injecting art:
12 normal/mirror/hidden/endurance cases compare every selected byte against the
asset pack and verify every skipped byte remains unchanged. The test records
transfer counts and AVR load timings in `fighter-loading-checks.json`.
Synthetic combat tests that change fighter IDs directly now explicitly use
`Api.fixture_roster()` to supply their test cast; real selection, campaign,
networking and loading tests continue using the game's loader.

Measured Cage/Scorpion combat transfers fall from 2,456,182 to 841,334 bytes.
Total first-match loading falls from 24.28 to 15.25 emulated seconds, with music
unchanged. Other measured normal pairs take 14.13-15.66 seconds; Sub-Zero and
Liu Kang mirrors take 12.65 and 13.20 seconds. Shang still loads the entire bank.
These timings describe the default intro-free package and emulated SD behavior.

Emulator loading speed hints (2026-10-25)
---------------------------------------
RunActors.cmd uses the hint-capable SFA2 emulator bundled as cuzebox-speed.exe.
Loading() already brackets blocking frontend and combat asset transfers with
EMU_HINT_SPEED=1/0, restoring pacing before handling errors or entering play.
Live fatality streaming stays at normal speed. These hardware-safe markers do
not accelerate physical Uzebox hardware or change the game's update rate.

The launcher sets SDL_RENDER_VSYNC=0 in its own environment. Otherwise the
emulator's SDL display wait can keep loading near 60 fields/sec despite a fast
hint. Keep FrameRateLimiter=1 in the emulator: its CPU limiter still paces normal
play. Display vsync is disabled, so display tearing is possible. The existing
cuzebox-sfa2.exe remains available for earlier regression fixtures.

Run python tools/check_speed_hints.py for an isolated A/B check with automatic
flash acceleration disabled. It invalidates only the fast marker in a diagnostic
ROM copy, compares load wall times, then checks normal pacing and loader/audio
error counters. Results and ROM/emulator hashes are in
build/actors/speed-hint-checks.json. The published ROM itself is unchanged.
Campaign, continue overlay and projectile corrections (2026-10-25)
-----------------------------------------------------------------
The selected 160x412 battle plan and shared versus artwork now live in the unused
upper portions of framebuffer banks 61 and 62. Selecting a new match caches them
once; ladder wins no longer reload the entire 1,216,772-byte frontend bank before
the plan. Combat, boss, throw and fatality caches do not overlap these ranges.
ContinueText now waits for a safe SPI window again after composing each glyph
row, before writing it. The earlier wait preceded the expensive glyph loop and
could expire before the write. Continue still retains the defeat scene and the
same opponent's loaded assets.

Liu Kang's seven independent fatality actor captures were regenerated from a
successful native cartwheel/uppercut. The old command capture timed out to a
victory pose. The enhanced source accepts held Block with Down, Back, Up,
Forward, Down; the port accepts this and retains its earlier circle input.
The finisher check now verifies native victim launches, not just agreement with
an asset that could itself be wrong.

Spear and ice blast now use a 20-pixel airborne root cutoff instead of the shared
28-pixel cutoff. This widens the jump-clearance window without changing grounded
freeze/pull timing, projectile travel, or other projectiles. Real jump-input tests
cover both facings. This is a targeted collision refinement, not a claim that all
source hurtboxes and timings are now exact.
Campaign arena progression (2026-10-25)
--------------------------------------
Single-player now selects its arena at each ladder match, starting in Courtyard.
The measured enhanced Genesis reference order is Courtyard, Palace Gates, Warrior
Shrine, Pit, Throne Room, Goro's Lair, Courtyard (mirror), Palace Gates (endurance 1),
Warrior Shrine (endurance 2), then Goro's Lair for endurance 3, Goro and Shang Tsung.
The reference includes the Lair at match six; this is not a late-Lair-only variant.
Continues and endurance handoffs preserve the arena. Versus/network stage selection
is unchanged. Arena selection happens before the existing match loader, with no
additional per-frame rendering pass. All stage writers produce valid arena IDs,
so redundant modulo operations were removed from loading and world preparation.
Native evidence: tools/probe_campaign_arenas.py and build/campaign-arenas/trace.json.
The probe patches health/positions to speed real wins, never stage or ladder RAM.
The match-flow regression checks all 12 arena IDs and resident world bytes.

Pit, fatality playback and combat-art repairs (2026-10-25)
---------------------------------------------------------
The Pit reference inputs now wait until the native FINISH input grace has ended.
The former paired capture showed an ordinary knockdown, not a spike landing.
All seven replacement captures must show a launched victim and a terminal native
Y of at least 600. The port draws its selected winner from the live uppercut
sprite sequence until the measured camera drop (104 or 108 fields), then shows
the fall and spikes. Pit tile decoding borrows the bounds scratch area, so the
winner's row bounds are rebuilt even when its pose is unchanged.

Fatality playback retains elapsed video fields when drawing takes more than six
fields. Previously that case advanced by one field, slowing Kano's larger late
frames several-fold. Matchup finishers remain preloaded in unused combat sectors;
starting or playing a fatality does not read the SD file.

Directional air kicks use the extended native diagonal-kick frame, held until
landing, with both facings. Neutral air kicks retain their original sequence.
Raiden's cast now includes native sprite pieces 4 onward; the previous cutoff of
9 discarded his upper body. These repairs reuse retired Cage extra and Kano
throw image storage; the current strike/paired-throw sequences remain intact.
Health fills and round markers are red, with white empty bars and white borders.
The status rows still omit the arena background.

Reproduce the new captures with tools/capture_reported_fixes.py, then run
export_combat_art_fixes.py after export_directional_jumps.py and export_pit_fixes.py
before export_fatal_cache.py. BuildActors.ps1 includes this ordering. The art
exporter requires the preceding clean export stages, rather than its own output.
Release checks cover all seven Pit victims in both facings, the opening winner
sprite, native spike landings, wall-clock fatality duration, 28 diagonal-kick
framebuffer cases, and both Raiden cast facings. For low disk space, validation
accepts --workers 1; emulator fixtures hard-link their immutable test ROM.


### Rendering cost reduction (2026-10-25)

Camera movement now leaves clean opaque HUD rows alone. Background rows that
need a complete repaint bypass actor, projectile and blood damage calculations,
and scenes without blood skip its old/current rectangle traversal. No artwork,
parallax, simulation timing or raster safety margins were changed. Static SRAM
stays at 3,767 bytes; flash falls from 61,434 to 61,406 bytes.

The fixed 16-publication forced-camera profile rises from 12.94 to 13.99 drawing
updates/sec (8.1%). Idle remains 53.38. Seven moving-combat arena workloads rise
from 18.84–21.19 to 19.94–21.64 updates/sec. These are AVR-cycle emulator
measurements, not a physical-console or sustained 30 FPS claim. The larger next
step is retaining a wider world framebuffer and changing scanout offsets, as
SFA2 does, instead of repainting the viewport on every camera movement.

`python tools/profile_render.py` reports idle and forced-camera costs and checks
renderer/audio error counters. It uses an immutable hard-linked ROM fixture to
avoid another 84 MB copy. Baseline measurements and source are retained under
`build/actors/render-speed-baseline/`.

The boss-command smoke test now waits in simulation fields rather than counting
draw publications: twenty publications in the faster build could end immediately
before Shang's first skull release. Independent exact release, charge, burst
and recovery timing assertions remain in `tools/check_boss_moves.py`.


### Retained scrolling framebuffer (2026-10-25)

Combat now uses two 256-pixel-wide backing buffers while displaying the same
160x128 viewport. Each scanline follows the depth of its opaque/foreground plane.
When all contributing layers move together, the renderer retains their pixels
and repairs exposed edges plus current/previous actor, projectile and blood
damage. Rows with incompatible layer movement or animation still repaint.
The parallax rules, source art, animation clock and simulation remain intact.

The eight HUD rows keep fixed addresses. Pause and Continue copy the visible
viewport into their existing narrow scratch buffer, preserving the defeat scene.
The two backing buffers use 32,768 SPI bytes, ending exactly before the resident
battle-plan and versus caches. Build-time overlap assertions also protect the
directional jump artwork. No additional artwork transfer is required.

Lossless frontend metadata packing makes room in flash: image addresses use
256-byte page indices, menu IDs use bytes, and title IDs/palettes use their
verified sequence rules. The build checks these rules against frontend.json.
Flash is 61,178 bytes and static SRAM is 3,781 bytes. Raster safety margins are
unchanged. Scanout-table publication processes equal-depth runs directly.

The fixed profiler measures 59.06 idle drawing updates/sec and 16.33 under forced
camera movement, versus 53.38 and 13.99 in the preceding build. These are emulated
AVR-cycle measurements of completed drawings, not physical-console measurements
or a sustained 30 Hz claim. `tools/check_world.py` verifies actual scanout
addresses and compares the reconstructed viewport with an independent compositor.
Use `--scroll-only` for its shorter seven-arena rendering check; the full release
check also covers directional kicks, Raiden, reactions and CPU play.

`check_retained_scroll.py` adds 147 independent viewport comparisons with
projectiles, both blood types, banners, camera reversals and both buffer histories.
Fatality timing validation checks every sampled tick against the simulation clock
and requires tick 400 at completion, accounting for the measured delay between
simulation and publication when comparing wall-clock fields.

The full seven-arena movement check measures 20.25-24.76 drawing updates/sec,
versus 19.94-21.64 previously. Courtyard improves from 20.88 to 24.07 and the Throne Room
from 21.64 to 24.76; other arenas gain 0.35-3.98%. Rows with independently moving
layers still require compositing. The full world check reports zero missed video
deadlines and zero audio underflows. Per-arena before/after measurements are in
`build/actors/wide-render-comparison.json`.

## SFA-style rendering and assembly blitter (2026-10-25)

The default build now prioritizes 30 drawing updates/sec: overlapping native
background planes are precomposed, retaining their captured animation phases
and per-row foreground scroll rates. Relative movement between overlapping
planes is simplified. The Pit clouds still move. Use build_actors.py
--native-parallax for the previous separate-plane rendering mode.

Rows without fighters or effects scan directly from resident stage artwork.
A repeated 160-pixel tail lets the scanout read wrapped clouds without copying.
Rows switch back to compositing when a fighter or effect enters them; pause
and Continue capture both types of row. Exposed-edge repair restores scenery
without redundantly running the sprite compositor. WalkSpiBlit uses a flash
mask lookup for a fixed 18-cycle packed-byte loop, with no extra SRAM table.

The full seven-arena moving test measures 36.32-39.50 completed drawings/sec, versus
20.25-24.76 for the preceding retained-buffer build. All seven averages exceed
30; individual publication gaps still reach about 43 ms, so this is not a
claim of locked 30 FPS or a physical-hardware measurement. The publication
gate now rejects this mode if any arena average falls below 30.

The independent compositor checks actual direct/framebuffer scanout addresses,
147 effect/camera-reversal frames, and native animation pixels at the center
camera across all 224 stage/phase combinations. Flash: 60,706 bytes; static
SRAM: 3,807 bytes. The world archive is 227,760 bytes, including wrapped tails.


Reptile opponent bank (2026-10-25)
--------------------------------
Reptile is no longer selectable, including the unlocked roster. Shang morphs
remain limited to the seven regular fighters. Reptile encounters use a regular
player fighter and load REPTILE.DAT in place of Goro/Shang artwork. The bank
contains 183 precolored poses (both facings), a pose directory, and his win
banner: 327,868 bytes within the existing 347,020-byte boss allocation.
Color conversion happens during asset generation, never during combat. The
original Scorpion sprites and bounds remain resident and unchanged, allowing
Scorpion versus Reptile. Normal freezing still uses the shared ice renderer.
The loader rejects unsupported boss/Reptile combinations instead of aliasing
the two mutually exclusive banks. No new secret-encounter trigger is added.
check_reptile.py verifies all 366 precolored facings against source pixels and
costume masks, selection navigation, frozen rendering, and CPU operation.
The moving Scorpion-versus-Reptile emulator test measured 38.61 completed
drawings/sec (an average, not a locked-frame-rate claim). This build uses
60,706 bytes of flash and 3,807 bytes of static SRAM.

Published on uzenet.us as build 3 (2026-10-25). All 29 local regression
suites and three networking suites passed. Public download SHA-256:
c947e373f596d5d8ca100ab60b560cfd57a775b135471359fc977a0268a76a88.
Deployment and download verification: build/actors/deploy-20261025-build3/.


Battle-plan, portrait, and collision corrections (2026-10-25)
-----------------------------------------------------------
The battle-plan heading uses red, and the scroll destination follows the
current ladder match. A separate 200-byte player marker is composited once
into 20 scratch rows; subsequent fields still use direct SPI row pointers.
The marker slot is reserved outside the directional-jump artwork allocation.
Versus portraits crop inside the original selection borders before scaling.
Overlapping airborne bodies now retain 18-pixel horizontal separation until
one fighter clears the other by 32 vertical pixels. Spear victims use an
existing leaning-back knockback drawing while pulled, then loop their native
dizzy frames during the recovery phase. No extra fighter artwork is loaded.
Regression coverage: check_single.py, check_match_flow.py (all ladder stops),
check_body_collision.py (seven fighters, both directions), check_versus.py,
check_dynamics.py (spear timing/art and projectile jump clearance), and
check_pacing.py. The body-collision and versus checks are publication gates.
This candidate is local; the public build 3 remains unchanged.

All six listed regression suites passed for local candidate 2eced49f10cc3598fe4aa0d319a49059361c9fcc4ade98057f7a582eed7f9775.
No audio underflows or missed video deadlines were reported.


Combat and presentation follow-up (2026-10-25)
--------------------------------------------
The title selection uses a white outline over black. Continue digits are
rendered at twice the previous size, centered over the retained defeat frame.
The glyph masks and four native endurance flame frames share an 8,210-byte
presentation cache in the final 10,000 bytes of SPI RAM, beyond fatality scratch.
Normal combat rendering does not read this cache. refresh_frontend.py preserves
jump payloads and rolls back generated files if an export fails.

fix_projectile_art.py replaces the Sub-Zero, Liu Kang, and Scorpion projectile
payloads in place. Scorpion's former tile selection incorrectly included a foot.
Native sprite tops are used with the cache's transparent padding. Ice release
remains at the measured action tick 27. probe_refreeze.py reproduces native
DOUBLE ICE BACKFIRE: a second freeze releases the victim and freezes the caster;
the runtime holds the caster's actual drawing for the 202-field freeze.

Round state 11 waits for lethal knockback to land and its ending animation to
complete before starting the full 240-field FINISH window. This preserves the
uppercut flight instead of clearing its launch height at lethal contact.

Pit cache entries now separate tiled camera backgrounds from transparent victim
sprites. Victims are positioned relative to the live match root; the winner
stays at the live root and disappears when the descending camera begins, at
field 80. The background camera sequence is still captured reference artwork;
this is not a fully procedural Pit camera. The native endurance disappearance
flame replaces the previously invisible first-opponent transition.

Validation: check_presentation_fixes.py covers backfire, frozen-pose retention,
and all four flame drawings; check_finish_transition.py checks completed lethal
launches and full FINISH duration; check_finishers.py --pit-only checks all
victims/facings and CPU Pit use; check_fatal_cache.py checks all 70 resident
bundles. check_match_flow.py checks the enlarged countdown against every output
pixel and all campaign stops. check_world.py and check_dynamics.py verify the
projectile renderer and travel/recovery rules. The public ROM remains build 3.

Final candidate 53499cd459f0bc91ae8ff29e0b29322b9cefa931a6e58b32c54c149e857d16b2 passed the expanded presentation check: 12 projectile pixel cases, 27-tick ice release in both directions, 202-field backfire, and four aligned flame drawings. Other regression runs and their exact ROM revisions are recorded in build/actors/combat-presentation-validation.json. Arena averages were 36.64–39.81 drawings/sec in the emulator; this is not a locked-rate or hardware result.


Fatality lighting and boss results (2026-10-25)
----------------------------------------------
Fatality scenery is recolored to the nearest existing palette entries at 40%
intensity before actor composition. The 16-byte flash map adds no background
assets, SPI allocation, or file reads. Pit scenery is remapped before its
separate victim layer; ordinary fatality actors and the HUD retain their colors.
This is a fixed darkening approximation, not the original fade curve.

Goro and Shang victims bypass FINISH because the existing sprite scripts do not
support boss bodies. A final campaign victory now holds the retained scene with
TOURNAMENT VICTOR / PRESS START until a fresh Start press. This is a compact
completion card; character-specific original ending scenes remain unimplemented.

The saved skull-contact-reference.json native traces show skull damage through
block, so this behavior remains unchanged. check_boss_results.py exercises both
bosses, both winners and damage values 0/1/35, verifies flawless eligibility and
result banners, and checks the no-load completion hold. The reported false
flawless result has not yet been reproduced; it is not claimed fixed.

This candidate uses 61,360 flash bytes and 3,807 static SRAM bytes. Asset sizes
are unchanged. Repeated menu field waits share a helper to keep the new behavior
inside the ROM budget. No new combat frame-rate measurement or hardware test
has been performed. Local only; the public ROM is unchanged.


Local boss, versus and floor revision (2026-10-26)
------------------------------------------------
Shang's offline AI now alternates regular-fighter forms and his own form using
its existing cooldown. All seven morph banks were already loaded, so morphs do
not read the SD card. Defeated Shang reverts to his own body; both bosses retain
the final downed frame throughout result states. Before continue or campaign
completion, one resident scene is drawn without the departing alternating-row
banner. This removes the smeared middle message without loading a new screen.
The compact completion card remains; original character endings are not added.
Skull block behavior is unchanged: saved enhanced Genesis native captures show
hits through block. This is not a new arcade-parity claim.

Fresh versus selection exposes both cursors immediately and processes each
controller independently. Either player can confirm first; a confirmed fighter
stays locked until that player's B press. P1 cannot confirm P2. Only the losing
player can accept a versus continue. A late challenger retains P1's existing
confirmed fighter. Online character selection retains its single-local-player
flow.

The bottom fourteen arena rows now use 1x through 2x camera rates in the existing
single-plane renderer. No background bytes or extra layers are added. Rows
faster than 1x use bounded retained-buffer offsets and redraw occupied spans on
camera movement, avoiding reads/writes across the 256-pixel buffer-row limit.
Scorpion's rope attaches to the forward hand and trailing spear edge for each
facing; it is omitted while that edge is still behind the hand during release.
These are compact presentation refinements, not newly measured native timings.

Menu IDs and fatality bundle offsets now share the existing SPI presentation
cache. Repeated title-page metadata is deduplicated, and streaming audio retains
only the three music entries it uses. The local candidate uses 61,278 bytes of
flash and 3,721 bytes of static SRAM. The integrated validator/publisher requires
reported-issues and casts checks, including simultaneous selection, independent
continue ownership, CPU morphs, boss result poses and spear rendering.

Seven-arena emulator measurements with this renderer were 37.34-40.44 drawings
per second; 147 retained-frame comparisons passed across camera reversals and
effects. Check exact tested ROM hashes in reported-issues-validation.json.
This is a local candidate, not a published release or a hardware measurement.
The complete release suite and live network sessions have not been repeated.


## SFA2 assembly renderer pass (build 8, 2026-10-26)

The default single-plane build now uses actor_video/compositor.S for sprite
clipping/addressing, two-buffer dirty intervals, and occupied-row bounds,
adapted from SFA2/fifo_display/compositor.s. Prepare scans only the occupied
vertical interval and the previous destination buffer's interval. Special-pose
metadata is cached per fighter; background addresses are cached once per row;
empty projectile histories avoid unnecessary bounds work. MK_ASM_SPAN=0 retains
the C reference path (compile checked). Native parallax defaults to that path.
The original raster scheduling margins remain in place.

Local ROM SHA-256: 0df3376b8aa28a9e3780fe26469a573b6e7abc208d4783113128537726a3c07f.
Flash: 61,386 bytes; static SRAM: 3,746 bytes; stack headroom: 350 bytes.
The asset archive is unchanged at 38,307,727 bytes. Uzenet remains enabled.
This pass was published as build 8 on 2026-10-26.

AVR-cycle measurements on this ROM:
- profile_render.py: forced pan 43.586 draws/sec, versus 36.925 before this pass
  (about 18% faster); held-position throughput approximately 60.
- profile_gameplay.py: walk/idle 58.818 draws/sec; walking and attacks 54.273.
- check_world.py --scroll-only: seven-stage averages 44.144-48.617 draws/sec.
These are measured scenario averages, not a locked 60 FPS claim. A fresh SFA2
Ryu benchmark measured 59.81 draws/sec with 118 scanout rows; MK uses 128 rows
and different gameplay workloads, so this is not an identical-workload comparison.

Nine targeted suites passed (sfa-render-validation.json): profile, Goro soak,
finishers, seven-stage scrolling, retained effects, recovery rendering, casts,
rollback state, and presentation fixes. This includes 36 Goro jump/stomp cases,
3,840 further Goro stress fields, and 147 retained-effect/camera-reversal frames.
The tested scenarios reported no missed video deadlines or audio underruns;
Goro's stack guard remained intact. No physical hardware was connected.

Experiments are retained under build/actors for future profiling. A larger
physical-row retention port regressed the forced-pan benchmark. Smaller raster
margins caused a Goro video deadline miss and were rejected. Additional assembly
background/writeback and span-merge changes improved forced-pan throughput by
less than 1%, so the simpler validated renderer was kept.


### Local renderer optimization after build 8 (2026-10-26)

The scanout table consumes direct-row bits sequentially instead of rebuilding a variable mask and bank address for each row. Retained camera offsets use equivalent unsigned arithmetic, verified for all 1,280 camera/rate inputs including signed rounding left of center. The assembly compositor restores its saved registers before tail-calling the overlay/writeback adapters, reducing nested stack use. Raster exclusion margins are unchanged.

AVR-cycle profile: held-position 60.062 draws/sec; forced camera scrolling 43.788 draws/sec versus build 8 at 43.586 (0.46% faster). Scanout-table CPU samples fell from 156,635 to 99,062 cycles across the scrolling profile (36.8%). This is a small overall improvement, not a claim of locked 60 FPS. Flash is 61,358 bytes (28 fewer); static SRAM remains 3,746 bytes. No art or asset data changed. Local ROM SHA-256: 5dda2c486e6c7e9ce94ae793bdb1495e4a73d286fb2a91728ace6e567d616d55. Not published. Profiling and validation logs are in build/actors/optimization-next/.

Validation passed for the exact local ROM: seven-arena pixel/scanout comparisons, actor overlap history, all 36 Goro jump/stomp cases plus 3,840-field combat soak with stack guards, and pause/audio menu tests (8,192 cached pause pixels, both controllers, resume/select/quit). Zero video deadline misses or reported audio underflows. See build/actors/optimization-next/validation.json.

Final gameplay profiles: walk/idle 59.067 draws/sec (build 8: 58.818); walk/attacks 54.587 draws/sec (build 8: 54.273). Both had zero missed deadlines and audio underflows.


### Local bounds and animation optimization (2026-10-27)

Sprite bounds translation/clipping now uses a register-only AVR assembly loop with no per-edge calls. Empty rows and signed offscreen coordinates retain the previous C behavior; the C fallback remains available. Background animation phase differences are cached once per destination-buffer preparation, avoiding repeated program-memory reads per damaged row. The span merge decision uses byte-sized comparisons with the original 8-pixel gap. A tested 16-pixel gap produced no meaningful gain and was not retained. Raster margins, artwork, and game logic are unchanged.

Compared with the preceding local revision, forced-camera rendering increased from 43.788 to 43.959 draws/sec, and walk/attacks from 54.587 to 55.221. Walk/idle remains approximately 59.06 and held-position approximately 60.06. These averages do not establish locked 60 FPS. Flash: 61,344 bytes (14 fewer); static SRAM: 3,747 bytes (one additional animation cache byte). Assets are unchanged.

Exact-ROM validation passed: 720 AVR clipping cases with buffer guards, seven scrolling arena pixel comparisons, 147 framebuffer comparisons for effects and reversed camera movement across both buffers, and all 36 Goro jump/stomp cases plus the 3,840-field combat soak. No video deadline misses or reported audio underflows. The new clip check is included in validation and publication gates when the assembly symbol is present. Evidence: build/actors/transfer-opt/validation.json. SHA-256: 50538c2d09392a7617c0ce4e909d207e44532e38177fac231b3b22b48c5a804f. This revision is local and not published.


### Local bounds-buffer optimization (2026-10-27)

Frame preparation clears only rows outside the incoming sprite interval; SPI reads overwrite all bounds inside that interval. Fully invisible actors still clear all 116 rows. ClearBounds uses an AVR pair-store loop, including a safe zero-row path. CopyBounds uses eight-byte blocks for the 232-byte actor history and copies both 464-byte histories together at presentation. The C fallback retains the same operations. Artwork, gameplay, raster margins, and asset data are unchanged.

Compared with the preceding local revision, forced-camera throughput increased from 43.959 to 44.154 draws/sec, walk/attacks from 55.221 to 55.536, and walk/idle from 59.064 to 59.564. Held-position throughput remains approximately 60.06. These are scenario averages, not locked 60 FPS. Flash: 61,414 bytes (70 additional); SRAM remains 3,747 bytes.

Validation passed for the exact ROM: 720 clipping cases, all 117 clear-row counts, guarded copy sizes 8/232/464 bytes with source preservation, seven-arena framebuffer comparisons, 28 directional kick cases, two Raiden casts, 14 directional jumps, 14 hit reactions, all seven fighters in both recovery paths, three CPU difficulty smoke tests, and 36 Goro jump/stomp cases plus the 3,840-field combat soak. No reported video deadline misses or audio underflows. The helper fixture now chunks memory writes and verifies the written count because the emulator caps writes at 256 bytes.

Evidence: build/actors/bounds-clear-opt/validation.json. Local ROM SHA-256: ebd208463202cd1ca62b70ee62a3bb29a24e9fa66cb2f10da203b3d7f454bebc. Not published.


### Local effect-bound cache optimization (2026-10-27)

Blood and projectile repair checks cache their activity once during frame preparation, including the previous contents of the destination buffer. Each damaged row reads the cached flag instead of repeating volatile state reads and buffer-history indexing. This preserves erasure of effects that have disappeared. Flash: 61,416 bytes (two additional); static SRAM: 3,749 bytes (two additional).

The exact previous ROM was reproduced byte-for-byte for a matched 64-draw AVR-cycle comparison. Forced-camera throughput rose from 44.719 to 45.220 draws/sec (1.12%). Held-position throughput remained approximately 60.06. Walk/attack throughput measured 55.534 and walk/idle 59.565, essentially the preceding results. The initial 16-draw scrolling sample suggested a larger improvement; the longer matched result is the reported comparison. profile_render.py now accepts --draws and --build-dir for reproducible comparisons of isolated ROMs.

Targeted validation passed for the exact final ROM: 147 framebuffer comparisons for effects and reversed camera movement across both buffers in all seven arenas, current casting and spear cleanup comparisons, and 36 Goro jump/stomp cases plus the 3,840-field combat soak with stack guards. No reported video deadline misses or audio underflows. The exploratory legacy check_blood.py fixture still compares against obsolete fixed-background artwork and was not counted; its temporary syntax edit was reverted. Current retained-scroll and casts suites supply renderer comparisons.

Evidence: build/actors/overlay-cache-opt/validation.json, with byte-matched baseline/candidate ROMs and longer profiles in baseline-long/ and candidate-long/. Final SHA-256: 9aa0f500cdb0deaf3e302bcf9c4be885741a46aa67dc6b0b28aa09311f985fa0. This revision is local and not published.


### Local span-register and occupied-row optimization (2026-10-27)

The AVR span compositor uses call-clobbered registers for temporary clipping endpoints and byte counts, removing three saved registers per span invocation. Its descriptor pointer advances by one DrawStamp after each actor instead of being recalculated, and the second actor bounds address uses a constant offset. The actor-range routine searches for the first occupied row from the top and the last from the bottom, avoiding a full sweep through rows inside the occupied interval. Its empty-range result and exact row endpoints are preserved.

Matched 64-draw AVR-cycle scrolling throughput increased from 45.220 to 45.709 draws/sec (1.08%). Walk/attacks increased from 55.534 to 56.166; walk/idle remained approximately 59.56. These are scenario averages, not locked 60 FPS. The register-only intermediate candidate measured 45.370 scrolling and 55.849 walk/attacks; both changes were retained. Final flash: 61,426 bytes (10 additional overall); static SRAM remains 3,749 bytes. The span routine saves three fewer stack bytes per invocation.

Exact-ROM validation passed: 298 occupied-row patterns, including every possible single row for either actor, empty and fully clipped bounds, and deterministic mixed patterns; 720 clipping cases; 117 clear counts; guarded history-copy sizes; seven-arena scrolling with frozen and overlapping actors; 147 effect-restoration framebuffer comparisons across both histories; all seven fighters in both recovery paths; and 36 Goro jump/stomp cases plus the 3,840-field combat soak. No reported video deadline misses, audio underflows, or stack-guard damage.

Evidence: build/actors/span-register-opt/validation.json. Final SHA-256: 1f94b6d0fa0513fa699e00339e6837cd76975c1e9355e673e41b60656c293ac2. This revision is local and not published.


### Local damage-interval register optimization (2026-10-27)

RowDamage keeps interval/index state in call-clobbered registers and saves only the signed scroll delta, removing seven saved registers. The internal actor address helper uses a conditional constant offset. Signed clipping now checks the high byte of both shifted endpoints: sums such as 160 + 96 clamp at the right edge rather than wrapping to zero. This matches the C interval-union semantics at large camera changes. The AVR zero register is restored before the C tail exit.

The matched 64-draw scrolling profile rose from 45.709 to 46.276 draws/sec (1.24%). Walk/attacks rose from 56.166 to 56.481; walk/idle rose from 59.564 to 59.814. These are scenario averages, not locked 60 FPS. Flash: 61,402 bytes (24 fewer); static SRAM remains 3,749 bytes.

Targeted exact-ROM validation passed: 248 direct AVR interval-union cases including both buffers, dirty/valid flags, signed extremes, outside actor rows, empty current sprites, positive 256 clipping, saved-delta preservation, and zero-register restoration; all bounds helper cases; seven-arena scrolling including ice and overlap; 147 effect-restoration framebuffer comparisons; and all 36 Goro jump/stomp cases plus the 3,840-field combat soak. No reported video deadline misses, audio underflows, or stack-guard damage. The direct damage test is now included in release gates whenever RowDamage is present.

SRAM-only helper fixtures now stop at a private main-entry trampoline after C startup, avoiding art loading. Initial parallel full-game tests timed out during startup under shared host load; serial retries passed. MK_EMULATOR_WAIT_SECONDS can extend the debugger wall-clock wait (default remains 120 seconds); final loaded-scene regressions used 300 seconds while preserving their AVR timing assertions.

Evidence: build/actors/damage-register-opt/validation.json. Final SHA-256: 2f36001136a347ae99c7c0fa652b2c2e4cb035784f1347cb92dc9d933cdb4d51. This revision is local and not published.


### Local diagonal jump-kick impact refinement (2026-10-31)

Measured the enhanced v2.6 reference across seven attackers, three jump directions, and 27 late-entry times (567 trials). All fourteen diagonal attacker/direction combinations show the common return-PC  contact wait with a maximum of seven process ticks and constant vertical position. Vertical kicks do not show that wait in these captures. Raw late-entry limits vary with the jump arc and input phase, so these captures must not be treated as one universal active-hit cutoff.

Successful diagonal jump kicks now hold movement-arc advancement using the existing rollback-saved contact counter. The initial counter of four was too short for the 60 Hz simulation; the November 1 refinement below supersedes it. The victim continues its measured knockdown trajectory. Blocks, misses, and vertical kicks do not acquire this new pause. Horizontal contact motion and exact active-hit windows remain unfinished. No new state or asset bytes are needed.

Targeted exact-ROM validation passed: 28 diagonal contact cases across all fighters, directions, and facings; 21 vertical/block/miss exclusions; close-special contact rules; finish transitions and lethal landing; snapshot/CRC/corrected-replay rollback; and all 36 Goro jump/stomp cases plus the 3,840-field guarded combat soak. The scripted walk/attack profile remains 56.48 draws/sec and walk/idle 59.81, with no missed deadlines or audio underflows. The new air-kick-hold regression is included in release gates.

Flash: 61,434 bytes (32 additional); static SRAM remains 3,749 bytes. Reference probe: tools/probe_air_kick_windows.py. AVR check: tools/check_air_kick_hold.py. Evidence: build/actors/jump-window-opt/validation.json. Final SHA-256: 5378470762db3ab0c45fdf6d714bff3a1f17e595503aea13843daa90fdda3b17. This revision is local and not published.

### Local diagonal jump-kick block and travel refinement (2026-10-31)

The follow-up native probe (`tools/probe_air_kick_motion.py`) measures all seven
fighters in both directions on hit, block and miss: 42 controlled trials. Direct
actor velocity reads confirm that diagonal kick contact clears horizontal and
vertical velocity; horizontal velocity stays zero through landing. Both hit and
block use the seven-process-tick attacker wait. Blocking takes six native health
points in the supplied enhanced Genesis reference (five on the scaled life bar).

The port now applies the existing contact pause on standing block as well as hit,
stops horizontal jump travel after contact, and applies measured block damage
through the shared fractional health scaler. Misses and vertical kicks retain
their existing behavior. The earlier revision's exclusion of blocked kicks from
the pause is superseded. No new RAM or asset bytes are used.

This does not yet reproduce the native post-contact falling trajectory: the port
still resumes its sampled jump arc after the pause. Exact airborne hit windows
and source scheduler phase remain open. These are local, unpublished changes.

The additional accuracy rules fit at 61,438 flash bytes (four more than the
previous local revision), with static SRAM unchanged at 3,749 bytes. Reusing a
single fractional-damage routine offsets the added hit/block logic. Current
scripted profiles measure 56.482 walk/attack and 59.813 walk/idle draws/sec,
with no missed video deadlines or audio underflows.

Regression coverage includes 56 diagonal hit/block cases across every fighter,
direction and facing, plus 14 vertical/miss exclusions; close-strike rules; ring
chip and chip KO; finish transitions; rollback snapshots and corrected replay;
and throw/projectile/freeze/spear dynamics. Evidence for this revision is saved
in build/actors/air-contact-opt/validation.json.

The 36 Goro jump/stomp cases and 3,840-field guarded combat soak also passed.
Final local ROM SHA-256: 279912b54f8ac92e918ce459cf1bd72fab22278cddeb38deeda5d5514311018d.

### Local jump-kick contact fall and assembly movement (2026-11-01)

Diagonal kick contact now restarts the attacker fall at zero vertical velocity,
with measured native gravity $9000 (9/16 source pixel per physics step squared).
At vertical scale 4/7, cumulative displacement is 9*n*(n+1)/56 pixels. A small
rounded delta table updates the cached jump height and reaches the ground without
resuming the pre-contact jump velocity. Existing rollback-saved movement cursor
state selects this path; no RAM or asset data is added. Horizontal motion stays
stopped, while the victim continues its independent knockdown trajectory.

The prior four-tick impact pause was based on an incorrect 30 Hz assumption.
Advance actually catches up one Simulation call per 60 Hz video field. The native
seven-process-tick contact wait occupies eight or nine video fields in all 28
measured hit/block cases. The port now uses eight fields. Exact scheduler phase
can still differ by one field, and rounded heights can differ by one scaled pixel.
Airborne active-hit windows and post-contact sprite/landing phase remain open.

MovementAction, MoveFraction, WalkMove and MovementPose now use AVR assembly with
call-clobbered registers and enabled interrupts. The walk hold masks, Q4 speeds,
cache phase selection, clipping and endurance coordinate rules are preserved.
The helper regression compares 1,056 cases against recorded execution of the
previous C routines: 48 movement actions, 128 fractional moves, 560 walk phases
and 320 normal animation-boundary decisions, with ABI register checks.

The new contact fall matches 28 raw native height traces within one scaled pixel.
Normal walking, jumping, strike timing and contact boundaries pass the complete
native-physics regression; rollback snapshots and corrected replay also pass.
Scripted walk/attack drawing remains 56.482 draws/sec and walk/idle 59.813, with
no missed video deadlines or audio underflows. Flash is 61,440 bytes, static SRAM
3,749 bytes, and assets 38,307,727 bytes. This revision is local and unpublished.

All 36 Goro jump/stomp cases and the 3,840-field guarded combat soak passed.
Interrupted contact falls allow a fresh jump, and contact-fall winners land
before posing. The movement-helper check is included in release gates.
Evidence: build/actors/air-fall-opt/validation.json. Final local ROM SHA-256: 476441c3c5d4be3321155cf884b2b8aac480f7c8937d6343da0d34aa6a31bee8.

### Local diagonal kick windows and landing recovery (2026-11-01)

Fixed-altitude native probes separate contact timing from the jump trajectory:
seven fighters, both directions, both kick buttons, three input phases, and
sixteen target-entry delays (1,344 trials). Holding the native root at Y=80
and zeroing vertical speed until contact lets late targets enter without the
fighter reaching the floor first. Native collision-check countdown runs from
16 to zero, independently verified in the miss traces.

Diagonal kick windows now use the measured median video-field boundaries,
instead of the generic 6..18 window. Cage, Sub-Zero, Raiden and Scorpion use
8..25, Kano 7..24, Sonya 8..24, and Liu Kang 7..25. Grounded kick frames cannot
make contact. Each median boundary is within one field of all captured input
phases. This is not exact native task scheduling: skipped collision-check fields
and individual input phases still differ. Vertical kick timing is unchanged.

After contact-fall touchdown, the kick pose remains for three grounded recovery
fields before controls return. Holding Up cannot skip those fields and starts
a fresh jump when recovery ends. The native landing wait is three process ticks
and occupies three or four video fields; the port uses three. Existing sprite
art and rollback state are reused. Startup artwork remains a future refinement.

Removed the unused edge-input argument and calculation for MovementInput. The
BackHeld joypad/root comparison now uses compact AVR assembly, while the existing
walking direction selection is preserved. A rejected walking micro-optimization
was caught by both differential and native-physics checks and reverted.
No new RAM or asset bytes are required. This revision is local and unpublished.

Targeted AVR coverage includes 112 first/last contact boundaries, seven grounded
kick exclusions, 56 hit/block landing recoveries, held-Up landing lock, interrupted
falls, grounded victories, 28 native fall curves, and 1,136 helper comparisons
including both pads' Back input. The free-flight crossover fixture keeps its
target in captured knockdown recovery so a valid late contact cannot alter the
trajectory being checked; separate contact tests exercise the changed windows.

Goro's 36 jump/stomp cases and 3,840-field guarded combat soak pass. Scripted
walk/attack drawing is 56.482 draws/sec and walk/idle 59.813, without missed video
deadlines or audio underflows. Flash is 61,440 bytes and static SRAM 3,749 bytes.
The 38,307,727-byte asset payload is byte-identical to the previous local build.

Full native-physics pacing and the isolated crossover traces also pass on the
final ROM. Rollback snapshots and corrected replay pass. Evidence:
build/actors/air-landing-opt/validation.json. Final local ROM SHA-256: 998c3f0d4ac8c74d3cc1b166b6729359bb792da17ea66c1fe139b9b508fe8f34.


### Local diagonal jump-kick startup artwork (2026-11-01)

Diagonal kicks now retain the current rolling-jump pose through their startup,
then show the measured preparation and extended-kick frames for each fighter.
The source is the supplied Genesis enhanced v2.6 reference, not the arcade ROM.
Both native kick buttons share this animation. Captures verify that their
silhouettes match across the first sixteen video fields. Initial jump frames
use a sentinel for the live movement pose, preserving forward/backward jump
phase instead of snapping the fighter into a captured movie position.

Eight preparation silhouettes and seven corrected final silhouettes use 23,826
bytes inside retired generic-throw image storage. The actual paired throw stream
is unchanged, as are the movement table and 1,118 other image descriptors and
payloads. Descriptor count and the 2,456,182-byte combat blob stay fixed. Rebuilt
Reptile art and load metadata make the complete asset pack 6,827 bytes smaller:
38,300,900 bytes. No additional static SRAM is required.

The hit-reaction cache now also holds sixteen startup tokens per fighter. Its
700 bytes fit within one SPI bank, and the complete effects cache occupies 9,974
of its reserved 10,000 bytes. The HitPose address calculation now uses the known
bank and 16-bit offset, keeping flash at 61,432 bytes. Static SRAM is 3,749 bytes
and the existing stack-headroom metric is 347 bytes. Native reaction indices
and rollback state are unchanged.

The final-ROM AVR checks pass 308 startup lookups, all 175 original reaction
lookups, and 28 fighter/facing/direction framebuffer comparisons. Contact windows,
impact/fall/landing recovery, paired throws, fighter loading, Reptile recoloring,
pause/audio, Goro jump/stomp and guarded soak, and rollback replay also pass.
Scripted walk/attacks measure 56.482 draws/sec and walk/idle 59.813, unchanged
from the previous build, with no missed video deadlines or audio underflows.
These are emulator AVR-cycle measurements, not hardware measurements.

The asset refinement tools are tools/capture_air_kick_startup.py followed by
tools/pack_air_kick_startup.py, before the normal cache/build pipeline. The packer
uses the preserved startup-opt/baseline inputs and native capture directories.
Exact native process scheduling and collision phases remain open; this change
does not claim complete gameplay parity. This revision is local and unpublished.
Evidence: build/actors/startup-opt/validation.json.
Final local ROM SHA-256: 78c63881d464d2eb14c0eeef69a673dbf13e88efb7d3478dbd21a2a596a2ed75.


### Local projectile chip and combat sound routing (2026-11-01)

Standing-block projectile chip now uses measured native health units with the
existing fractional scaler: Cage, Kano, Sonya, Raiden and Liu Kang deal 5/120,
Sub-Zero deals zero, and Scorpion deals 2/120. The previous generic one-point
fallback understated most projectiles, chipped on blocked ice, and prevented
lethal chip. Fresh controller-driven Genesis enhanced v2.6 probes cover seven
fighters, three input phases, and full/one remaining health (42 trials). They
verify actual projectile velocity, including the recovered Sonya ring command
and Kano's held-Block command. Boss projectile chip rules are unchanged.

Combat impacts now use the defender's effect lane, following SFA2's contact
routing. Projectiles and rushing specials use the caster's lane. Scorpion's
GET OVER HERE request now uses his lane while the spear impact uses the victim's,
instead of replacing the impact request in the same field. Paired throws and
Goro's grab impacts use their victim's lane too. This lets casting sounds and
impacts coexist within the existing two effect lanes.

Announcer classification now covers the actual name/win/round announcement range
and FATALITY. Higher-numbered casting effects are no longer mistaken for speech.
Real announcer speech retains its protected lane and queued next announcement;
normal casting effects remain interruptible. Deferred rollback simulation still
records sound requests without driving the mixer. No new clips or SRAM are used.
Shared playback code and a non-inlined classifier keep flash at 61,428 bytes,
four bytes below the previous build. Static SRAM remains 3,749 bytes.

The new combat-sound release gate verifies 112 consecutive fractional-chip
checks, lethal chip and ice exclusions on both players, 84 release/rush timing
boundaries, hit/block/miss and duplicate suppression, fourteen paired throw
sound sequences, ten Goro grab phases, spear voice/impact overlap, silent replay,
announcer priority, and actual selected-stream bytes. The live menu/audio test
plays all forty mapped effects and verifies output, with no audio underruns.
The three-lane mixer passes 864 paths and exact stream decoding; dynamics,
rollback state/replay, fourteen lethal finishing transitions, 36 Goro jump/stomp
cases, and the 3,840-field guarded combat soak also pass on the final ROM.

Scripted walk/attacks remain 56.482 draws/sec and walk/idle 59.813, without missed
video deadlines or audio underflows. The 38,300,900-byte asset payload and audio
bank are byte-identical to the previous build. Uzenet remains enabled.
These are emulator measurements; no hardware is connected.

Regenerate the measured chip header with tools/probe_shot_blocks.py followed by
tools/export_shot_blocks.py before building. Block-specific and boss casting
sample mappings, additional movement/landing/victim voice cues, exact native
audio scheduling and global collision scheduling remain unfinished. This is a
targeted local revision, not a full release or complete gameplay parity claim.
It is unpublished. Evidence: build/actors/sound-events-opt/validation.json.
Final local ROM SHA-256: 175716cc309ff85359d7e527360a9952a14e02648d4fc1b332cedcc1315dbc6d.


### Local takeoff, exertion and touchdown cues (2026-11-01)

Added nine supplied recordings for male/Sonya/Liu Kang takeoff voices,
fighter exertions on fresh punches and kicks, and airborne knockdown touchdown.
Jump cues occur at first positive jump height, after preparation, rather than
when Up is pressed. Held attacks and jump preparation interrupted by a hit do
not retrigger them. Goro and unmorphed Shang are excluded from regular-fighter
exertion voices. Body impacts follow positive-to-zero launch-height transitions,
including captured recovery and skull-flight trajectories, with no placeholder
impact on the first captured recovery frame.

Mappings use the enhanced Genesis ROM's signed PCM table and observed requests.
Waveform matching against the supplied MP3 recordings identifies the clips,
including cropped native excerpts. Correlations range from 0.888 to 0.993.
Unpatched captures and an extraction-only request logger agree on all recorded
actor/sound fields over 9,625 fields. The logger records base and instrumented
ROM hashes and checked patches; the supplied ROM is never modified. No native
PCM is installed in the Uzebox game. This confirms sample identity against our
reference, not the recordings' provenance from any particular arcade ROM dump.
The verified export manifest is tools/audio_cues.json.

Sound descriptors now occupy 432 bytes in the resident audio bank instead of
program flash. The 17,764-byte combat cue bank reuses menu-music space, with
explicit bounds against boss/Reptile art, all four endurance throw caches and
punch/reaction storage. It loads with the existing match assets; triggering a
cue performs no SD access. Returning to menus restores the existing music bank.
Arena RAM placement now follows the actual stage-audio endpoint, preventing
an overlap when audio grows. All 45 previous audio clips retain identical
encoded bytes, and every non-audio asset byte is unchanged.

The movable 256-byte blend-mask lookup now fills padding before the aligned
mixer tables. Its lookup instructions and bytes are unchanged. The final build
uses 61,398 flash bytes (30 fewer than the previous build) and 3,749 static SRAM
bytes. Asset size is 38,319,096 bytes, an increase of 18,196 bytes for the nine
cues and descriptor table. Uzenet remains enabled with unchanged snapshot size.

Final-ROM checks pass 42 player/direction takeoff cases, 56 exertion cases,
49 descriptor-backed effect streams and live playback of all 49 effects.
All twelve normal/boss/Reptile/endurance loader cases verify the new sound bank
and descriptor table without damaging fighter or fatality caches. All 21 native
knockdown recovery curves retain their heights/durations and produce one floor
impact at touchdown. Pixel comparisons, 864 mixer paths, exact stream decoding,
112 corrected rollback windows, all fourteen lethal finishing transitions, and
Goro's 36 jump/stomp cases plus 3,840-field guarded soak also pass.

Scripted combat drawing measures 55.847 draws/sec (previously 56.482), while
walk/idle remains 59.813, with no missed video deadlines or audio underflows.
These are emulator AVR-cycle measurements, not hardware measurements. Distinct
block and boss casting mappings, victim reaction voices, exact native audio
priority and global collision scheduling remain unfinished. This revision is
local and unpublished; targeted evidence is build/actors/audio-cues-opt/validation.json.
Final local ROM SHA-256: 35969dafd7750666171d743dff0caf3f817bf7a0f6b40be76f3914062a8a5d07.


### Local boss casting and skull impact audio (2026-11-01)

Goro now makes one casting roar at the start of his projectile action, instead
of playing Kano's knife sound at release. Shang makes one startup casting cue
per two-, three- or four-skull burst, instead of playing Cage's projectile clip
on every release. The cue uses video field 12, the median of observed 11..13
fields; Goro's request occurs at field zero. Existing release, charge, collision
and recovery timing is preserved. Skull contact now uses its measured impact
clip, keyed by persistent projectile identity so it remains correct after morphs.
Morphed fighters and Reptile retain their normal projectile effects.

Unpatched and instrumented boss runs agree on all recorded actor/sound fields
for 1,080 fields across hit, held-block and miss setups. Goro's roar matches the
supplied mk1-00400 recording at 0.992 waveform correlation. The skull impact
matches mk1-00155 at 0.942, despite the supplied archive's 'unused' directory.
Shang's native casting sample has no reliable match in the supplied recordings.
That single cue is extracted from the user's enhanced Genesis reference ROM,
with its ROM hash, address, length and raw PCM hash recorded, and converted to
the existing ADPCM2 format. It is the only direct native PCM cue; this revision
does not claim an arcade-exact source for it. Normal audio export uses the
tracked tools/audio_cues.json manifest. To regenerate mappings, run the base
cue analysis/export first, then tools/export_boss_audio.py, then export_audio.py.

The three cues add 16,692 encoded bytes, and resident sound descriptors add
24 bytes. They fit the existing combat-only menu-music overlay: the cue bank
ends at 2,784,920, below punch/reaction storage at 2,795,000. All 54 previous audio
clips retain identical encoded bytes, and all non-audio asset bytes are unchanged.
There is no SD access when casting or hitting. Static SRAM remains 3,749 bytes
and rollback snapshots remain 203 bytes. Uzenet remains enabled.

BackHeld and MovementAction now occupy otherwise unused flash ahead of the
aligned mixer LUTs. Their 84 opcode bytes are identical to the previous build;
all 1,136 C-reference/helper cases pass. This recovers room for the event logic
without changing helper instructions or timing. Final flash is 61,402 bytes,
four bytes above the previous build, with 38 bytes free. Assets total 38,335,812.

Final-ROM checks pass eight boss burst/controller sound sequences, four skull
impact/morph cases, normal morphed casting, all 52 descriptor-backed effect
streams and live effect playback, all twelve match-loader/cache cases, native
boss release/recovery/collision checks, 864 mixer paths, exact stream decoding,
and rollback snapshots and corrected replay. Scripted combat drawing remains
55.847 draws/sec and walk/idle 59.813, with zero missed video deadlines or audio
underflows. These are local emulator AVR-cycle measurements, not hardware tests.

Block-contact recordings differ from misses, but their separate sound mapping
is not established. An experimental common-dispatch logger altered one probe's
field timing, so its results are not used as exact timing evidence. Existing
block audio stays unchanged. Block sample identity, victim reaction voices and
exact native audio priority/global scheduling remain unfinished.
This revision is local and unpublished; targeted evidence is
build/actors/boss-sound-opt/validation.json.
Final local ROM SHA-256: 55cb625d850b5005ce6aaa952edc67eeb683e3c2daa298355770c9731c992cbc.


### Local sweep reaction and touchdown audio (2026-11-01)

Real P2 attacks against each actually selected P1 fighter now provide 28 native
punch, kick, uppercut and sweep traces. The earlier object-ID-only experiment
is diagnostic only; it does not establish victim voice mappings. Sweep voices
use native 18 for male fighters, 48 for Sonya and 53 for Liu Kang. Two supplied
recordings match at 0.982 and 0.991 correlation. Liu reuses existing effect 41
(mk1-00224), avoiding a duplicate clip. Both controllers and facings, blocked
sweeps, repeat contact suppression, boss victims and morphed Shang are checked.

Correction to the previous landing mapping: native 83 occurs near the uppercut
apex, above the ground. The actual touchdown request is native 3. Floor effect
53 now contains native 3, extracted from the supplied enhanced Genesis ROM;
there was no reliable recording match. The tracked manifest records source ROM
and raw PCM hashes, address, length and rate. Together with Shang casting,
there are now two direct native PCM cues. Arcade-exact provenance is not claimed.
Uppercut victim screams and the arena/apex request still need separate work.

The shorter corrected landing clip offsets most of the two new voices. Encoded
cue storage grows 652 bytes and descriptors grow 16, for 668 additional asset
bytes overall. All 56 other previous audio clips and all non-audio assets remain
byte-identical. The cue bank ends at 2,785,572, below the 2,795,000 punch cache.
There is no new SRAM or rollback state and no SD access when a cue plays. SRAM
remains 3,749 bytes; snapshots remain 203 bytes. Flash is 61,438 bytes, leaving
two bytes free. Uzenet remains enabled.

Final-ROM checks pass 56 sweep hit/block cases, 21 landing transitions, all 54
effect streams and live playback, twelve real match-loading/cache cases, 864
mixer paths and exact stream decoding. All 112 existing corrected rollback
windows pass, plus seven blocked-sweep-to-hit corrections with matching voices
and silent resimulation. Scripted combat drawing remains 55.847 draws/sec and
walk/idle 59.813, with no missed video deadlines or audio underflows. These are
emulator AVR-cycle measurements, not hardware tests.

The block/miss waveform difference starts before contact, so it does not prove
a distinct block sound. Across 42 trials the FM loggers only caught later
request 91 in Raiden hit, block and miss cases. A separate block mapping is not
established. Sound identity, native audio priority and collision scheduling
remain open. To regenerate the complete cue manifest, run export_audio_cues.py,
export_boss_audio.py, export_reaction_audio.py, then export_audio.py. Normal
builds use the tracked tools/audio_cues.json manifest.
This revision is local and unpublished; targeted evidence is
build/actors/contact-sound-opt/validation.json.
Final local ROM SHA-256: 8d4c23ee4eead26c439f95744259f58d31fb162c904e79b906b1b050b9a2c006.


### Local uppercut voices and music metadata compaction (2026-11-01)

Sonya and Liu Kang now scream on the first rising recovery field, one simulation
field after uppercut damage. All seven real selected-victim captures show this
one-field boundary. The event derives from the existing recovery cursor and
adds no pending-event state or rollback bytes. Blocks, misses and interrupted
reactions stay silent; lethal uppercuts still play their victim voice.

New effects 59 and 60 use native PCM IDs 79 and 86 from the supplied enhanced
Genesis reference ROM. The best supplied recording matches were only 0.774 and
0.860, so those recordings were not substituted for these samples. Full ROM and
raw PCM hashes, addresses, lengths and rates are in tools/audio_cues.json.
There are now four direct native PCM cues, including touchdown and Shang cast;
arcade-exact provenance is not claimed. Male uppercut screams and per-fighter
pitch variants remain unfinished. The male variants share PCM but have distinct
native playback periods; they are not silently collapsed into a common pitch.

The two clips add 8,138 encoded bytes and 16 descriptor bytes, or 8,154 asset
bytes overall. All 59 previous audio clips and all non-audio assets retain
identical bytes. The common cue bank ends at 2,793,710, leaving 1,290 bytes
before punch/reaction storage. Cues remain preloaded and do not access SD when
playing. Static SRAM stays 3,749 bytes and rollback snapshots stay 203 bytes.

The exported music table now ends at its last actual music ID (10), removing
144 bytes of unused effect entries compared with the previous build. The existing
invalid-track guard now rejects IDs at or above that table length. MoveBy and
AudioAnnouncer occupy existing padding before the aligned mixer tables. Their
42 and 24 opcode bytes are identical to the previous build; their behavior and
instruction timing are unchanged. With the new event logic, final flash is
61,420 bytes, 18 bytes smaller than before, leaving 20 bytes free.

Final-ROM checks pass 48 uppercut contact/outcome/controller/facing/lethal cases,
all 256 announcer classifications, all 256 music selection ID boundaries, all
56 effect streams and live playback, 21 landing events, twelve real match-loader
and cache cases, 864 mixer paths and exact stream decoding. The 112 existing
corrected replay windows, seven sweep corrections and four new uppercut voice
replays pass with silent resimulation and no duplicate voices. Drawing remains
55.847 draws/sec in scripted combat and 59.813 walking/idle, with no missed video
deadlines or audio underflows. These are emulator measurements, not hardware
tests. Uzenet remains enabled.

To regenerate mappings, run export_audio_cues.py, export_boss_audio.py,
export_reaction_audio.py, export_uppercut_audio.py, then export_audio.py.
Normal builds use the tracked tools/audio_cues.json manifest. This revision is
local and unpublished; targeted evidence is build/actors/uppercut-sound-opt/validation.json.
Final local ROM SHA-256: f7a07f0b3526c457787de28cedf905024d66b67a557867ddfb5e3fa6930a9970.


### Local true-sweep separation and knee reactions (2026-11-01)

Correction to the earlier sweep measurements: at a 40-source-pixel gap, back
plus kick selects native close-knee action $10f, regardless of left/right input.
The prior 'sweep' victim recovery and reaction-voice captures were knees. An
unpatched control audit checks both actors, both directions and 40/56-pixel gaps;
screenshots confirm the knee and true sweep poses. True back-kick sweeps use
native action $106. Those historical capture/clip labels remain in the stored
source records, while the runtime and cue manifest now name the knee mapping.

Back plus low kick now selects the knee at the existing 24-logical-pixel
proximity threshold. Knees use the captured knee flight/recovery, rather than
the generic faster fall. Their victim voice plays on the first rising field,
one logic field after damage; blocked/missed knees do not play that voice.
Normal Goro/Shang victims retain their separate reaction; morphed Shang uses
the current fighter's knee reaction. Sweeps no longer borrow the airborne knee
flight or its voice. True sweep floor/get-up artwork and exact recovery timing
still use the generic grounded knockdown and remain unfinished.

Selected-attacker probes cover all seven fighters, three input phases, source
reach bisection, delayed target entry, crouch block and miss controls. True
sweeps hit on one measured check, using median startup fields
[23,23,22,22,23,22,22] and half-scale reach [48,48,47,46,46,54,47]. Observed native
phase variation is up to one field; this is not exact scheduler parity. Sweep
damage is 15 native health out of 120 (alternating 13/12 on the 100-point bar),
and crouch-block chip is 4 native points with fractional carry. The earlier
18-point result was the close knee, not sweep damage. Native sweep impact
requests 2/106 are not integrated yet; true sweep contact audio remains generic.

All 61 prior audio records and the complete asset payload remain byte-identical.
There is no new asset storage, SRAM or rollback state. ScaledDamage and
FallHeight occupy remaining mixer alignment space, and redundant fallback
normal damage comparisons were removed. Native normal damage is independently
checked for all 56 strikes, plus Goro's normal damage. Flash is 61,392 bytes,
28 fewer than before, with 48 bytes free. SRAM stays 3,749 bytes and rollback
snapshots stay 203 bytes. Uzenet remains enabled.

Final-ROM checks pass 336 sweep age/reach/block boundary cases, 224 sequential
fractional-damage checks, 56 proximity checks, 56 normal-damage cases, 56 knee
sound/controller/facing/block cases, all 21 landing events, seven knee voices,
two uppercut voices and the existing boss/morph audio cases. All fourteen lethal
uppercut/true-sweep transitions preserve the full finishing window. Close moves,
diagonal kick hit-stop/impact, all 56 effect streams, 256 music-ID boundaries,
864 mixer paths and exact decoding pass. Rollback passes 112 corrected windows,
seven knee voice corrections, seven true-sweep hit/block corrections and four
uppercut voice replays with silent resimulation.

The older close-special jump-kick fixture set a diagonal attack on a grounded
actor before its measured active field. It now uses a real airborne movement
cursor and the measured contact boundary. The independent air-kick hold gate
also passes. Scripted combat drawing measures 57.433 draws/sec and walk/idle
59.813, with zero missed deadlines or audio underflows. Gameplay changes alter
the scenes drawn under the same input script; this is not a standalone blitter
speedup or a hardware measurement.

Host builds now map the unchanged fatality source read-only and join asset
blocks once, avoiding large temporary copies under host memory pressure. The
fatality pack retains its SHA-256 and all 70 bundle reconstructions pass.
Regenerate sweep rules with probe_sweep_controls.py, probe_sweeps.py and
export_sweep_rules.py; build_actors.py regenerates the header from those saved
references. Audio export uses knee_clip_ids for the historical close-knee cues.
This revision is local and unpublished; targeted evidence is
build/actors/sweep-parity-opt/validation.json.
Final local ROM SHA-256: 5635c475d21b87017c45f8a58b47751b7bb590ffa6965b41ebce98142e03e83f.


Linux development handoff, 2026-11-01
-------------------------------------
See HANDOFF_LINUX.md for the latest sweep recovery/SFX work, Linux setup,
current ROM hash and remaining validation. Machine-readable status is
build/actors/sweep-recovery-opt/HANDOFF_STATUS.json. This pass is unpublished.


### Native recovery artwork and Linux validation (2026-12-16)

The local candidate is `build/actors/MORTALK1.UZE`, SHA-256 `e036591bc1bb9af0f94dfcb8f4e93ca0b0f7671de7957205d72c42653ed23a32`.
It installs 274 native recovery drawings for sweeps, uppercuts, knees and
diagonal kicks across the seven regular fighters. Transparent base-pose
padding is packed losslessly; measured reaction timing and root motion are
preserved. Reptile color frames share the freed image region where needed.

All 51 integrated emulator regressions pass on this hash, including local
rollback and real relay/direct socket routes. Scripted drawing measures
57.113 combat / 59.813 walk-idle updates per second with zero video misses
or audio underflows. Flash is 61,370 bytes; static SRAM remains 3,750 bytes.
The build remains one padded UZE with its attached dependency payload.
The published default was not replaced.

See [GAMEPLAY_PARITY.md](GAMEPLAY_PARITY.md) for coverage, reproduction inputs
and remaining scheduler/sound/boss behavior work. Earlier entries describe
historical revisions; this is an ongoing parity effort.


## Sub-Zero native slide recovery, 2026-12-16

Local candidate: build/actors/MORTALK1.UZE
SHA-256: 18658e1d2840887bbf8dbbd1fb52658df26fb04b03c65a5d7dc6b8b6448e9542

Added 28 native slide timelines: normal/lethal victim recovery for all seven
regular fighters and per-victim attacker hit/block recovery. The slide now has
a startup gate and measured miss travel; grounded hits launch the victim.
Corrected one Kano diagonal-kick world displacement. Added 85 pose descriptors
(62 new image payloads, 23 aliases); older unrelated sprite payloads preserved.
All 52 current-ROM emulator checks pass, including real lethal contacts and
Uzenet direct/relay rollback. Combat profile: 56.798 draws/s, no video/audio
misses. Flash 61,384/61,440; static SRAM 3,750; rollback state stays 203 bytes.

Distribute only the padded UZE with its concatenated dependency payload.
No separate SD data files. The published default ROM is unchanged. Full parity
is still in progress; read GAMEPLAY_PARITY.md for evidence, limits and next work.


## Native rush damage, 2026-12-16

Local candidate: build/actors/MORTALK1.UZE
SHA-256: de6e7cd63ac6277a9dbbcbb4641b64af94d1699d40e7ceea77264bd3fcb12cb5

Blocked rushes now apply the observed native chip: Cage/Kano/Raiden/Liu Kang
6 HP and Scorpion 5 HP, converted through the existing fractional accumulator.
Sub-Zero slide chip stays 3 native HP. Liu Kang's flying kick now applies
23 native HP instead of the 12-point fallback. Sonya remains unverified.

All 53 current-ROM emulator checks pass. New checks cover full hits, repeated
blocks, round/FINISH chip KOs, corrected lethal/block replays and duplicate
contact suppression. Flash 61,404/61,440; SRAM 3,750; rollback state 203 bytes.
Scripted combat stays at 56.798 draws/s, no audio/video misses. The embedded
asset payload is byte-identical to the preceding 18658e1d candidate.

Distribute only the padded UZE with its concatenated dependency payload;
no separate SD files. Published default ROM unchanged. Rush recovery, victim
animation and native health-drain scheduling remain open; see GAMEPLAY_PARITY.md.


## Raiden native blocked-torpedo recoil, 2026-12-16

Local candidate: build/actors/MORTALK1.UZE
SHA-256: 2207d595cd4e2d97a61ff8be16020ac429e96a650cfbec21184141cfbeb35328

Raiden now uses the selected 44-field native blocked backflip, including its
drawings, height and fractional backward motion. Installed the selected native
startup drawings and a stationary first field. Later contact timing retains
the existing window; complete-startup guard tests cover both slots/facings
and three gaps. Full contact scheduling, hit carry and miss recovery remain open.

Added 38 descriptors (30 payloads/eight aliases), retiring 17 unused rush
snapshots and reclaiming an obsolete descriptor directory. The unchanged
576-byte walk lookup now uses shared SPI storage. Flash 61,002/61,440; SRAM
3,750; rollback state 203 bytes. All 54 current-ROM emulator checks pass,
including native pixels, corrected replay, interruptions, walls/morphs,
chip KOs, rendered recoil and Uzenet direct/relay sessions. Scripted combat
runs at 57.115 draws/s, with no video/audio misses.

Distribute only the padded UZE with its concatenated dependency payload;
no separate SD files. Published default ROM unchanged. Read GAMEPLAY_PARITY.md
for evidence, limits, preserved reference inputs and remaining work.


## Raiden native miss recovery, 2026-12-16

Local candidate: build/actors/MORTALK1.UZE
SHA-256: 9f7d65f767d6949d971660d6bd7af0b62526366945105cea57e31f409ae5595d

Raiden's missed torpedo now follows the selected 44-field native trajectory
and drawings, replacing the old 64-field path. It travels 140.25 logical
pixels, then returns upright over seven stopped fields. Contact closes when
the flight loop ends. Return facing follows the opponent after crossing or
a jump-away. The source camera pan is removed from the fighter canvases.

Nine added descriptors use four payloads and five aliases. All 1,722 prior
descriptors and resident images are preserved. The unchanged walk lookup
moved within proven free storage. Flash 61,292/61,440; SRAM 3,750; rollback
state 203 bytes. All 55 current-ROM emulator regressions pass, including
352 corrected miss-field replays and eight real-jump framebuffer sequences.
Scripted combat remains 57.115 draws/s, with no video/audio misses.

Landed-hit playback remains unchanged at 64 fields; true carry and victim
recovery remain open. Forty-two new native carry trials for all seven victims
are captured for that work. Source process/display scheduling is not fully
reproduced. Read GAMEPLAY_PARITY.md for evidence and remaining work.

Distribute only the padded UZE with its concatenated dependency payload;
no separate SD files. Published default ROM unchanged.

2026-12-16: Native Raiden hit carry and victim recovery
Installed normal/lethal grounded reactions for all seven regular victims, captured paired world movement, wall release, recoil, and FINISH waiting for attacker landing. Lossless trimming/sharing preserves all 1731 prior pose canvases and Reptile colors. 56 current-ROM checks; 61424 flash bytes, 3750 static SRAM, 203-byte rollback. See GAMEPLAY_PARITY.md for evidence and remaining phase/contact/health-drain limits. Local candidate only: build/actors/MORTALK1.UZE, SHA256 25ecd894468feaf6f1146920640ac7ee61bb1f95af837990cb9a61dc10b10e91. Distribute this single padded UZE; all assets are attached through dependency=MK.ALL.

2026-12-16: Native landed-torpedo attacker recoil
Installed all 14 selected normal/lethal attacker recoil curves: normal 46-48 fields and lethal 44. 635 native fields, 1270 facing canvases, 56 slot/facing/hit configurations and 2540 corrected recoil replays. Prior pose and Reptile canvases are unchanged. Flash 61432, static SRAM 3750, rollback 203; 57 full-suite gates. Local candidate SHA256 4769034e6e365bc27e667a6775afe84864d868f68a0977da9dd8e4ec9de0f6e5. Distribute only build/actors/MORTALK1.UZE; its assets remain attached through dependency=MK.ALL. See GAMEPLAY_PARITY.md for source-phase limits.

2026-12-16: Secondary Raiden sweep recovery sound
Installed the original PCM request 71 at contact +17, preserving impact +4, all previous graphics and all 64 encoded clips. Eight slot/facing/morph cases, 488 corrected replays and 12 interruption cases; 58 full-suite gates. Flash 61432, static SRAM 3750, rollback 203. Local candidate SHA256 4642eeae432f22c19dd08b40c9773bc865a5bb5b84b333ab760516c23b8bf13d. Distribute only build/actors/MORTALK1.UZE, with its attached dependency=MK.ALL payload. Read GAMEPLAY_PARITY.md for audio storage boundaries and remaining gameplay parity work.

2026-12-16: Native torpedo damage clock
Raiden landed hits now debit one native HP per selected source field, with real delayed KOs and damage continuing after wall/owner interruption. 175 source HP cases, 217 AVR configurations, 728 corrected field replays; 59 full-suite gates. All prior embedded assets are byte-identical. Flash 60968, static SRAM 3750, rollback 203. Local candidate SHA256 90c7b8294662b8d96c44d0472ad115fe6054eeb140febda139aca65874d6023f. Distribute only the padded build/actors/MORTALK1.UZE with its attached dependency=MK.ALL payload. Read GAMEPLAY_PARITY.md for remaining interrupted/edge/partial-health motion and scheduler limits.

Sub-Zero partial-health lethal torpedo (2026-12-16): the canonical HP 9-23 carry and victim/attacker recovery now use their captured variant. 100 health/slot/facing cases and 1,276 corrected replays; four descriptor aliases preserve old artwork. Flash 60952, SRAM 3750, rollback 203. All 60 regression checks pass. Candidate SHA256 83975bf1739464df31d8cac9df19b3ccd7527f807f1c498b31f2794ef63f8856. Distribute only the padded build/actors/MORTALK1.UZE with its attached dependency=MK.ALL payload. Read GAMEPLAY_PARITY.md for remaining source-facing, phase, interruption and scheduler limits.

Native torpedo timing audit (2026-12-16): 216 unpatched-ROM cases now record process counters, facings, input phases, health and roots. The canonical damage calendars match 146 cases; 70 wider schedules remain unresolved and are listed in build/actors/native-torpedo-clock-audit.json. The saved D5 confirms 32 carry updates; some apparent facing differences are early wall exits. RAM 8882 alone does not identify a complete simulation boundary. See GAMEPLAY_PARITY.md before changing the scheduler. This adds source evidence; the playable 83975bf1 UZE and its 60 passing regression gates remain current.

Independent pending torpedo health (2026-12-17): pending damage now survives victim recovery changes, preserving freeze/spear timers and punch choices. Native health-bar queue lifetime is confirmed by cycle-neutral source tracing and six controlled process interventions. The AVR gate covers 192 replacements and 5,760 corrected replays. SRAM 3752, rollback 205, flash 60942; embedded assets remain byte-identical to 83975bf1. Candidate SHA256 7cd07d2a5108c08ad1064942ab59d5456303c884b51dabc4b4a0b6dd268b3074. Distribute only the padded build/actors/MORTALK1.UZE with dependency=MK.ALL attached. All 61 regression checks pass; read GAMEPLAY_PARITY.md for scope and remaining source scheduling differences.

General queued health (2026-12-17): measured grounded strikes, kicks, projectiles, rushes and paired throws now use independent native-HP queues; ordinary blocked strikes gain their measured chip. Actual health drains once per simulation update, lethal reaction selection includes queued damage, and round KOs wait for the meter. All 62 emulator checks pass; two isolated rebuilds are byte-identical. Flash 61366, static SRAM 3756, rollback 209; embedded assets unchanged. Candidate SHA256 ab799dfc086138800acfdb1cdf2cde2dddfea8a2e39c77f342bf565b83494a84. Copy only the padded build/actors/MORTALK1.UZE, with dependency=MK.ALL attached. This is not complete 1:1 timing parity: 70 wider torpedo calendars, Sonya runtime integration, simultaneous-contact contexts, boss behavior, audio and full rounds remain. See GAMEPLAY_PARITY.md and HARDWARE_CHECKS.md; the user will perform physical-unit testing.
