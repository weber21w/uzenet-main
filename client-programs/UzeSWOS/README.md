Pass 24I diagnostic note: see README_24I_DIAG.md for the EEPROM post-tactic bisect.

# UzeSWOS Pass 24F - zero-SPI control ladder

Pass 24E still exhibits a reset/PC-corruption signature. Pass 24F therefore stops
changing the video/SPI arbitration and provides three compile-time controls:

- `UZESWOS_ASSET_STAGE=0` (default): static framebuffer + HUD only. No SWOS, no SD,
  no TeamDb, no foreground SPI. Only the video mode itself touches SPI RAM.
- `UZESWOS_ASSET_STAGE=1`: SWOS simulation/rendering at 30 Hz, but no SD/TeamDb and
  no foreground SPI asset reads. Pitch is the built-in flat fallback and SPI sprites
  remain disabled.
- `UZESWOS_ASSET_STAGE=2`: full Pass-24E team/tactic/pitch/sprite SPI path.

Build stage 0 with plain `make clean && make`. Only advance to stage 1 if stage 0 is
stable. The Makefile now checks the 61,440-byte program ceiling and 256-byte minimum
static-SRAM headroom *before* invoking `packrom`, so an invalid `.uze` is never emitted.

# UzeSWOS Pass 24E

**Hardware recovery: restore the Pass-23F presentation contract while keeping the
flash-saving tactic/pitch/sprite SPI-RAM assets.** Pass 24B added an active-end
epoch and changed completed frames to a no-SPI SRAM scanout followed by a 3 KB
foreground backing copy. Hardware diagnostics still reset before the asset loader,
so Pass 24E removes that timing-sensitive change.

Pass 24E instead uses the older hardware-tested ownership model:

- a completed `displayFrameReady` image is displayed from SRAM while the renderer
  simultaneously refreshes the SPI repeat framebuffer;
- foreground sets `displaySpiReserved` before any runtime SPI phase; if a video
  field starts before that phase ends, the renderer uses its existing SRAM/no-SPI
  reservation path and never touches the shared bus;
- the 30 Hz frame is still built across two 60 Hz phases;
- on phase 2, foreground SPI ownership is cleared **before** `updateDisplay()`, so
  a newly published frame can only be consumed by the SRAM+SPI renderer, never by
  the reservation path;
- the Pass-24B `displayActiveEpoch` and foreground 3072-byte backing copy are gone.

This keeps all current gameplay and the tactic/pitch/sprite flash savings while
returning the cycle-counted frame handoff to the last hardware-good architecture.

# UzeSWOS Pass 24A

**Hardware repair / flash rescue follow-up to Pass 23G.** Pass 23G proved the SPI-pitch size rescue fits flash, but disabling the generic mixer path caused a black screen and audible whine on real hardware. Pass 24A restores the exact Pass-23F mixer/kernel configuration while retaining the 41.58KB SPI-resident pre-rendered pitch. To recover the flash needed for the restored sound engine without altering scanline timing, the HUD font is compacted from 96 ASCII slots (6144 bytes) to the 48 glyphs actually needed by UzeSWOS (3072 bytes). The cycle-counted HUD renderer and 64-byte-per-tile layout are unchanged.

## Pass 22 in-match management

Pass 22 adds a compact dead-ball management HUD without adding permanent match-state bytes. During an ordinary restart, press **X** to open it. **Y** switches between TACTIC and SUB, **A** confirms, and **B/X** closes.

The tactic page cycles all twelve original SWOS tactic tables with LEFT/RIGHT. Applying a tactic immediately rebuilds the current dead-ball shape, so the new formation is visible before play resumes.

The substitution page uses UP/DOWN to choose the outgoing on-field slot and LEFT/RIGHT to choose an available bench slot B12..B16. A confirmed voluntary substitution skips injury assessment, walks the outgoing player to halfway, then brings the exact selected bench identity on and runs him into that tactical slot. The existing three-substitution limit is enforced. All roster resolution occurs during the 30 Hz logic phase while the SPI hot cache is valid; the HUD never reads the framebuffer-backed cache after drawing has started.

Management is deliberately unavailable during live play, referee/card ceremonies, goal celebrations, and penalty-shootout live states. No SD access is introduced.

## Pass 21 foul/card/injury fidelity

Pass 21 replaces the earlier fixed 1/16 injury and always-substitute behavior with the original SWOS tackle-injury structure. For the shortest match length, a fresh tackled player is tested at 48/256 and a previously injured player at 96/256. The original seven severity weights are used (fresh: 42,7,5,4,3,2,1; repeat: 14,15,12,9,7,5,2), with the original tackled+injured down times converted from 50 Hz to the port's 30 Hz simulation. Long injury countdowns are packed into the existing player timer/phase bits, so SwosMatch does not grow.

Injuries can now happen on legal tackles as well as fouls. An injured player visibly stays down/rolls injured and then returns to play; the injury flag remains so a later tackle uses the higher repeat-injury probability. Injury no longer silently consumes a substitution. The existing substitution machinery is retained; Pass 22 exposes it as deliberate manager-controlled bench changes.

Cards now use the original structure as well: bits 1..4 of the match tick gate whether a foul is card-worthy, then a 1/8 split determines direct red versus yellow. Strong, from-behind and penalty-area tackle context adjusts the compact port's chance around the original 3-minute median. Yellow, second-yellow and direct-red referee ceremonies remain staged as in Pass 13.

## Pass 20 goalkeeper fidelity

Pass 20 replaces the earlier reactive goalkeeper chase with a compact SWOS-style
positioning/decision model. Keepers now shade across the goal according to the ball
angle, step off the line as attacks enter the final third, and rush central one-on-one
situations only when a covering defender is not already close enough to challenge.
Slow loose balls inside the penalty area can be attacked and smothered; goalkeeper-hand
possession is never awarded outside the box.

Shot handling now compares ball time-to-crossing against keeper time-to-reach. If the
projected crossing point is reachable by ordinary movement the keeper walks across; a
dive is committed only when walking cannot arrive in time but the point remains within
skill-scaled dive reach. Low/high dives have staged sprite frames and remain committed
instead of retargeting every tick. Catch versus parry depends on pace, height, keeper
ability and whether the keeper is rushing/full-stretch. Parried balls are pushed away
from the defended goal and usually away from the centre. Catch/smother recovery locks
movement/release until the animation finishes. CPU distribution chooses a longer outlet
under pressure and a short outlet when unpressured. No permanent match-state SRAM is
added.

## Pass 19 set-piece fidelity

- Dead balls now choose a specialist instead of always using the nearest field player: free kicks value shooting/passing, corners passing, throw-ins passing/control, penalties finishing/shooting, and goal kicks use the keeper.
- Corners build a real attacking/defending shape with three aerial targets, goal-side markers and the goalkeeper on his line. **B** is a short corner; **A** crosses, with LEFT/RIGHT selecting near/far target zones.
- Throw-ins build three nearby receiving lanes. **B** is the flatter quick/pass throw; **A** is the longer overhead throw with more height and range.
- Goal kicks spread the back line and midfield before the kick. **B** chooses short distribution; **A** drives a longer elevated kick.
- Dangerous free kicks add attacking aerial runners as well as the existing defensive wall. CPU free kicks shoot only when close enough and the taker is competent; otherwise they pass.
- Penalties move every non-taker/non-keeper outside the box, place the keeper on the goal line, vary CPU shot direction, and let the human goalkeeper shade LEFT/RIGHT before a CPU penalty. CPU keeper anticipation is goalkeeper-skill dependent.
- No new permanent match state is required; `SwosMatch` remains 326 bytes on the host ABI. Video timing and the no-SD-during-gameplay rule are unchanged.

## Pass 18 passing / shooting fidelity

- Passes now lead moving receivers by a bounded estimate of flight time instead of always aiming at the receiver's current coordinate.
- Kick vectors preserve the actual source-to-target angle with proportional integer components; they no longer snap most passes into only three coarse X:Y ratios.
- Pass pace now depends on both passing ability and distance. Low-skill/pressured errors miss perpendicular to the intended lane while retaining the receiver lock, so the teammate can react to a bad pass rather than forgetting the play.
- Goal-directed shots aim through actual goal/post coordinates. Diagonal shot input selects the corresponding side of goal without forcing a 45-degree trajectory from anywhere on the pitch.
- Driven-shot power now spans a broader 6..9 range. The delayed backward gesture produces a true chip/high kick: reduced horizontal pace and a higher vertical launch.
- Ball friction now decelerates a scalar-like dominant component and rescales the minor component, preventing angled passes/shots from visibly turning as they slow.
- Named pass receivers project farther along the live ball lane according to speed/distance, and goalkeeper distribution uses the same bounded lead-pass geometry.
- All work happens at kick creation or the existing low-frequency friction event; no new per-frame search and no permanent match-state SRAM are added.

## Pass 15 adaptive ball camera

- Ordinary tracking remains one render pixel per 30 Hz tick, preserving the smooth movement restored in Pass 10H.
- If a fast pass/shot or abrupt possession change gets the target well ahead, the camera temporarily catches up at two pixels/tick, then three pixels/tick for large error.
- Horizontal thresholds are 10/24 render pixels; vertical thresholds are 8/18 because the 96x64 viewport has less vertical room.
- Catch-up automatically falls back to one pixel/tick as error closes; there is no permanent 2-pixel stepping or quantized camera grid.

## Pass 14 normal-play/event readability

- Goals no longer teleport all 22 players directly to kickoff on the scoring tick. The ball stays in the net, the net reacts, the scorer and a nearby teammate peel away, and kickoff is staged after a 60-tick (~2 second) goal sequence.
- Successful tackles no longer transfer ownership instantly. Contact knocks the ball visibly loose for two ticks, the victim uses the tackled/down reaction, and ordinary pickup logic resolves possession.
- Caught balls have an 8-tick keeper settle window before manual distribution; CPU keepers now hold for 36 ticks before choosing a teammate. The HUD explicitly reports keeper possession.
- CPU pass receivers react to the projected pass lane immediately instead of waiting for generic nearest-ball chasing.
- The Pass 13 referee/card/injury/substitution sequencing, Pass 12 SPI-cached teams, 11A SRAM cleanup, and 10H smooth presentation remain unchanged.

## Pass 13 stoppage/event flow

- Cards are no longer shown at the instant a foul is detected. The referee runs to the foul location, waits for the booked player to arrive, then visibly raises the card.
- Red/second-yellow players walk toward the touchline during the referee exit before being removed.
- A direct red no longer automatically causes an injury. Injuries use an independent conservative tackle roll and are capped at two per team in this match model.
- Injury substitutions are staged: treatment/down time, outgoing player walks to the halfway touchline, incoming substitute enters from that touchline and runs to the current tactical position, then the restart is reconstructed.
- HUD wording follows the event phase (`FOUL - REFEREE`, `REFEREE WAITING PLAYER`, card, `INJURY - TREATMENT`, `SUBSTITUTE OFF`, `SUBSTITUTE ON`) instead of announcing outcomes before they happen.


Native Uzebox SWOS match-engine prototype. Video remains 60 Hz while deterministic
match logic runs at **30 Hz**. Pass 20 keeps the smooth Pass 10H presentation,
Pass 11A SRAM cleanup, and Pass 12 SPI-cached team database. The storage rule remains:
**the SD card is never accessed after the match starts.**

## Pass 12: SD pre-load, SPI-RAM match cache

`UZESWOS.DAT` is an appended `.uze` dependency. It contains a compact selector
directory, unmodified **684-byte original SWOS team records**, all 12 original
tactics, and the pre-rendered 252x330 pitch background. At
pre-match time UzeSWOS:

1. reserves the SPI bus so video uses its stable SRAM path;
2. mounts `UZESWOS.UZE` with Petit FatFs;
3. copies the complete 18-byte-per-team selector directory to SPI RAM;
4. lets HOME and AWAY be selected using only that SPI-resident directory;
5. seeks to the two selected team records on SD and copies both complete records
   to SPI RAM;
6. builds one contiguous SPI-resident hot cache containing all 32 packed player
   skill records, price-derived goalkeeper ratings, and both 16-byte player-order arrays;
7. unmounts Petit FatFs and releases the video SPI reservation;
8. starts the match. No `pf_*` call exists in the match loop.

During play, once per 30 Hz logic tick, a **single 162-byte SPI-RAM read** copies
the hot team cache into the beginning of `displayBuffer`. This costs no extra
permanent SRAM: `SWOS_Tick30()` consumes those bytes, then `SWOS_Draw()` redraws
the entire 3072-byte framebuffer before publishing the next image.

The complete raw selected records remain in SPI RAM for later player-name, kit,
bench and substitution UI work. The original team-header player-order table at
offsets 60..75 now determines the starting XI and bench; real databases no
longer assume file records 0..10 are always the starters.

### Building a full team pack

The supplied source archive contains the SWOS team-file format documentation but
not the commercial `TEAM.xxx` data files themselves, so the included
`default/UZESWOS.DAT` is a two-team demo pack. If original team files are
available locally, build a full pack with:

    python3 tools/build_team_pack.py /path/to/DATA/TEAM.* -o default/UZESWOS.DAT
    python3 tools/verify_team_pack.py default/UZESWOS.DAT

The pack builder keeps every 684-byte team record byte-for-byte and adds the
selector index, transposed tactic bank, and pre-rendered packed-4bpp pitch. Up to 3413 teams fit in the reserved SPI-RAM directory
region; only the directory and the two selected records occupy SPI RAM, never
the complete database.

Selector controls:

- Up/Down: previous/next team
- A, B or Start: confirm HOME, then AWAY

## Pass 11 additions retained

### All 12 original built-in SWOS tactics

Pass 10 only compiled the original 4-4-2 table. Pass 11 extracts all twelve
built-in tactic blocks from the supplied `swos/swos.asm`:

| ID | Tactic |
|---:|---|
| 0 | 4-4-2 |
| 1 | 5-4-1 |
| 2 | 4-5-1 |
| 3 | 5-3-2 |
| 4 | 3-5-2 |
| 5 | 4-3-3 |
| 6 | 4-2-4 |
| 7 | 3-4-3 |
| 8 | SWEEP |
| 9 | 5-2-3 |
| 10 | ATTACK |
| 11 | DEFEND |

Each remains the original compact **10 field players x 35 ball quadrants = 350
bytes**, for 4,200 bytes total. `tools/build_tactics_assets.py` reproduces the
complete table from the supplied assembly reference.

The performance fixes from Pass 10F are retained:

- ball tactical quadrant is computed once per team/tick;
- no 16-bit divisions are used in tactical coordinate conversion;
- the tactic base pointer is computed once per team/tick;
- field players perform only one indexed flash read for their tactical target.

The two demonstration teams now genuinely use different tactics:

- **Blue United: 4-4-2**
- **Red City: 3-5-2**

Restart/kickoff placement also comes from each team's centre-ball tactical shape,
so a 3-5-2 side no longer momentarily snaps into 4-4-2 after a stoppage.

Press **Select** to cycle the existing statistics pages plus a third page showing
the active tactic IDs for both teams.

### SWOS TeamFile-compatible player data

The source now defines the real on-disk SWOS team layout used by `TEAM.xxx` files:

- 76-byte team header;
- 16 x 38-byte player records;
- **684 bytes per team**;
- tactic byte at team offset 24;
- player-order table at team offsets 60..75;
- position/face byte at player offset 26;
- packed player skill bytes at player offsets 28..31.

The live demo roster does **not** keep two full 684-byte records in flash. Instead,
it stores the exact four skill bytes used by the SWOS player-file format:

- byte 28: passing in the low nibble;
- byte 29: shooting / heading;
- byte 30: tackling / ball control;
- byte 31: speed / finishing.

This replaces the older seven parallel 32-byte ability arrays with a 128-byte
format-compatible cache while preserving O(1) hot-path lookup.

`tools/import_team_file.py` can still inspect an individual original `TEAM.xxx`
record. `tools/build_team_pack.py` is the Pass-12 path for combining complete
original team files into the dependency used by the SPI-cached selector.

### Presentation fix retained from 10H

Pass 10F itself was fast enough, but the screen could appear to vibrate while
scrolling because a new SRAM frame was followed by the previous SPI repeat frame.
10H fixed this by committing each newly displayed SRAM frame to SPI RAM in the
same field after active scanout. Pass 11 keeps that path unchanged:

    NEW / NEW-repeat / NEXT / NEXT-repeat

Simulation and rendering remain 30 Hz; NTSC presentation remains 60 Hz.

## Existing gameplay parity retained

- 3/8 zoomed-out real SWOS pitch and smooth one-pixel live camera;
- 22 players plus dedicated 58-frame goalkeeper bank;
- original SWOS tactical positioning data;
- four-tick shot wind-up and lob gesture;
- shooting/finishing skill, CPU mis-pass probabilities and aftertouch;
- stopped kickoffs, throw-ins, corners, goal kicks, free kicks and penalties;
- predictive keeper catches/parries and teammate-aware distribution;
- elevated shots, headers/volleys and original player-down/header frames;
- goal/net layering with post and crossbar rebounds;
- fouls, walls, cards, send-offs and moving referee card ceremony;
- injuries and real bench-identity substitutions;
- possession/shot/corner/foul/card statistics;
- half-time end swap, SWOS-style period prolongation, extra time and shootouts.

## Timing / memory architecture

- ATmega644 @ 28.63636 MHz;
- 60 Hz NTSC presentation;
- fixed **30 Hz** match simulation (`SWOS_SIM_DIV = 2`);
- 96x64 packed 4-bpp framebuffer: 3072 bytes SRAM;
- double-buffered 28x2 HUD: 114 bytes SRAM;
- complete `SwosMatch`: **326 bytes on the host ABI**;
- pitch map/metatiles: **0 bytes target flash** in Pass 23G; full 41,580-byte pre-rendered background lives in SPI RAM;
- field-player sprites: 1356 packed bytes;
- goalkeeper sprites: 906 packed bytes;
- all 12 original tactic tables: **0 bytes target flash**; 4200 bytes in SPI RAM/dependency;
- built-in fallback player skill cache: 128 bytes flash;
- selected raw teams: 2 x 684 bytes SPI RAM;
- match hot cache: 162 bytes SPI RAM, overlaid on framebuffer SRAM during logic;
- team selector directory: 18 bytes/team in SPI RAM;
- hardware-validated 17-cycle SPI-RAM setup timing unchanged.

The target Makefile prints the actual AVR `.data + .bss + .noinit` usage and
remaining stack ceiling. `avr-gcc` is not installed in the packaging environment,
so the target `Program:` / `Data:` numbers still need to be checked in the normal
Uzebox tree.

## Controls

- D-pad: move / aim
- A with ball: begin shot; commits four 30 Hz ticks later
- backward/back-diagonal at commit: lob/high kick
- LEFT/RIGHT after release: aftertouch
- B with ball: pass
- A near airborne loose ball: header/volley
- A without ball: tackle
- B without ball: switch player
- goalkeeper A/B: long/short distribution
- free kick A/B: direct shot/pass
- penalty LEFT/RIGHT: choose side
- Select: cycle statistics / tactic page
- Start: pause during normal play
- A/B/Start: continue match breaks

## Build

Place the directory at:

    uzebox-master/demos/UzeSWOS_pass21/

Then:

    cd default
    make clean && make

Host regression:

    ./host/run_tests.sh
    python3 host/verify_source.py

Sanitizer host build:

    cc -std=c99 -O1 -g -Wall -Wextra -Werror \
      -fsanitize=address,undefined -fno-omit-frame-pointer \
      -DUZESWOS_HOST -I. swos.c render.c framebuffer.c hud.c hud_tiles.c \
      pitch_assets.c player_sprites.c goalkeeper_sprites.c tactics_assets.c \
      team_assets.c teamdb.c host/test_swos.c -o /tmp/uzeswos_asan
    ASAN_OPTIONS=detect_leaks=0 /tmp/uzeswos_asan

## Next data/parity work

1. use selected team kit colors and actual team names in the match HUD;
2. expose real player/substitute names from the cached raw records;
3. add whistle/kick/post/crowd/referee SFX;
4. more exact fixed-point SWOS ball destination/speed behavior where CPU permits;
5. original referee/linesman graphics and post-match/front-end flow.

## Pass 11A SRAM cleanup

This pass intentionally changes no match/gameplay behavior or video timing. It moves
all HUD/status text to AVR flash (`PSTR`/`pgm_read_byte`) instead of allowing string
literals to become SRAM-backed `.data`, and moves the 11-byte defensive role-pairing
table to `PROGMEM`. The double-buffered HUD tilemap is deliberately retained: the
scanline renderer latches one HUD page for a complete active field while foreground
may build the other page, so collapsing it to one page would save 57 bytes but weaken
tearing protection when a heavy render approaches the next active-video boundary.

The HUD literals total 402 bytes including terminators before compiler merging, so the
expected static-SRAM recovery is roughly 400+ bytes, plus 11 bytes from `markRole`.
Run `make clean && make` and `make ram-report` on the AVR toolchain for the exact result.
## Pass 16 gameplay contact/control overhaul

Pass 16 addresses the first item in the gameplay-parity roadmap without changing the video/SPI/SD architecture. Human **A** is the committed strong tackle; **B** remains player-switch in open space but becomes a short weak/standing tackle when already close to the opposing carrier. The two challenge types use separate travel/recovery and ball-deflection speeds, following the original SWOS relationship (strong roughly 125% player pace, weak roughly 75%). Tackle steering determines the loose-ball deflection direction.

Loose-ball pickup is no longer purely nearest-player ownership. Ball-control ability and intended receiver status break close contests, and a fast delivery can produce a heavy first touch for a lower-control player instead of instantly attaching to his feet. Ordinary shoulder contact can also dislodge the ball or visibly separate overlapping players. These changes add no permanent match-state SRAM.



## Pass 17 staged headers and volleys

Pass 17 replaces the old immediate generic airborne strike with four staged contact types. Low airborne balls use a fast volley sequence driven by shooting/finishing; medium balls directly on the player use an in-place static header; high close balls use a jump header; and balls several pixels ahead trigger a committed flying header that moves the player toward a short projected intercept. Static/jump/flying headers use heading ability for contact accuracy and power. The human may continue steering the intended header direction during the wind-up, matching the original static-header aiming behavior.

CPU aerial chasers now lead a moving airborne ball by one or two ticks instead of running toward its current ground shadow. Contact happens at a specific animation/action tick rather than on the input tick, so crosses and lobs have a visible anticipation/contact/recovery sequence. The action subtype is encoded in otherwise cosmetic player phase bits and therefore adds no permanent match-state SRAM.



## Pass 23 pitch physics and tactical AI

Pass 23 implements all seven original SWOS pitch types in the native match core: frozen, muddy, wet, soft, normal, dry and hard. The Amiga-mode pitch speed-influence table is projected onto the compact scalar-friction cadence, while the original horizontal and vertical bounce tables are now interpreted correctly as **loss factors out of 256**. The pitch type is packed into unused `goalNetEnd` bits, so this adds no permanent match-state SRAM. `SWOS_PITCH_TYPE` selects the default at build time (normal = 4), and `SWOS_GetPitchType()` / `SWOS_SetPitchType()` provide a future season/weather hook. Stats page 3 also shows the active pitch code.

CPU play is less mechanical without putting a heavy search in every 30 Hz tick. The carrier chooses an evasive/open channel, forwards run beyond the ball into separate support lanes, midfielders screen/advance relative to the exact tactic table, the second defender protects the inside lane instead of duplicating the primary chase, and strong AI tackles are reserved for high-tackling goal-side challenges. CPU possession evaluates open progressive receivers, lane obstruction and receiver pressure, uses lofted crosses from wide final-third positions, varies shot urgency with pressure/finishing, and can chip a rushing keeper. Full receiver/lane scoring is event-rate (normally 7.5 Hz, immediate under pressure) to avoid recreating the Pass 10 AVR timing regression.


## Pass 23F flash-size rescue

Pass 23 first exceeded ATmega644 flash by 9,744 bytes on the hardware toolchain.
Pass 23F keeps the Pass 23 gameplay but changes storage/build strategy:

- the 4,200-byte 12-tactic bank is appended to `UZESWOS.DAT` and copied to SPI RAM before kickoff;
- tactics are stored quadrant-major so gameplay reads only two contiguous 10-byte rows per 30 Hz tick;
- no SD access occurs during the match;
- AVR C files use `-flto` and linker relaxation; hand-written assembly does not;
- the unused kernel fader is disabled.

The packaged dependency is therefore required for exact tactic play. If loading the dependency fails, the AVR fallback uses the existing compact procedural formation rather than retaining another tactic bank in flash.


## Pass 23G flash-size rescue II

Pass 23F still overflowed the ATmega644 text region by 5,066 bytes. Pass 23G
removes two large target-side costs without deleting gameplay:

- the 2310-byte pitch map plus 3870-byte pitch metatile bank are no longer linked
  into the AVR program; `build_team_pack.py` pre-renders the complete 252x330
  packed-4bpp field (41,580 bytes) into `UZESWOS.DAT`;
- the complete pitch is copied to SPI RAM before kickoff, so match play still has
  zero SD accesses; each draw reads the 96x64 camera window from SPI RAM and then
  overlays goals, players, referee and ball;
- `pitch_assets.c` and `tactics_assets.c` are host/reference inputs only and are
  absent from the AVR target object list;
- UzeSWOS currently has no music or SFX content, so the generic C music/patch
  replayer and default wave bank are disabled. The hand-written inline sound core
  remains in the build so the video kernel keeps its established timing path.

This changes storage/build strategy only; Pass 23 gameplay, 30-Hz simulation,
Pass 10H presentation ordering, and the no-SD-during-gameplay rule are retained.


## Pass 24A - 60K trim

Target-only low-risk flash trim after the hardware build reported 61712 bytes.
The HUD font keeps every symbol used by the built-in HUD/menu: space, digits,
A-Z, colon, dash, slash, and greater-than. Optional punctuation in imported team
names is displayed as a space. This reduces the HUD font from 48 to 41 tiles,
saving exactly 448 flash bytes without changing the video-mode assembly, mixer,
SPI renderer, or gameplay.


## Pass 24A flash recovery
The field-player and goalkeeper frame pixel payloads plus per-frame width/height/BPR/center metadata are now stored in `UZESWOS.DAT` and copied to SPI RAM before kickoff. The target retains only animation lookup tables only in flash. During offscreen rendering, one fixed 29-byte SPI read fetches each visible sprite (no frame-offset table is needed on AVR) into the inactive HUD page; `HUD_Status()` rebuilds that page afterward. No permanent SRAM is added and SD remains unused during gameplay.


## Pass 24B hardware SPI scheduling repair

Pass 24A exposed a hardware-only SPI ownership failure: the boot/loading draw could
read sprite records before they had been copied to SPI RAM, and after the long
pre-match reservation the first match draw began at an arbitrary point in the video
field. Runtime rendering also put the complete 3 KB pitch fetch, sprite fetches and
30 Hz simulation into one post-active interval. If that work reached the next active
region, foreground and scanout could contend for the shared SPI bus, producing video
garbage, audio disturbance and resets.

Pass 24B keeps the sprite/pitch/tactic offload but makes it hardware-safe:

- player/keeper SPI frame reads return immediately until the asset pack is fully loaded;
- the post-loader code no longer calls an immediate SPI-backed `SWOS_Draw()` after
  releasing the long reservation;
- every runtime foreground SPI phase starts only after `displayWaitNextActiveEnd()` and
  `waitDisplayBufferAvailable()`, and asserts `displayFrameStartSpiBegin()` as a safety
  reservation until that phase finishes;
- each 30 Hz frame is built across two 60 Hz blanking windows: simulation + pitch rows
  0..15, then pitch rows 16..63 + sprite/object compositing + publish;
- odd-X pitch fetches no longer borrow byte 48 of the following framebuffer row, since
  a split render intentionally leaves that row untouched until the next field.

The visible output remains 30 Hz. Between the two build phases the video mode repeats
the previous complete SPI framebuffer, so a half-built SRAM frame is not intentionally
published. No permanent match-state SRAM is added.

## Pass 24G EEPROM breadcrumb diagnostic

Stage 1 now writes a single durable checkpoint byte to EEPROM address `0x07ff`.
The project already uses `NO_EEPROM_FORMAT=1` and UzeSWOS currently has no other
EEPROM storage, so this byte is reserved only for the diagnostic build.

Build Stage 1:

```
make clean && make UZESWOS_ASSET_STAGE=1
```

Let it fail. Then restart the *same build* while holding **SELECT**. Before any
new checkpoint is written it will stop on a stable diagnostic screen showing
`LAST XX`.

Checkpoint meanings:

* `10` entering `SWOS_Init()`
* `11` `SWOS_Init()` returned
* `12` initial `SWOS_Draw()` returned
* `13` initial `updateDisplay()` returned
* `14` initial `waitDisplayBufferAvailable()` returned
* `20` first post-startup VSYNC observed
* `21` first `Input_Poll()` returned
* `22` about to wait for the first 30 Hz build buffer
* `23` first build buffer became available
* `24` first `SWOS_Tick30()` returned
* `25` first loop `SWOS_Draw()` returned
* `26` first loop `updateDisplay()` returned; EEPROM logging then stops

The write is followed immediately by `ReadEeprom()` so the marker is committed
before execution enters the next operation. EEPROM is intentionally not written
continuously after the first completed simulation frame.

## Pass 24H: SWOS_Init EEPROM bisect

Pass 24G EEPROM dump contained only one programmed byte: EEPROM 0x07ff = 0x10.
That means execution reached the call to SWOS_Init() but never reached the 0x11
"SWOS_Init returned" marker. Pass 24H therefore instruments SWOS_Init() and
SWOS_ResetKickoff() internally when built with UZESWOS_ASSET_STAGE=1.

Build and run:

    make clean && make UZESWOS_ASSET_STAGE=1

After the fault/reset, save EEPROM or reboot while holding SELECT. The final byte
at 0x07ff identifies the last completed checkpoint:

- 30 entered SWOS_Init
- 31 basic match/restart fields initialized
- 32 referee/card/substitution fields initialized
- 33 pitch/kick state initialized
- 34 TeamDb demo tactics read
- 35 counters and player flags initialized
- 36 packed roster identity array cleared
- 37 all roster identities assigned
- 38 SWOS_ResetKickoff returned
- 39 SWOS_Init complete

Inside SWOS_ResetKickoff:

- 40 entered SWOS_ResetKickoff
- 60..75 about to call placePlayer(0)..placePlayer(21), respectively
- 41 all 22 placePlayer calls returned
- 42 kicker/mate lookup completed
- 43 kickoff player positions completed
- 44 ball/restart state completed
- 45 controlled-player selection completed
- 46 snapCamera / kickoff reset completed
- 4F no valid kicker early-return path

The main.c 10/11 markers are retained around SWOS_Init as an outer sanity check.

## Pass 24L diagnostic
For Stage 1 corruption diagnosis, see `README_24L_DIAG.md`. The TeamDb first-write trap now runs inside every SWOS_Init/kickoff breadcrumb and captures a 32-byte SRAM neighborhood plus addresses of the framebuffer, HUD, and input globals.

## Pass 24N crash fix

The immediate pre-match crash was traced to mutual recursion between
`baseFormation()` and `tacticTarget()` while `TeamDb_MatchReady()==0`.
Pass 24N uses a direct ROM 4-4-2 fallback until the TeamDb tactic cache exists.
See `README_24N_FIX.md`.
