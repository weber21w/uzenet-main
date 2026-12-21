# Golden Axe Warrior for Uzebox

For the current development state and Linux migration notes, start with
[HANDOFF.md](HANDOFF.md) (updated 2026-11-01).

A native C port in progress, using `../Zelda3/` as the hardware reference:
ATmega644 at 28.63636 MHz, 128 KiB SPI RAM, SD storage, and Bootloader 5.
Audio uses a custom SMS PSG mixer with no FM.

Local build 2 adds the southern copse and eastern road alongside the northern
service house and golden apples. It expands checkpoint/world capacity and
preserves shared co-op progress across death and checkpoint retry.
The published UzeNet catalog release is still build 1.

**Playable now:** thirty-nine connected outdoor screens and three interiors,
with a Solo/UzeNet title screen, NPC conversations, two shops, inventory,
free and paid inns, priest checkpoints, solid-tile collision, corner guidance,
animated weapon attacks, distinct enemy movement, aimed enemy projectiles,
directional shield deflection, hit knockback, invulnerability, drops, a live
health/magic/horns/items HUD, pause, death, and restart. This is the first playable section,
not the complete game. Enemy movement/firing timings come from the ROM.
Encounters now support seven actors: the west road has all six slimes, the
eastern graveyard all three floor changers and three snakes, and the western
clearing all four axe enemies and three splitting slimes. Dynamic splits
use the same seven-actor pool; a full pool applies the hit without creating another
clone.
Enemy contact, projectile and pickup boxes, directional axe reach and the
axe's active damage fields follow the original collision code. Loot follows
the original tables and pickup amounts.

## Play

Launch `default/GAW.UZE` through resident Bootloader 5 on SD, in CUzeBox or on
the target Uzebox. Cold boot plays the original illustrated story. A, B or
Start skips to the original title artwork; Select on the title replays it.
Choose **Solo** or
**UzeNet** on the title screen, then **Continue** or **New Game**. Continue is
available only when a valid priest checkpoint exists. B returns to the mode
choice. A or Start confirms a menu selection.

| Control | Action |
| --- | --- |
| D-pad | Move |
| A | Attack; face an NPC and press to talk; confirm/close dialogue |
| B | Open inventory; close inventory/shop/dialogue |
| Start | Confirm title choice; pause/resume; cancel dialogue; retry after death |
| Select | Open/close the area map; open Return to Title while paused |

Face an incoming weak shot to deflect it with the starting shield. The shield
works while walking, but not during an attack. Stronger projectiles penetrate
it. Unblocked hits push you one tile away when terrain permits and interrupt
your current movement or attack.

Head west from the starting ruins into the village. Walk north through either
house door. The upper building has residents, a free inn on the right, and a
save priest in the center. The lower house has three residents. Face a resident
and press A; A confirms an offer, and Start cancels it. Walk south through the
interior doorway to leave. The shop on the left sells keys and magic feathers for
60 horns each, and magic oil for 130. Use Up/Down to select and A to buy.

B opens inventory. Select a feather and confirm its use with A to return to the
current checkpoint, or to the starting ruins if this run has no checkpoint.
Feathers work outdoors and are consumed. Keys and oil are carried and saved,
but locked doors and dark rooms are not yet in this section. Golden apples
are the fourth inventory choice. One apple restores all life, leaves magic
unchanged, and is retained if life is already full. Apples work indoors,
are personal in co-op, and are saved; you can carry one at a time.

Enemies can leave one horn, five horns, eight life, full starting life (24),
eight magic points, a freeze clock, a rare key, or nothing. The thirteen supported enemy types use their
original chance tables; horns cap at 255 and life/magic at 24. Horns no longer
heal. Rare key drops add one key below 99; larger shop-bought stocks stay
unchanged. Ten common monster types first show the original three-stage appearance
for 48 updates. They cannot move, shoot, hurt you or take local axe hits
until ready; clocks pause this appearance. Aquatic enemies and leaves keep
their separate behavior.

A fatal hit now holds the player's stationary pose for 90 updates and plays
original death effect `9A`. Game Over and its music appear afterward; press
Start again to retry from your checkpoint. Holding Start through the delay
cannot skip it. Battles continue during the delay, and a living co-op partner
can keep playing. The peer sees the defeat pose but enemies ignore the dead
player. Retrying in co-op preserves live quest, exploration and enemy-defeat
facts while restoring personal stats/items from the checkpoint. The original palette cycling during this wait is not yet reproduced.

Defeated enemies show their original four-phase burst for 16 updates before
their reward becomes visible or collectible. Pickups use extracted original
sprites, last six seconds of active
gameplay, and flash during their final two seconds. MP is shown on the HUD
and saved, although offensive spells remain unfinished. The free inn restores
life only. Resting also replenishes encounters, a native adaptation for this
limited section; the full original respawn rules remain unfinished.
Clocks freeze monsters in the current room for 255 updates (about 4.25
seconds), while existing projectiles continue moving. Frozen walking monsters can
still hurt you on contact. The flying enemy is harmless while frozen. The effect is shared in co-op and is transient.

The field south of the village now leads south again into the original
southern meadow, with three small slimes and an axe enemy. Its northern
opening returns to the field.

Continue east from the southern meadow at its northeastern opening to the
southern road, with two slimes and three axe enemies. Its eastern opening
now reaches the southern crossroads (three axe enemies, two small slimes
and a splitting slime); its southern opening reaches the lowlands (two small
slimes and a splitting slime). Both routes return to the road and preserve
cleared encounters through checkpoints and co-op handoffs. From the crossroads,
continue south into the copse (two axe enemies and three small slimes) or east
onto the eastern road (one axe enemy and three small slimes). Both return
to the crossroads. North of the northern
grove is the mountain foot, with bridges, water and the original ruins music.
From its southern entrance, walk north to enter the northern house.
Its shop sells a golden apple for 100 horns, keys for 60, and oil for 160.
The inn costs 20 horns and restores life only. The priest remembers this
location for Continue, death/retry and feather travel. The further northern
route remains unfinished.

The rocky pass north of the eastern river leads to a new northern grove
with two skeletons and two snakes. Skeletons move quickly, occasionally
rest for 64 fields, and can be struck by the axe only while resting. Their
contact damage is four life with the starting equipment.

The axe deals damage during its extended swing, then recovers. Recovery cannot
hit enemies. Small slimes have a shorter contact box than walking enemies;
the circling flyer has a larger body box. Axe reach differs by direction,
matching the original game's weapon boxes. An active axe swing can also collect
drops beyond walking reach. Horns and keys use narrower pickup boxes than
health, magic and clocks. Co-op awards an axe-collected reward only to the
collecting player; a clock still freezes the shared encounter.

Continue west for enemies.
From the western field, take the northern opening and cross the bridge to
reach the next area. The western enemy field now leads farther west to another
road, and the bridge now has an eastern route. Both have original enemy spawns
and collision. From the northern field, take the upper western opening into
a forest clearing with three stronger axe enemies. Continue west into an
accessible snake-and-leaf encounter. Leaf monsters can charge along an aligned
row or column. The eastern opening of the northern field leads to another
enemy field. The north exit reveals the southern edge of a forest; its
original tree barrier remains intact and the upper approach is not yet
included. Green/red snakes and the red snake's shield-piercing shot are
ported. The western snake-and-leaf road also leads west into the narrow
lanes, then north through their eastern corridor into the graveyard, with
strong axe enemies and splitting slimes. Continue east from the graveyard
into the forest maze, where three floor-changing monsters and two green
snakes share the paths. Their ground marks stay until the room is left, and
co-op players share those changes. Select shows the thirty-five outdoor
screens and visited rooms. Continue east from the eastern bridge into a river
encounter with a creature that surfaces, fires an eight-direction aimed shot,
and submerges. Its shadows are harmless and cannot be hit. Water blocks walking;
enemy shots can cross it. The original bridge-end obstacle remains intact;
obstacle interactions are still unfinished. Continue east along the lower
bank into the new river grove, where three axe enemies and another river
creature guard the banks. Cross the wooden bridge to reach the northern
bank; the western path returns to the previous river screen. Continue east again to the coast, with two river
creatures, two small slimes and a leaping sea enemy. The jumper fires an aimed
shot near the peak; face it with your shield to deflect it. Its body can be
hit during flight. The western path leads back to the grove.
Continue west from the western road to a clearing with four strong axe enemies
and three splitting slimes. Its southern opening leads to a riverside glade with four
splitting slimes. Both routes return to the western road. The narrow northern path from the
western clearing now leads into a junction with four strong axe enemies and a
circling flyer. Continue north through it to reach the western lanes, completing
a loop. The flyer steers toward the player while orbiting and fires a shieldable
aimed shot every 128 active updates. It has four HP and deals six contact damage.
A clock pauses its flight and body damage; shots already in flight keep moving.
From the southern glade, head east to the river bend with three axe enemies and
two splitting slimes. Its northern path reconnects to the western road. Head
south from the glade to reach the ocean shore, with two splitting slimes and
another leaping sea enemy. The narrow northern opening leads back to the glade.


From the eastern graveyard, take the northern passage into the statue forest.
Four floor-changing monsters share the maze with two stone statues. The
statues fire aimed, shield-piercing shots; dodge them or use a clock to pause
both statues and monsters. Their timing, freeze effect and changed ground are
shared in co-op and survive an authority handoff. The southern opening returns
to the eastern graveyard. Continue east through the large clearing, with two
floor-changing monsters and three snakes, into the eastern forest with two
charging leaf monsters and three snakes. Its southern path reaches the upper
part of the northern woods. Head west from there to the temple approach, with
two snakes and two more firing statues. The eight return routes are connected.
From that upper woods path, head east to the snake grove: four green snakes
and one red snake guard the passage. The west opening returns to the woods.
The village's southern opening leads into a field with four small slimes and
one axe enemy; go north to return. East of the ocean shore is another shore
screen with three small slimes and one splitting slime. Its west opening
returns to the ocean shore. These branches add fourteen original enemies.

The temple doorway and dungeon interior remain unfinished.

The priests share one checkpoint across two standard Uzebox EEPROM blocks.
The saved building determines the return location. It preserves
health, magic, horns, items, explored rooms, and defeated enemies. Continue and death/retry
restore it outside the service building. To change modes or start fresh, pause
with Start, press Select, and confirm Return to Title. Choose New Game there.
This keeps the checkpoint until you save again. A formatted EEPROM with two available
blocks is required. The game reports save failure and never formats EEPROM itself.

Checkpoints use one current 60-byte layout with a 48-bit explored-room mask.
Current checkpoint tag 21 stores all 161 original spawn flags, with room for 360.
Runtime encounter storage and exploration support up to 48 rooms. One CRC covers
both EEPROM blocks; missing or corrupt halves reject the complete checkpoint.
Enemy flags are packed only for original spawn slots, so rooms without monsters
and empty slots do not consume checkpoint bits. It stores health, magic, horns, items,
quest facts and all forty-two rooms' visited/encounter state. Old development
save layouts are not loaded or migrated; start a new game if an earlier test
checkpoint is present. The EEPROM blocks are written only when saving at the priest.
Offensive magic, equipment upgrades, locked-door/dark-room interactions, and the rest of the world remain unfinished.
Music and sprite patterns load from SD through Bootloader 5 into SPI RAM.
Room maps stream from SD into a reusable SPI cache on entry. Co-op packets
use two separate SPI staging slots and one shared internal scratch buffer. Background
pixel tiles and SFX remain in flash.
Room links, encounters, loot, terrain and pose descriptors occupy 4,836 SPI bytes.
Twenty-four dialogue strings also live in this CRC-checked metadata bank.
HUD labels, startup/error messages, and the byte-pair dictionary stay in flash.
`SPI_TEXT` marks resident dialogue in `game/texts.def`; `TEXT` marks local text.
The packed text uses 484 flash bytes and 716 SPI bytes, preserving all 72 messages.
Open dialogue no longer forces a full-room redraw every frame; closing it
restores the covered rows, and the talk/link prompt area is refreshed explicitly.
A 16-byte cache serves terrain and dialogue lookups; 31 frequent pose descriptors also have
a compact 329-byte flash cache. The remaining descriptors stream into a
19-byte temporary buffer. Admission and pattern decoding share a workspace
to keep stack use bounded. Pixel blitting remains in assembly.
Collision row indices and flags are resident in SPI RAM; collision checks
do not read SD during gameplay.
See `game/PORTING.md` for the source
observations and the remaining porting work.

Two-player co-op shares a room's authoritative enemies, projectiles, deaths and
drops. Each player moves independently and sees a blue-tinted peer when together.
Axe hits trust the attacking client's observation; friendly fire is disabled.
The resident player leads the battle, with handoff on departure or reconnect.
Health, magic, money and consumables remain personal. Typed pickup receipts
award only the collecting player, once. Both devices need the same build
and a provisioned custom UzeNet UART v4 Room connection with the included
API 6 ESP reconnect fix. See
[network/README.md](network/README.md) for setup, tests and snapshot-latency
limitations. Public-server and physical hardware operation remain unvalidated.

## Original title and story

The front end includes the original full-color title artwork and all three
story illustrations, original font, and all 56 source text lines. Cold boot
plays the story; A/B/Start skips it. Select on the title replays it. Up/Down
or Left/Right selects Solo/UzeNet, then Continue/New Game/Back. Continue is
hidden when no valid checkpoint exists. B returns to mode selection.

The story scrolls one pixel every six fields beneath fixed illustrations,
keeping the original double-spaced text. Native twelve-step DAC fades cover
startup, picture changes and program transitions. Music continues through
fades, and brief action-button presses are retained until the transition ends.
The presentation lasts about 101 seconds, excluding SD loading.

A source-ROM check confirms the title's flames are static artwork; only the
start prompt flashes during its stable display. Our blinking mode cursor
replaces that prompt. Fades use the Uzebox DAC masks, rather than a cycle-exact
reproduction of the SMS palette ramps. Story audio is the 6,000-field original
boot trace and stops silently at its end; title music uses the original `81`
stream.

Title and story each have their own flash program, following the Zelda3
front-end design. Their 21,881-byte SPI audio bank is discarded when gameplay
loads its complete 89,976-byte catalog. Four reserved SPI bytes carry and
consume the mode/start request across BL5 resets. Returning to title stops
networking and reloads the front end, preserving the EEPROM checkpoint.
The idle title does not repeatedly reprogram flash; story replay is explicit.

| Active program | Flash bytes | Static SRAM | SPI audio bytes |
| --- | ---: | ---: | ---: |
| Title | 39,070 | 1,963 | 21,881 |
| Story | 50,364 | 1,963 | 21,881 |
| Gameplay | 60,110 | 3,592 | 89,976 |

Only one program occupies application flash at a time. Gameplay has 1,330
flash bytes free below the BL5 boundary. Its additional resident SPI assets
use 16,240 bytes plus 8 bytes of alignment padding.

## Build and test

Keep the supplied ROM at `assets/Golden Axe Warrior (1991)(Sega).bin`.
The build validates its SHA-256 and extracts graphics and audio locally.
Generated assets and machine snapshots stay under `default/.build/`.
The shared kernel and Zelda3 project are not modified. Front ends use a
generated private copy of Mode 3 with balanced fine-scroll setup; gameplay
continues to use the stock kernel.

Use Python 3.12+, Pillow, AVR GCC, and a host C compiler. `AVR_BIN` overrides
the AVR tool directory; `CC` selects the host compiler.

```text
python -m pip install --target default/.build/python -r requirements-audio.txt
python tools/build.py
python tools/trace_audio.py
python tools/check.py
python tools/check_combat_source.py
python tools/check_hitboxes_source.py
python tools/check_statue_source.py
python tools/check_forest_routes_source.py
python tools/check_village_source.py
python tools/check_shop_source.py
python tools/check_loot_source.py
python tools/check_river_source.py
python tools/check_river_grove_source.py
python tools/check_sea_coast_source.py
python tools/check_emulator.py
python tools/check_frontend.py
python tools/compare_spi_renderer.py --text-only
python tools/check_network.py --house-only
python tools/check_network.py --southern-extensions-only
python tools/check_title_source.py
```

`tools/check_emulator.py` starts its own hidden CUzeBox process, uses a private
API port, and terminates that process afterward. It requires the private BL5/SPI
emulator built by `tools/build_network_test.py`. The regression loads genuine
bootloader services and the complete deployment bundle with streamed assets.

On this machine Python is at
`C:/Users/lwebe/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe`.
The installed 32-bit compiler/emulator tools require execution outside the
sandbox due to Windows DLL relocation errors.

Flash is limited to 60 KiB for Bootloader 5. The linker reserves at least
480 bytes of SRAM for the stack. The build prints actual flash and SRAM use.
The network-enabled game currently uses 60,110 flash bytes and 3,592 static SRAM bytes.

## SD and SPI RAM music

Copy only `default/GAW.UZE` to the SD card root, keeping that filename.
The build appends the ROM-derived music bank to this same file; a separate
`GAWMUS.DAT` is no longer needed. Its intermediate copy stays in `default/.build/`.
In CUzeBox, enable resident Bootloader 5 and 128 KiB SPI RAM, then launch
GAW through the bootloader's SD browser. The title, story and gameplay programs load through BL5 from the same file.
The 369,664-byte bundle contains three independent application images: title,
story and gameplay. Each has its own program length/CRC and a padded 60 KiB
program slot. BL5 replaces application flash when changing programs and keeps
its own boot region intact. Gameplay music stays at sector 121 (byte 61,952);
a disposable front-end music bank and the embedded applications follow it.
The map/sprite asset bank begins at sector 584 (byte 299,008).
All SD access and program loading use resident BL5 services.
BL5 version 5.0.6 or later provides all SD/FAT operations; no second FAT
implementation is linked. Startup borrows 512 bytes of sprite RAM tiles as
the sector buffer, then restores normal rendering. It checks the bank header,
length and CRC, copies the complete 89,976-byte catalog across both SPI RAM
banks, and verifies the external copy before enabling music. The music region
is `[0,89976)`. Sprite patterns occupy `[89984,98944)` and the current
768-byte room map occupies `[98944,99712)`. Two 128-byte network staging
slots occupy `[129056,129184)` and `[129184,129312)`. Metadata occupies `[100000,104836)`. The 1,676-byte collision
bank occupies `[110000,111676)`, leaving 24,588 free bytes split around the banks,
before the four-byte overlay handoff at `[131068,131072)`.

The gameplay bank uses a lossless dictionary of 256 complete PSG command
frames. It retains all 13 tracks while reducing their resident data from
119,317 to 89,976 bytes. Loop boundaries and ordered writes are preserved;
the title/story audio remains in its separate uncompressed disposable bank.

Foreground code reads PSG command frames from SPI RAM. The HSYNC mixer only
synthesizes tones/noise and never accesses SPI. SD reads occur on room
changes; ordinary movement and combat read the resident SPI data.
It streams PSG register commands. All 13 music requests (`81`–`8D`) are compiled
from the original sound driver through their natural loop or ending. The
build accepts a loop only when all 512 driver RAM bytes and PSG registers
repeat, then verifies a second complete traversal. Intros play once; loops
preserve PSG state; one-shot tracks end in silence. There is no arbitrary
60-second cutoff or restart. The AVR runs the compiled player, not Z80 code.

The six implemented SFX now use original driver priorities, channel ownership,
and natural release frames (5 for attack, 6 for hurt, 14 for kill, 11 for shield,
19 for pickup). Lower-priority events cannot truncate a higher-priority effect;
equal priority retriggers. An effect retains its channels through silent gaps,
including the muted tone that clocks noise. Music noise writes cannot reset a
noise effect; music resumes when that channel is released. This remains one
priority-selected native effect, rather than the original driver's three
concurrent effect states.

The title uses `81`; starting ruins and village use `84`; outdoor fields use
`82`; village interiors use `87`; death uses `8A`. Room choices are read from
the source snapshots' current-music field `$C065`, rather than guessed.
Staying on the same track does not restart it. Pause, map and dialogue mute
and suspend playback; closing them resumes the same position. The catalog
already contains dungeon/boss/event pieces for future gameplay expansion.

Both the original-art front end and gameplay now require BL5, SD and SPI RAM.
`default/.build/gameplay.uze` is a development application image; use the
private BL5 test fixture with the complete root `GAW.UZE` for its assets.
The native fallback menu remains available when music cannot load, but the
world cannot render without its SD assets. `MUSIC LOAD ERROR` reports:
1 incompatible/missing BL5, 2 SD mount failure, 3 missing `GAW.UZE` on the SD
root, 4 missing 128 KiB SPI RAM, 5 invalid/truncated/corrupt data or failed
external-memory verification.

Room transfers borrow the same 512-byte RAM-tile sector buffer. The screen
stays blank until the new room is composed; no extra sector buffer is allocated.
A saved FAT cursor avoids repeating the full file seek on every room change.
Each record is checked against its build-time CRC and read back from SPI RAM
before it becomes visible. UART traffic and foreground music/SFX updates are serviced during transfer
and CRC work. Those audio fields are consumed once; gameplay does not catch
up through a hidden battle after loading. On failure, `ASSET LOAD ERROR` stops gameplay and disconnects co-op;
A retries the room and Start returns to the title. The music catalog is kept
intact during room loads and retries.

`python tools/check_storage.py` uses a private emulator and genuine BL5
services to check SD-to-SPI loading, byte-exact external memory, live playback,
all 25 streamed maps, the resident sprite bank, music preservation, corrupt-room
freeze/retry, corrupt/missing media and absent BL5. It also checks area music changes and
captures actual AVR PWM output to `default/.build/storage-test/*.wav`,
including a twelve-second `audio-preview.wav` with area music and attacks.
`--assets-only` skips the intro replay and audio capture.
`--bundle-only` also runs the complete original-art front-end test through
BL5's SD browser, checking story/title/game swaps, held-button protection,
current checkpoint validation, UzeNet selection and byte-exact SPI-bank replacement,
without repeating the audio recordings.
Run `tools/build_network_test.py` first
to build its private emulator. Physical SD/SPI hardware remains untested.

## Audio design and evidence

The production mixer is `audio/sms_mixer.S`: three 16-bit square-wave phase
accumulators plus a Sega-style 16-bit noise LFSR. A logarithmic volume table
scales all four voices into unsigned 8-bit PWM. It uses only the registers permitted by the
Mode 3 hook and performs no SPI transfers. Foreground code prepares channel
parameters; the VSYNC callback installs a complete update without masking
foreground video interrupts.

Like Zelda3's mixer, equalization slots hold the previous sample. Phase steps
compensate for 253 synthesis scanlines per 262 output slots. HSYNC takes 217
cycles with its sync-high instruction at cycle 127; pre/post equalization
takes 66 cycles with the edge at cycle 60. These are checked on linked AVR
instructions, including both LFSR paths and all channel polarities.

The ROM's sound driver was found in bank 6, mapped at CPU `$8000`. The extractor
executes it offline using [kosarev/z80](https://github.com/kosarev/z80); there is
no Z80 emulation on the Uzebox. `assets/audio/usage.json` records 3,600-frame
isolated traces for 13 music requests and 29 SFX requests. The production
parameter publisher accepts all 151,200 frames, plus 6,000 original boot
frames used for the illustrated story. This is not complete gameplay
coverage: overlapping SFX, fades, other control requests, and long-running
loop behavior still need validation.

The implementation intentionally targets this game's needs:

- Audible tones in these traces use periods 13-1015. Tone/periodic-noise
  periods below 8 are flagged as unsupported rather than silently accepted.
- Observed noise controls are 2, 4, 5, 6, and 7. White noise uses feedback
  bits 0 and 3; periodic noise recirculates bit 0. Noise writes reset the LFSR.
- SFX `90`, `94`, and `9A` use white noise with tone-2 periods below 8, including
  zero. Those high rates are approximated with at most one shift per scanline.
  Noise coupled to tone 2 follows its frequency, not its exact divider phase.
- Frame updates coalesce intra-frame writes; no band-limited or analog-chip
  model is attempted. Auditory comparison is still required.

`audio/sms_psg.c` also contains a host reference synthesizer. Its sample
routine is discarded from the AVR image by section garbage collection.
The host tests compare 327,680 reference samples against a separate tick-level
oracle, then test the production publisher against all extracted commands.
These tests validate implementation behavior, not electrical chip equivalence.
The PSG register/LFSR reference is [SMS Power's SN76489 documentation](https://www.smspower.org/Development/SN76489).

## Verification

The flying enemy is checked against 2,048 updates of the original steering and
firing routine, including fractional centers, velocity resets, edge damping and
clock/hit pauses. Native loot is compared with all 3,328 outcomes from the
original death routine across thirteen enemy types.

Native tests cover thirty-nine outdoor screens and three interiors, walls, pause, combat damage, drops,
invulnerability, restart, enemy movement/firing timing, projectile damage,
pool limits, splitting enemies, north/south travel, map controls, buffered
attacks, directional shielding, wall-limited knockback, conversations, inn healing,
checkpoint serialization/corruption rejection, shop transactions,
inventory/feather controls, horn limits, and the actual tile compositor.
The complete encounter oracle checks all 161 original spawn IDs and HP.
Packed co-op checks exercise all legal kind/HP/direction/stun combinations,
full-byte timers and malformed-record rejection. The paired encounter run
(`tools/check_network.py --encounters-only`) passed trusted seventh-slot kills,
takeover/re-entry, terrain/statue handoffs and SPI-bank readback under packet faults.
The extensions regression (`tools/check_network.py --extensions-only`) also
passed each new area's actual travel, out-of-position guest kill, takeover,
re-entry and highest visited-bit synchronization. A real AVR priest-save check
preserved all 39 visited bits and the last meaningful encounter flag.
The southern extensions regression exercises both new routes, trusted guest
kills, takeover/re-entry, exploration bits 35-38 and resident-bank integrity
under packet faults (`tools/check_network.py --southern-extensions-only`).
A source-asset oracle checks all 42 background maps, all 80,640 player/enemy/projectile
collision flags, all three fully marked terrain maps (68, 45 and 105 plots), and all 100 sprite poses in both tile windows with clipping
and peer tint. Another pixel oracle checks all 72 packed UI messages against
the readable strings and original font. The
packed renderer also reproduced 22 earlier captured scenes pixel for pixel.
The source combat probe checks 20 fixtures directly in the supplied ROM:
four directions each for shield deflection, rear hits, hits while attacking,
and both strong projectile types. Sound tests cover
123,994 frames across all 13 SPI music tracks against independently executed
original-driver traces, covering multiple natural loops and endings, then
12,000 frames of music/effect replacement and pause/resume, in addition to
the PSG reference and extracted-driver tests described above.

The compiled AVR ROM passes CUzeBox room-traversal, single-field attack/pause
input, north/south round trips, map freeze, and controlled enemy projectile,
shield, and knockback checks. Village checks exercise doors, the walk to the inn,
healing, save errors, EEPROM writes, reboot restoration, corrupt-save rejection,
shop purchases, one-field B presses, saved inventory, and feather travel.
The simulation keeps pace with video fields; paused-emulator sampling can
include one boundary update. Crowded scenes can
render less frequently. The emulator screenshot is saved under
`default/.build/emulator/gameplay.bmp`. No physical-hardware or listening
comparison has been completed.

The two-player test additionally checks trusted out-of-position hits, matching
battle confirmations, single contested drops, personal wallets, shared facts,
shared freeze clocks and leaf-charge state, room-16 travel, wider visited facts, personal keys, shared terrain, river-room travel, surfacing phases and aimed shots,
no friendly fire, room authority handoff and disconnect/rejoin under delayed,
lost and duplicated traffic. Its report is
`default/.build/network-test/results.json`. It uses the included API 6 ESP fix.

Release packaging embeds UZROMID1 catalog identity in each frontend payload
(20 bytes included above) and declares all appended banks in the UZE header.


## Dungeon implementation in progress

The first labyrinth has a separate offline extraction and native bank reader.
`python tools/check_dungeons.py` captures its sixteen source rooms, verifies
all background pixels and collision/metatile data against the supplied SMS ROM,
and checks the C reader on the host and AVR. It writes
`default/.build/dungeons/lab1/LAB1.DAT` and a manifest. The original entrance is
in outdoor source room 185, reached through source 184 east of the eastern road.
The [first-labyrinth map](https://tartarus.rpgclassics.com/gaxwa/images/lab1.png)
is a visual cross-check; the supplied ROM is the asset and behavior reference.

There is now a **separate native combat workbench** at
`default/dungeon-preview/GAW.UZE`. After a normal local build, generate and check it
in this order:

```text
python tools/check_dungeons.py
python tools/build_dungeon_preview.py
python tools/check_dungeon_routes_source.py
python tools/check_dungeon_combat_source.py
python tools/check_dungeon_preview.py
```

Run the preview through resident BL5 with its own `GAW.UZE` on SD. It opens
directly in the entrance room. D-pad moves with collision and corner guidance;
A attacks; Start pauses or retries after defeat; Select inspects the next room
and B the previous room. These room-selection controls are for inspection.
Normal walking around the entrance obstacle, north into room 212, and south back
to 228 is verified against the original game with its actors and puzzle state
intact. Other geographic neighbor candidates have not all been proved as doors.

The preview uses the native renderer, BL5 sector streaming, SPI-resident sprite
patterns/maps/collision/metadata and music, and the same PSG-only HSYNC mixer.
Its 144 dungeon background tiles plus the native HUD/font fit in one 207-tile
flash graphics window. It retains the complete 256 x 160 field and three HUD
rows. Types 67, 71 and 95 now have original sprites, native movement and combat,
source loot, protected appearance, contact damage and defeat bursts. The first
key-room encounter (source 229) contains its three bats and two guards; clearing
all five creates the key at (128,96). It can be collected once per run and does
not reappear on a room revisit. The other two key rooms (197 and 147) now work
too. Clearing room 164 opens its north gate into 148; clearing room 181 builds
its bridge. Both changes update graphics and collision, survive room reloads,
and travel with shared quest facts. Unsupported monster types are omitted in
this workbench, so other rooms are not complete encounters.

The emulator check verifies all sixteen streamed maps, 655,360 rendered
source background pixels, forty actual source sprite poses, movement, pause,
axe damage, contact/defeat/retry, all three key rewards, gate/bridge artwork
and travel, audio and the compiled
217/66-cycle mixer paths. Inspection images and a hash-bound report are in
`default/.build/dungeon-preview/emulator/`.

The combat source check compares 248 motion fields, 400 type-95 decisions and
32,805 bat collision decisions against original routines. The build checks all
768 guard/bat/bizarrian loot outcomes. Protocol tests cover actor snapshots,
trusted moved-target hits, atomic rejection of malformed state/facts, duplicate
suppression, three shared-key receipts and geometry takeover. Native RNG,
wing animation scheduling, bat slowdown/rest timing and the restarted 33-field
type-95 windup remain adaptations rather than a claim of identical whole-game
simulation. Original sprite-palette differences between rooms are preserved.

The workbench is **not connected to the main game yet**. Enemy type 74
and boss 104, remaining doors/locks/torch puzzles, chests, equipment
and crystal rewards, checkpoint storage and live co-op bank handoff still need
implementation. Type 95 is a killable six-HP monster; earlier notes incorrectly
called it a spring trap. Spring traps are a separate room-tile hazard. The sixteen
rooms require expanded world state and a program-bank handoff in the main port.
Building the preview preserves `default/GAW.UZE` and restores the generated
production headers; build and test it sequentially with other asset operations.
It has no live UzeNet connection, checkpoint persistence or catalog identity and
has not been published. The protocol support above is tested independently.
Interior asset enumeration retargets the original room loader offline; this
does not demonstrate that puzzles have been solved or bypass them in gameplay.
