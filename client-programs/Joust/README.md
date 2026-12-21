# Joust 7800 C gameplay port - v1 development (iteration 127, local changes)

## Fire, sprite priorities and compact score strip

Fire now disappears after the bridge burning/reforming choreography finishes.
The original ROM keeps its edge flames running; this presentation change follows
our requested behaviour without changing its event scheduler. Players and mounted
enemies are submitted first. Riderless birds, explosions, troll, score popups and
fire consume the remaining rendering budget, with fire last.

The base platform now has a black score strip. Two-player games alternate P1/P2
about every two seconds; single-player always shows P1. The six variable score
digits remain, while the ROM's fixed final zero is omitted. Lives appear on the
same line as L9 (or L127). The strip is protected from sprite overlap.

AVR-emulated platform pixels contain all three original inks: gold, dark brown
and olive, each mapped to its nearest distinct Uzebox DAC colour. The dark brown
is subtle but present; see `generated/platform-capture-colours.json`.

The normal build produces `default/JOUST78.UZE`. It retains 48 networking RAM
tiles and a 257-byte stack reserve, using 61,356 flash bytes. Local play retains
51 tiles and 263 stack bytes, using 56,688 flash bytes. Compact extra-font storage
and removal of scenery hidden behind the score strip provide space without
removing printable ASCII support.

`default/native/iteration127-verification.json` records 5,420 fields across 13
network rendering cases, five local cases, 19,200 flat/native parity frames,
UI checks and paired late join/BACK/QUIT checks. DAC/source pixels, sync,
compositor deadlines and admission checks pass. Rendering tests retain at least
51 untouched stack bytes; the paired network scenario retains 48. Physical
hardware remains untested. These changes have not been published.

## Existing arcade sample masters

Found 23 WAV masters in `../demos/joust-full-quality.zip`, plus older raw PCM
under `data/pcm`. `generated/arcade-audio-inventory.json` records sample headers,
durations and the archive hash without changing the masters. The long skid clip
needs loop selection before encoding. Use these recordings for the proposed dual
4-bit SPI RAM SFX backend; production audio is still disabled and the complete
hsync scheduler, sample encoder and loader remain to be implemented.

## Pixel bridge edges and spawn pads

Local changes after published build 2 follow the ROM's moving bridge-strip
coordinates at single-pixel resolution. The original strips stop retreating;
the later "reforming" event moves the flames back towards the screen edges,
without regrowing the bridge strips. The previous tile-wide clearing also
removed scenery from the row below the bridge and now is gone.

All four spawn pads follow their display-list graphics/palette bytes: grey,
yellow, green and white. The $B6 and $BA source pictures have the same outline
but use different source inks; yellow $1E and white $0D remain distinct.
An independent ProSystem run of the original ROM checks 39,680 pixels across
31 bridge positions and all four pad states, with zero mismatches after
palette conversion. See `generated/dynamic-scenery-reference/`.

Small recipes patch existing background tiles instead of adding sprite
commands or storing 54 extra complete tiles in flash. These temporary tiles
share the 48-tile networking pool (51 local); admission includes them and
sprites can reuse them. The permanent tile count and static SRAM are unchanged.
Glyph semantic IDs move to $A0 so expanded scenery does not collide with text.
Disabling GCC's small-function inlining and sharing spawn-state update code
provide flash space. This source change has not been published.
The networking build uses 61,398 flash bytes, 48 RAM tiles and a 257-byte
stack reserve; local play uses 56,716 flash bytes, 51 tiles and 263 stack bytes.
`default/native/iteration126-verification.json` records 5,120 video fields across
12 networking cases, four local rendering cases, 19,200 flat/native parity
frames, 31,717 independent ROM routine cases, and paired late-join/BACK/QUIT
checks. Rendering/source pixels, sync, admission accounting and compositor
deadlines pass; physical hardware remains untested.

## Audio: dual 4-bit SPI RAM feasibility

The current native ROM uses a null audio mixer. Sound checks validate the
portable scheduler/tables, not audible TIA sound. The portable sequencer also
approximates pitch/envelope progression; its original $FD/$FE commands and
loop/transition lifetimes need faithful handling before sound parity is claimed.

MegaBomber's current direct mixer is hybrid: one 4-bit adaptive voice and one
2-bit auxiliary voice, with a 224-cycle normal-hsync contract. Both decoders
take 30 cycles. `tools/check_dual_adpcm4.py` adapts the auxiliary decoder to
4 bits and shares the original 512-byte lookup table. It assembles and executes
5,000 randomized decoder/address cases, independently checks both decoded
samples and state updates, and preserves SPI write intervals of 20/28/22 cycles.
The donor source/table are snapshotted under `audio/megabomber-reference/`;
MegaBomber and the shared firmware remain untouched.

This is an isolated feasibility probe, not an enabled audio backend. Two
4-bit effects need eight compressed bytes per eight output samples, versus
the donor's six: four two-byte SPI transactions rather than three. Its last
two scheduler phases must be redesigned, retaining both stream boundaries,
normal and half-line sync edges, and Joust's UART2 polling/PA7 flow control.
The video mode has an 18-cycle wait with a 224-cycle hsync mixer, so the timing
contract is plausible but requires complete AVR timing and audio-output tests.

The proposed backend has two interchangeable SFX voices and no music
transport, using the ROM's two-channel priorities and stop/mute events. Capture
the 19 original effects independently, including loop and chain boundaries,
then encode them with MegaBomber's custom 16-state ADPCM format, not IMA ADPCM.
At about 15.2 kHz, each stored second costs about 7.6 KB; two active voices
consume about 15.2 KB/s. Match the encoder rate to Joust's measured normal
audio-producing scanlines rather than assuming the donor's sample clock.

Budget roughly 32-48 SRAM bytes for FIFOs, predictors, stream cursors and bus
state, plus decoder/control flash. This needs explicit savings before keeping
all 48 networking tiles. SPI RAM also needs a sample-loading path: a standalone
UZE download does not populate it. SD/foreground SPI users must suspend audio
at a quiescent boundary. No production audio, sample pack or loader is enabled
by this prototype; `generated/dual-adpcm4-feasibility.json` states that boundary.

## Hatched riders and lava layering (build 2)

Hatched riders and broken shells now snap to the ROM's eight-pixel display
zones. Using their unsnapped egg coordinates could put them up to seven pixels
inside a platform. Gameplay positions and collision calculations are unchanged.

Raised lava is drawn after clearing the retreating bridge edges, so those
clears no longer erase the lava in the troll's area. Bridge flames now blend
behind opaque scenery, matching their original display-list order. The original
keeps the edge-fire animation running; its visibility depends on the bridge
and lava covering it. Black flame pixels are discarded before sprite admission
because they cannot affect this background blend.

The 48-byte title mapping fits in unused background alignment space. This keeps
the networking build at 48 RAM tiles and 257 stack bytes; local play retains
51 RAM tiles and 263 stack bytes. Networking flash is 61,380 bytes. These changes
and the text/pterry changes below are packaged as v1 development build 2.
Both network peers must use build 2; build 1 remains in release history.
Official download: https://uzenet.us/api/roms/22/download
Validation is recorded in `default/native/iteration125-verification.json`:
12 networking rendering cases across 5,120 fields, four local rendering cases,
19,200 flat/native parity frames, and the actual-ROM title/menu checks.

## White text and original pterry frames (build 2)

Both score fields move one eight-pixel tile left. HUD, message and menu glyphs
use white, and the six score-popup variants contain only white numeral pixels;
the generated diagonal shadow is removed. Lives keep their existing positions.

Pterrys now use the ROM's 16-by-16 source box and unshifted origin, replacing
the 24-pixel box that moved the image four pixels right. All six frames in
each direction are retained: the ROM's left-facing graphics are not all
exact mirrors of the right-facing graphics. Frames 3-5 are the original
disintegrating defeat animation. The existing shared orange/red palette
approximation remains. `tools/report_joust_pterry.py` produces a ROM/current
comparison and checks all 3,072 source pixels after palette conversion.

White glyph sharing reduces the native background bank from 125 to 113
unique tiles. The expanded pterry/effect bank uses 43 unique tiles, and the
80-byte sprite descriptor table fits in the 224-byte background alignment
gap. Networking still has 48 RAM tiles and 257 bytes reserved for stack.
Release artifacts and publication checks are in `default/deploy-v1-build2/`.

## Gameplay audit against the original ROM

`tools/check_rom_gameplay.py` assembles the supplied disassembly with DASM,
requires a byte-for-byte match with the ROM, and executes its routines with
py65 against identical C gameplay snapshots. This is independent of the older
flat/native C parity check. The audit found and corrected the random generator's
initial accumulator ($B0, not the seed) and ROM page crossing, both ceiling-rebound
byte sequences, egg-wave selector/retry sequencing, wave-start counters inherited
from the pterry timer, carry into random lava sparkle scheduling, and autopilot
player-mount flap sounds. These affect randomized timing and ceiling movement; flap
lift tables and platform collision geometry already match the ROM.

The UzeNet version is **v1 development** until explicitly designated a release.
The actual Room compatibility build restarts at **1**. `NETWORK_BUILD` controls
that sequential ID; published incompatible development binaries must increment
it so old and new consoles cannot share a room. The source SHA-256 is recorded
separately in `default/native/network-source-sha256.txt`, instead of presenting
a random 32-bit fingerprint as the build number. Shared ESP firmware is untouched.

The corrected networking binary uses 61,420 bytes of flash, 48 RAM tiles and
257 bytes for stack. The independent ROM audit passes 31,717 cases and the
flat/native comparison passes 19,200 gameplay/view frames. Detailed validation
and development artifacts are recorded in `default/deploy-v1/`.

Known presentation gaps remain: one-pixel platform shake, sub-tile bridge
retreat, full spawn-pad substitutions, the compact original HUD, and optional
High Score Cartridge rankings/initials. Late join and BACK/QUIT are intentional
Uzebox additions. This audit does not claim whole-ROM, frame-by-frame equivalence.

## Nearest-DAC scenery colours (local build)

Static ROM scenery retains all six of its distinct colours: black, dark brown,
olive, gold, grey and lava red. Animated lava adds orange, giving seven combined
inks. Each maps to its independently nearest RGB332 value from the full
256-colour DAC gamut. This preserves 6 -> 6 static colours and 7 -> 7 combined
colours. In particular, dark brown no longer becomes black, and lava orange/red
no longer shift to accommodate egg colours. The restored dark pixels produce
125 unique native background tiles, up from 123.

`python3 tools/report_joust_color_losses.py` produces
`generated/joust_color_losses.png` and its JSON report. It compares the ROM RGB,
nearest full-gamut DAC RGB and actual build RGB for each gameplay ink. Orange
labels identify extra changes made by the fifteen-entry video palette; those
are not DAC limitations. Every major three-ink gameplay family retains three
distinct entries, but some families share entries across objects. Among these
audited inks, ROM colours $14 and $15 independently round to the same DAC value
$6C. No distinct scenery/lava inks collide after full-gamut rounding.

The theoretical DAC has eight red levels, eight green levels and four blue
levels. The video format has fifteen simultaneous palette entries. These are
separate constraints. RGB matches use the checked-in ProSystem NTSC reference
and squared RGB distance, without hardware-specific analogue calibration.

The asset descriptor and title-map tables now use ordinary program flash so
the larger background bank fits its existing alignment window. Sharing the
two sound-service paths and resolving known RAM-array bases before indexing
recovers the needed flash without changing audio-state or input semantics.
The background source range follows the ROM scenery count instead of a fixed
end index. Asset checks enforce the exact scenery colours and both unique-count
invariants; the independent ProSystem comparison matches 2,368 platform pixels.

The network ROM uses 61,390 flash bytes, 48 RAM tiles and 257 stack bytes. The
local ROM uses 56,698 flash bytes, 51 RAM tiles and 263 stack bytes. Current
hashes and checks are in `default/native/iteration122-verification.json`.
Shared firmware is untouched; this build has not been published or flashed.

## Spawn palettes and MARIA edge clipping (local build)

Protected players now follow the ROM's white/yellow/green/normal body palette
phases. Checking the second ink distinguishes Player 2's normal white/yellow/
magenta palette from a uniform white flash. Enemy spawn bodies use the original
uniform white. A rider changes colour only when its display-list palette is
explicitly switched to the body's palette; normal rider colours remain visible
during the other body flashes. These updates follow existing gameplay state and
do not change invulnerability duration or controls.

Sprite X coordinates retain the ROM's unsigned subtraction by 32. The native
compositor clips source cells through the $FF/0 boundary, rather than clamping
them onto the left edge or wrapping a partial cell to the right edge. Flames
use this clipping too. Spawn feet get the original right-facing one-pixel X
offset, and the troll moves its graphics two pixels up when targeting Player 2.

Two previously unused high tile-index bits encode the three tint colours;
source banks are checked against the resulting 64-unique-tile limit. Commands
remain four bytes and RAM usage is unchanged. Moving the 80-byte native asset
descriptor table into existing background alignment space pays for the code.
The title pair lookup moves back to ordinary flash, and the linker continues
to assert that the packed metadata cannot spill into the palette page.

The network ROM uses 61,434 flash bytes (six bytes free), 48 RAM tiles, and 257
bytes for stack. The local ROM uses 56,736 flash bytes, 51 RAM tiles, and 263
bytes for stack. Current hashes, video, UI and paired-network checks are in
`default/native/iteration121-verification.json`. Shared firmware is untouched.
This build has not been published or flashed.

Confirmed remaining presentation differences: platform shake lacks its one-pixel
horizontal movement; burning bridges retreat in eight-pixel cells; spawn-pad
display-list artwork/palette substitutions are incomplete; the eight-pixel HUD
uses two rows instead of the original four-pixel font's single row; the final
eight lava rasters are cropped by the 184-line mode. The EEPROM best-score page
does not reproduce the optional High Score Cartridge's complete ranking/initials
workflow. The title is resampled to fit the available tile pool, and all scenes
share fifteen DAC colours. Further native additions need flash savings first.

The union of every ROM palette is not a simultaneous visible-colour count.
`python3 tools/audit_joust_colors.py` measures the independent original captures:
the four gameplay samples contain 12, 14 or 16 exact RGB colours, reducing to
11, 14 or 15 with direct full-gamut Uzebox DAC rounding. The sets vary by frame;
these samples do not establish a worst-case bound or prove that one fixed
palette covers every phase. Palette decisions should preserve shared visible
families (including cyan/dark blue, yellow/white and red), with background and
actors using the same slots where appropriate. Fifteen slots alone do not
justify broad colour losses. Palette refinements need no extra rendering code.

## Contrast-aware ROM colours (local build)

The asset build now assigns each original MARIA three-ink palette jointly,
using perceptual colour distance, hue accuracy and retained contrast. Distinct
visible source inks cannot collapse or reverse their light/dark order. Scenery
and sprites share the same ROM-ink mapping. Black, sprite transparency and the
compositor's white-flash slot retain their existing meanings.

The fifteen DAC colours are tuned offline in
`assets/joust_mode13_palette.json`. Player 2 now has a pale yellow body and
darker magenta details; enemy riders keep a separate brighter pink. Egg shadows
use a warmer brown/red, with peach sharing the lava's orange slot. Player 1's
cyan is adjusted slightly. Original platform mapping and all three enemy bird
shades remain intact. Some shared-colour compromises remain, particularly lava
orange and the pale helmet/title yellow.

`generated/joust_color_comparison.png` compares original NTSC, previous Uzebox,
and current colours. Its JSON report records a 31.2% reduction in the chosen
weighted colour/contrast error; this is an offline diagnostic, not a hardware
colour-accuracy percentage. To reproduce the tuning and comparison:

```
python3 tools/optimize_joust_palette.py --write
make assets mode13-assets-check
python3 tools/report_joust_colors.py
```

The comparison tool needs Pillow; ordinary asset builds do not. All changes
are in generated graphics and host tools: no AVR rendering instructions, RAM
allocations or unique tile counts are added. The network ROM remains 61,390
flash bytes with 48 RAM tiles and 257 bytes for stack. Current hashes and checks
are in `default/native/iteration120-verification.json`. Shared firmware is
untouched; this build has not been published or flashed.

## Previous gameplay and networking verification

Iteration 119 ROM hashes and checks are recorded in
`default/native/iteration119-verification.json`: 5,120 network-profile video
fields, 2,520 local-profile fields, controller-driven UI/EEPROM checks, and
117 matching paired-console states including mapped names, paused late join,
BACK and QUIT. All pass; minimum native video stack guard is 56 bytes.
The network ROM uses 61,390 flash bytes, 48 RAM tiles and 257 bytes of stack
space. This iteration has not been published or flashed.

## Base HUD, title inks and high score (local build)

Scores and lives now occupy the base platform, not the top of the arena. Both
seven-character scores (including the ROM's implicit final zero) use row 21;
their four life slots use row 22. Existing flash glyphs keep this independent
of the sprite RAM tile budget.

The title decoder now reads 160A two-bit pixels rather than flattening them
into a one-bit silhouette. The light letters and dark red/brown shadow remain
distinct, with a blue animated border. Forty-five tiles hold the logo; PackBits
compresses the source and expansion occurs only on the title. The title map,
pair lookup and network START constants fill otherwise unused background-bank
alignment space, with a linker assertion preventing spill into the palette page.

The shared fifteen-color palette now preserves all three enemy bird tones:
olive, dark olive and light olive. Previously two source shades mapped to the
same entry, flattening their appearance. Egg/pterry brown shadows share dark red
to free that color slot. Normal player palettes remain the ROM's multicolor
families; fifteen shared DAC colors still approximate the original shades.

HIGH SCORE appears between the title and attract demo; SELECT opens it directly
from the title. The best score across both local players is saved on leaving a
game, using standard EEPROM block ID 0x4a78. Only its ID and three packed BCD
bytes are written. Command storage supplies temporary workspace; no persistent
score buffer or SRAM allocation is added. Demo scores are excluded.

Player and enemy flap physics now share the same routine to save flash, without
changing strength. Regression tests verify the ROM's 0x01dc player impulse,
0x26 gravity, a single impulse for a held button, release/repress, and the troll
blocking lift. Gameplay remains 30 Hz with 60 Hz scanout.

## ESP character mapping, status and faster admission (local build)

Joust checks SERVICE_INFO for display-name and compact-status support before
START. It uploads a custom ASCII map to the ESP: lowercase becomes uppercase,
letters/digits are retained, and unsupported characters become spaces. Original
profile names are unchanged. Old firmware displays UPDATE ESP FIRMWARE.

The online BACK/QUIT menu shows both player names, truncated to eight characters,
using existing flash background glyphs. PLAYER 1/PLAYER 2 remain as fallbacks
until metadata is known. Two names borrow the final 16 bytes of sprite-command
storage only while paused; the presenter reserves those four commands during
that interval. Names consume no RAM tiles and require no permanent name buffers.
The full ASCII renderer remains a development utility, but is no longer linked
into the native ROM. The network status and error bytes cost two static bytes.

Explicit tagged polling allows COMPACT_STATUS between input waits without
overwriting unconsumed grants. Polling retains the initial local input sample,
preserves the overall timeout, and never advances simulation on WAIT. Startup,
checksum, admission and terminal barriers retain their retry contracts. The
lobby distinguishes joining, readiness and synchronization. Long input waits
show WAITING INPUT/RECONNECTING after half a second; errors distinguish firmware,
desync, delay mismatch, synchronization and timeout cases where known.

Input delay remains fixed at two 30 Hz simulation ticks (roughly 67 ms). The
automatic policy is deferred pending the
separate firmware work: after admission the endpoint must wait for fresh delay
agreement and prime both consoles with it instead of retaining the solo delay.
The shared firmware changes made during investigation were removed at the user's
request; that checkout is owned by the other thread. Nothing was published/flashed.

Admission uploads borrow the first 22 command bytes while both presenters show
SYNCING GAME. Each request carries 16 state bytes, reducing a 1216-byte upload
from 608 transactions to 76. Storage remains borrowed until response AND TX
finish, including retries. Downloads and joint commit retain their existing
bounds; no second AVR snapshot is allocated. The packed gameplay image, carry
and completed-frame counter remain unchanged.

Sanitizer testing also caught an existing player-spawn read through the invalid
enemy timer index 0xff. Player mounts now initialize that unused timer from a
valid entry while retaining the invalid enemy-index sentinel.

## Full ASCII font development utility (iteration 118)

All 95 printable ASCII characters are available: A-Z, a-z, 0-9, spaces and
punctuation. `tools/joust_ascii_font.py` generates a 475-byte font with five
1bpp column bytes per character, plus `generated/ascii-font-preview.png` for
inspection. The existing ROM message-code decoder is unchanged.

For an alternative build, include `tools/native_mode13_text.h` in the native
presenter and use `joust_text.h` to call `JoustNative_DrawText(x, y, player_name, limit)`
after `ProcessSprites`, during the composition window. It reads a bounded RAM
string and draws opaque white-on-black 8x8 cells. It returns the character count,
clips at the right/bottom edges, and stops before exhausting RAM tiles. Uppercase
letters and spaces reuse existing flash tiles; other distinct glyphs use free
RAM tiles. Repeated characters within one call reuse their expanded tile.
There is no permanent font cache or tile reservation. The temporary cache uses
stack memory only. Non-printable/non-ASCII bytes draw `?`; UTF-8 is not decoded.
Live name transport and choosing where to display names are separate from this
font API.

The font fits without losing sprite capacity. The formerly flash-backed zero
image for palette, RAM tiles and VRAM is now cleared by an early startup loop.
These buffers retain their fixed SRAM addresses and appear as `.noinit` in normal
`avr-size` output; initialized data follows them, with linker assertions preventing
overlap. The startup clear runs before C/kernel initialization. No additional
fixed SRAM is allocated. That iteration used 60,246 flash bytes and 48 RAM tiles; local
play uses 56,974 bytes and 51 tiles. Stack space remains 259/263 bytes.

`make test` covers all 95 glyph rasters, mixed-case names, punctuation, bounded
input, clipping, tile reuse and exhaustion. `check_native_video.py` runs the same
font fixture as AVR machine code in addition to its scanout checks.
Current hashes and validation results are in `default/native/font-verification.json`.
Both ROM profiles pass their video stress scenes with no cadence misses,
sync errors, compositor overruns or source-pixel mismatches. The AVR font fixture
also passes a full-width mixed-case name with a 259-byte stack and 48-byte guard.

## Landing, text, palette and active-width corrections (local build)

The platform collision labels address overlapping bytes of an interleaved XY
table. They were incorrectly deinterleaved while retaining the ROM's byte-offset
point IDs. Correcting the table restores the egg's five-pixel visible bottom to
the ledge and also corrects pterry and shallow-contact points. Egg art retains
its original X origin rather than being centered inside the tile.

ROM messages use `ABCDEGHIJLMNPRSTUVWXYZK()` rather than an A-Z alphabet. The
presenter now translates those codes, preserves the ROM's zero/O shape and uses
the original message display-list rows 4, 7, 9 and 16. UI ASCII labels retain
their existing glyph ordering.

Normal player colors are restored by SetPlayersSpawnPalette when spawning
finishes: player one uses olive/cyan/blue, and player two white/gold/magenta.
The uniform yellow/green palettes are temporary spawn-flash states. The shared
15-color DAC palette now includes cyan and a closer blue instead of spending a
slot on near-black brown. Detailed spawn transitions remain simplified.

The native kernel holds each of 160 pixels for nine cycles, occupying all
1,440 active cycles. Leading/trailing filler is removed while keeping the
1,820-cycle scanline and 60 Hz field timing. The DAC check verifies every cycle
of each nine-cycle hold, including the final pixel. Shared kernel files are
unchanged. UzeNet retains 48 RAM tiles and uses 61,436 flash bytes; local play
retains 51 tiles and uses 58,220 bytes. These fixes are not yet published.

The remaining 24 bytes before the flash tile bank hold three sprite metadata
pointer tables. Unused native background remap entries after glyph Z are omitted
without changing UI glyph indices or SRAM addresses. New regression tests cover
the actual ROM collision-point pairs, resting eggs on all seven platforms,
English WAVE decoding, message rows, multicolor players and egg pixel origins.
Current ROM hashes and verification results are in
`default/native/fidelity-verification.json`. Both profiles pass their video
stress cases with no missed updates, sync errors, compositor overruns or pixel
mismatches, retaining at least the required 48-byte measured stack guard.

## ROM scenery and colors

Platforms and the visible floor now come from the original MARIA background
display lists, including tapered edges, internal texture and inset spawn pads.
The seven platform rectangles match 2,368 pixels in an independent ProSystem
capture after conversion to the shared 15-color palette. Reproduce this with
`tools/capture_7800_reference.py` and `tools/check_7800_scenery.py`.

Sprite colors use the ROM's GamePalette, the original common enemy bird palette,
separate player/enemy rider colors, and the egg, pterry, troll and effect palettes.
The NTSC RGB reference and its source are in `assets/atari7800_ntsc_palette.json`.
Mode 13 still approximates these shades with 15 shared DAC colors. Colored
protected-spawn palette transitions remain simplified; white flashes are retained.
Platform shake keeps the correct artwork but omits the original one-pixel
horizontal movement. Bridge retreat remains quantized to eight-pixel cells.

Deduplicated source art, four-byte native asset descriptors and packed work
metadata make room for the scenery without sacrificing RAM tiles. Fast source
opacity tables are retained. The palette conversion tables occupy their own
aligned flash section, avoiding padding between unrelated data.
The published iteration 116 build uses 61,380 flash bytes, 3,837 static SRAM bytes and 48 RAM tiles.
Twelve UzeNet video cases (5,120 fields) and five local cases (2,520 fields)
pass with no cadence misses, sync errors, compositor overruns or source-pixel
mismatches. Minimum untouched stack guards are 59 and 63 bytes respectively.
Hashes and results for this graphics revision are in
`default/native/graphics-verification.json`; the earlier deployment record is
retained separately in `default/native/verification.json`.
The graphics release uses network build ID 3364328118 with release tag
`2026-10-24.116.2`; only the four-byte build identifier differs from the
originally tested graphics ROM. The catalog requires increasing build IDs.
This release is published at https://uzenet.us/api/roms/22/download; the public
ROM and source-package hashes were checked after publication. Its manifest,
publication receipt and HTTP verification are in `default/deploy-graphics/`.
The existing ESP application and Room server are unchanged.

## In-game BACK and QUIT

START opens the in-game menu with BACK selected. Up/down changes the selection;
A confirms. BACK resumes play, while QUIT returns to the title. B or START also
closes the menu. Local SELECT retains its direct return-to-title shortcut.

Online menu input comes from confirmed grants: either seat can open and control
the shared menu, both consoles pause gameplay together, and input exchange and
checksums continue. QUIT uses the existing terminal barrier to end both seats
cleanly; START+SELECT retains its direct quit shortcut. A late join while the
host menu is open resumes the host before copying the gameplay snapshot.
The selection reuses a bit in the existing title option, adding no static SRAM.
Birds, pterry and riders are hidden while the menu is open and return on BACK.
The menu is prepared with the background, then its glyphs are stamped again
after composition to keep them above the remaining effects. Direct AVR video tests verify all
labels and the held frame, with no pixel mismatches or compositor overruns.

## Sprite and effect completion

Protected spawns now use the ROM standing body and separate feet artwork.
Players flash white only within their opaque sprite pixels, preserving platform
and HUD colors. Body, feet and rider enter the native compositor as one group.
Hatched riders retain their broken eggshell, and the three visible lava sparkle
display-list entries now animate from the original graphics pointers.

Death explosions use the four reachable 8x8 frames with corrected indexing.
Platform dissolve particles retain their full 16-pixel width and both reachable
frames. Pterry and troll banks store their six and four distinct frames instead
of duplicates. Compact AVR asset descriptors and removal of unreachable effect
frames make room for these additions without losing RAM tiles. Native command
flag bit 1 selects the local white highlight; bit 0 retains horizontal mirroring.
The background still adapts the original scene to tiles and a shared palette;
the bottom eight original lava lines remain outside the 184-line viewport.

Iteration 113 validation covers eleven AVR video scenes (4,754 measured fields), zero source-
pixel mismatches, stable 60 Hz cadence and no compositor overruns. The local
build passes the added spawn/hazard scenes. Actual-ROM title/attract and paired
late-join tests pass, including 80 matching states and both-seat quit. Hardware
visuals and timing have not been checked. Results and ROM hashes are recorded
in `default/native/verification.json`.

## Title, local joining and UzeNet

The native ROM opens on **1 PLAYER**, **2 PLAYERS**, and **UZENET**. Up/down
selects a mode, A or START confirms, and left/right changes difficulty.
The title displays a ROM-derived 96x32 Joust logo with both original ink layers
and moving blue slanted borders. Its compressed source uses the former vector
gap plus ordinary flash. The image expands into 45 existing RAM tiles;
tile 47 supplies the border. It adds no static SRAM. Explicit builds below
48 tiles retain the text title instead. Regenerate artwork with
`python3 tools/emit_joust_title.py`; inputs are the checked-in ROM and disassembly.

Leaving the menu idle shows the persistent high score, then a solo attract game using
the original `DemoMode` and bird autopilot. The demo returns to the menu after
roughly 22–26 seconds, or earlier if its game ends. Either controller can leave
the demo with a button/direction press. It never opens a UzeNet session or admits
Player 2. Difficulty and the selected menu option remain available when it ends.
The copyright credits, hidden signature artwork and its activation code have
been removed from the native ROM.

During local play, START on controller 1 opens/closes the menu and SELECT returns to
the title. Controller 2 can join a solo game by pressing A, B or START. Joining
uses the ordinary protected spawn path with four lives and preserves Player 1's
score/lives and the current wave. It is available once per game, before game
over; an eliminated second player cannot obtain free continues.

UZENET follows [FrogFeast's UART v4 transport](../FrogFeast/UZENET_DIRECT_PIPE.md):
the ESP handles configured Wi-Fi, authenticated Room matchmaking and input
history. Use the same custom ESP firmware, PA7-to-GPIO0 flow control and PD3
reset wiring. No credentials or network addresses are stored in the cartridge.
B cancels the lobby. Both consoles must run matching builds and select the same
difficulty. The first console starts playing solo; a matching second console
can choose UZENET later and join the running game. Seat assignment is automatic;
each console uses controller 1.
START+SELECT, exchanged through the network, quits the match.
Both consoles cross a terminal barrier before END, so one console cannot close
the session before the other has consumed the quit input.

Joust uses confirmed lockstep with a two-tick input delay and zero prediction;
SPI RAM is not required. Both delayed local and remote inputs come from the
ESP grant. Simulation and its two timer/input services advance only on grants,
so waiting never advances one console's gameplay clock independently. Video
continues at 60 Hz. Full packed gameplay RAM plus the emulated CPU carry flag
is checked every 64 completed steps. Checksum work runs in small batches while
waiting, outside the busy logic/compositor interval. The title's waiting time
does not affect the shared seed or initial state.

Online drop-in freezes the host at a completed simulation boundary, adds Player
2 through the ordinary protected spawn, and transfers 1,216 bytes: all 1,213
packed gameplay bytes, CPU carry, and the completed-step counter. Player 1's
score/lives and the current wave are preserved. The ESP holds the snapshot;
the guest displays SYNCING GAME while copying bounded 16-byte chunks into its
existing gameplay RAM. Host uploads use two-byte chunks to keep the AVR
request buffer at eight bytes; the ESP assembles the full snapshot. A 15-second
deadline bounds the transfer. Both
consoles commit before either resumes. The input timeline restarts beyond any
old delayed samples. A failed transfer ends the session, never partial play.
This is one late admission, not replacement of an eliminated/disconnected
player. Unlike FrogFeast, this build does not use rollback; network stalls can
hold the simulation while scanout continues.

The default enables networking. `cd default && make WITH_UZENET=0` builds a
local-only ROM with more RAM tiles. `UZENET_FIRMWARE` selects the external
`uzenet-master/custom-firmware` checkout. The shared kernel is unchanged.
Online drop-in requires the updated ESP firmware and Room server in the external checkout; an old installation cannot
run profile 9. See [the drop-in transport protocol](../../../uzenet-master/custom-firmware/DROPIN.md)
for the firmware/server changes and transfer contract. The game build does not
flash hardware or deploy Room automatically. The profile-9 Room extension was
published to uzenet.us on October 24 as `joust-build1-20261024`, preserving the
installed server's other changes. Profile 6/7 relay, profile-8 lobby and the new
profile-9 admission/commit/input/quit socket tests passed before deployment.
The running binary and its runtime-CA TLS handshake were verified afterward;
all dependent services are active. An initial web-CA health check triggered
rollback; the successful deployment uses the UzeNet Runtime Root.

The exact tested ROM is published as [Joust](https://uzenet.us/api/roms/22/download)
in the official catalog, Room ID `JOUST780`, build `1299736793` (the ROM's existing
network fingerprint). Public ROM, ESP application and source downloads were
verified against their hashes. [ESP package instructions and sources](https://uzenet.us/downloads/joust-20261024/README.txt)
are available alongside the ROM. Hardware flashing and electrical acceptance
remain untested, and public browser multiplayer with profile 9 is unverified.
The matching application-only ESP8266 package
is `uzenet-master/custom-firmware/build/dist/joust-dropin/`; it was built from
an isolated copy of the drop-in sources, excluding an unrelated round-policy
module being developed in the shared checkout. Its manifest records source
hashes and the linked application hash. `joust-dropin-sources.zip` keeps the
isolated build sources and Room extension alongside the firmware application.
The AVR sound-table helper now uses program-memory reads. Its former ordinary
RAM dereference read unrelated memory after flash layout changes, causing sound
timers to diverge between peers. An actual AVR fixture covers dynamic duration,
priority, step-count and frequency lookups; host-only tests cannot catch this
address-space error. Audio output itself remains silent.

The shadow null mixer polls UART inside existing delay cycles, including
equalization half-lines, preserving sync edges and all caller registers. Each
received byte releases PA7; only foreground code reasserts readiness after
checking the 32-byte RX ring and the ESP's in-flight-byte allowance. Readiness
updates keep video interrupts enabled and reserve one extra RX slot for an
intervening HSYNC receive.

Additional checks:

```sh
make network-check
python3 tools/check_joust_ui.py /path/to/cuzebox
python3 tools/check_joust_room.py /path/to/cuzebox /path/to/cuzebox-source
```

The emulator must use the current firmware sources under `third_party/uzenet`.
Its `un_net_poll` adapter must also mirror the drop-in pending-ticket beacon
filter in `firmware/un_net.inc`. Validation used a private rebuilt CUzeBox copy
with that adapter change; the standard shared kernel is unchanged.

`network-check` covers the UART client, local drop-in and the online front end.
The online front-end test uses the cartridge's compact gameplay RAM layout and
compares complete initial states after different lobby histories. It also checks
lobby cancellation, both seats' quit commands, connection-error recovery and
shared online BACK/QUIT input, paused-host drop-in, and prevention of free continues.

The Room test uses private loopback Identity/Room services, two actual ROMs,
different lobby histories, deliberate stalls, completed-state comparisons,
checksums, coordinated quit and a 48-byte stack guard. Evidence and screenshots
are saved under `default/native/network-room/` and `default/native/ui-check/`.
The current menu build admits the second console after solo step 70 while the
host menu is open. Both seats then open the shared menu, resume with BACK and
exit through QUIT. The test passes 89 matching completed states, a checksum
boundary, deliberate stalls and coordinated quit. Host progress is preserved,
with zero UART errors, at most two cycles of scanline deviation and an untouched
48-byte stack guard. Current AVR video checks cover normal play and the menu; the local build
covers the menu. Protected-spawn and broader stress checks are retained with
the previous ROM hashes. The menu
case verifies label pixels above actors and unchanged held frames. Earlier
full-profile evidence and current ROM hashes are recorded in
`default/native/verification.json`.
Electrical/hardware testing remains.

## Native 60 Hz scanout / 30 Hz game and image updates

`cd default && make clean && make` prints the standard `avr-size` memory report
and builds **`default/JOUST78.UZE`**, with `.elf` and `.hex` beside it. Native
objects, linker maps and diagnostics stay under `default/native/`.
The default is **160x184, automatically sized RAM tiles, 38 source-cell commands**.
AVR GCC 7.3.0 fits **48 destination RAM tiles with UzeNet**, or **51 in the
local-only build**, with a 256-byte minimum stack reserve. Networking reserves
100 additional fixed SRAM bytes. `RAM_TILES_COUNT=auto` is the default; an explicit count still works.
It removes the bottom eight lava scanlines while preserving the solid platforms,
the bridge at 160..167, and all gameplay coordinates. The scanout remains a 262-line NTSC field;
the crop recovers 14,560 foreground cycles (0.508 ms) versus 192 visible lines.

The main loop alternates two fields. The logic field runs gameplay and prepares
sprite commands while displaying the preceding completed image. The blit field
services input/timers, rebuilds the background, and starts foreground composition
immediately, following MegaBomber's timing pattern. During local play, input,
timers and sound scheduling are serviced at 60 Hz; gameplay and new images update
at 30 Hz. Online play performs both timer services deterministically with each
confirmed simulation step and can hold gameplay while waiting for input.
Visible scanout still occupies the CPU, so this provides separate blank intervals
rather than an entire free field of CPU time. Sprite admission reserves the next
field's background and compositor time before accepting a whole object. Players
render first, complete bird/rider pairs are admitted together, and remaining object classes rotate
priority. Heavy scenes can still flicker when all objects cannot fit; each
admitted image persists for both fields.

The packed gameplay RAM now occupies 1,213 bytes. Literal accesses compile to
direct SRAM operations; array accesses check their packed interval and preserve
original cross-interval aliases, including the AI's missing-target index $FF.
The view clears the background once, omits unused hardware metadata, and skips
fully transparent source tiles. Per-row opacity masks also exclude transparent
destination quadrants from admission and composition. The compositor uses VRAM itself to map RAM slots,
with no restore list or automatic `RestoreBackground`. Its AVR assembly blitter
specializes alignment and direction, using page-aligned flash conversion tables.
The build checks both table addresses before accepting the binary.
Flash banks deduplicate identical
tiles while keeping semantic frame numbers through remap tables.
One source-cell setup now serves all four possible destination quadrants.
Empty source rows and empty row halves skip blending. Repeated background spans
use bulk fills instead of a callback and flash remap lookup for each tile.
The ordinary background pass fell from about 30,759 to 25,909 cycles.
Admission estimates use active rows, partially transparent pairs, destination
blends and background copies, while reserving input/NMI and background time.
Per-view counters report command, RAM-tile and time rejections separately.
The emulator compares each admitted tile count with the compositor's actual
allocations. The full command list and exact occupancy bitmap remain cached:
rebuilding accepted objects during the blit field missed compositor deadlines,
and a smaller hashed occupancy map made some logic fields run too long.

Sprite flash banks no longer request unnecessary 256-byte alignment. The
scanout background base and conversion tables retain their required alignment.
This recovered about 1 KB of flash before adding the title/attract features.
The background bank still starts at `0x200` by linker assertion; removing its
redundant section alignment also avoids trailing flash padding.

Local kernel copies fix silent-mixer sync timing, the 1820-cycle scanline cadence,
and the last output pixel. Each new RAM destination copies its background before
blending; VRAM points to it after the first blend completes. The completed
VRAM/RAM image remains intact during the following logic field.
The palette starts at SRAM `0x100`; RAM and background flash tiles start at
`0x200`. Linear VRAM follows the tile pool without page padding. This permits
individual RAM tiles instead of groups of eight, while retaining page alignment
for palette lookup and the pixel-data base. The shared kernel is unchanged.

With AVR GCC 7.3.0, the tested profiles use:

| Profile | Flash | Static SRAM | RAM tiles | Stack space |
|---|---:|---:|---:|---:|
| UzeNet (default) | 61,390 bytes | 3,838 bytes | 48 | 257 bytes |
| Local only | 56,702 bytes | 3,832 bytes | 51 | 263 bytes |

Both profiles remain below the 61,440-byte application limit. One alignment byte
between video storage and initialized data is outside the size tool's payload
totals. Native video stress stack high-water reaches 201 bytes in the network
stress cases. Both profiles retain at least the
48-byte measured guard required by the emulator tests.
Iteration 110 recovers 26 fixed SRAM bytes in the network build: the seed and
state cursor share storage, running checksums occupy their eventual CHECK
arguments, the completed handshake timestamp becomes the application deadline,
and player count comes directly from the room reply. A smaller upload request
buffer and removal of four unused VSYNC callback bytes complete the saving.
Callback loads are replaced with equal-cycle instructions in the demo's kernel
copy; shared kernel sources remain unchanged. This restores one RAM tile. In
the ten-bird flying test, partially admitted views fall from 397 to 32 of 397;
remaining pressure still requires rotation in some scenes.

Compiler-generated switch-value arrays no longer occupy SRAM, enums use one
byte, and the AVR view structs omit unused collision/summary metadata. Together
these reduced fixed SRAM by 16 bytes before expanding the compositor command
list. The current 38-command list covers the largest ten-bird walking poses.
The assembly optimization preserves that command capacity and the minimum
stack reserve.
The build allows LTO to remove unused kernel scratch variables; the former
`-fno-toplevel-reorder` flag retained these under GCC 7.3 and exceeded the SRAM
budget. Required video addresses remain fixed by assembly and linker assertions.
The linker requires
at least 256 bytes; the emulator checker also checks a stack canary. These are
measured stress-test margins, not proof of every possible gameplay stack path.
Removing the former 48-entry restore list saved 144 SRAM bytes. Each additional
RAM tile costs 32 pixel bytes. Auto-sizing measures the actual linked fixed SRAM,
then allocates the largest tile count that preserves the requested stack reserve.
The UzeNet split is 2,327 fixed bytes + 1,504 tile bytes + 265 stack bytes; local
only uses 2,205 + 1,632 + 259. Another tile would violate the reserve in either
profile. Admission's tile count and stop flag share one byte.
The emulator checker requires at least 48 untouched bytes above measured stack
use. Detailed allocation is written to `default/native/sram_budget.txt`.

The ten native cases are ordinary gameplay, crowded objects, dense overlap,
all 64 x/y alignment combinations, large sprites, a full 25-object gameplay
tick, AVR landings across all seven ledges plus the bridge, late-wave hazards,
ten flying birds, and ten walking birds. The first eight run 300 fields each;
the flying-bird test runs 800 and the walking-bird test 1,320. Each profile passes
4,460 measured fields after startup (8,920 combined) following the alternating
update/hold cadence: **zero cadence misses, image-hold failures, sync failures,
or compositor deadline overruns**. The heaviest measured gameplay tick takes
64,412 cycles with GCC 7.3. Composition reaches **94 actual tile blits per update**,
including repeated blends onto the same RAM tile; this differs from the unique
destination slots and the 38-command storage capacity. The largest measured
composition is 89,530 cycles with UzeNet and 89,537 locally. All measured
tile-admission checks match the actual allocations. Each profile's ten captured images match an independent
source-sprite redraw (29,440 pixels each). The standalone tests cover 16,384
quadrant blends plus 5,120 complete-cell compositions, including opacity masks,
both flips, all pixel alignments, transparent tiles and single-pixel patterns.
An additional AVR firmware test executes the actual assembly for 147,600 spans
against a per-pixel reference, including odd alignment and both clipped edges.
Flat/compact gameplay and full semantic views also match over 19,200 frames.
That parity test also compares batched backgrounds to the original tile visitor.
Physical hardware sync and perceived flicker still need play testing.

The local-only flying-bird fixture requires **all ten birds, with riders**, on every measured
update across all 64 alignments, three flight poses and both directions. It has
zero deferred-bird views. The networking profile shows **9..10 flying birds**,
with 32 deferred-bird views out of 397 in this fixture. Walking poses show **8..10 birds** in the separated-grid
fixture: some combinations require up to 55 destination tiles, and others hit
the time reserve. Crowded scenes with pterodactyls, eggs and effects can still
defer birds; the original game's maximum object count is not universally visible.

The graphics were regenerated from `assets/Joust (USA).bin` and
`assets/disassembly.txt`. Extraction now adds MARIA's zone offset, respects
16-line holey DMA, and packs frame tiles without overwriting previous frames.
Player slots select their own ROM bird shapes; enemy types share the correct
enemy shape. Grounded frames combine the body with the footstep layer, and
riders/lances use ROM pixels instead of placeholder silhouettes. Native palette
bytes are converted from the preview's RRRGGGBB encoding to the Uzebox DAC's
BBGGGRRR wiring. The raster addressing follows the
[7800 Software Guide](https://7800.8bitdev.org/index.php/7800_Software_Guide).

Visible platforms now use the same bounds and bit order as collision detection.
Blank overlay characters preserve ledges underneath, and the bridge uses the
collision height and burning width. Host landing tests check displayed feet
against each surface, and each AVR profile completes 147 landings with no misses.
Burning bridge flames use all 14 ROM animation frames. Rising lava edges follow
MARIA graphics-high pointers; platform shake, removal and dissolve particles
follow the original scheduler state. Lava and ledge surfaces remain Mode 13 tile
approximations rather than exact MARIA display-list reproduction.

Run the native checks under Linux/WSL with a CUzeBox source checkout:

```sh
python3 tools/check_native_video.py --emulator /path/to/cuzebox --require-cadence --allow-deferred-birds
make test
make parity-check
make mode13-assets-check
```

The cadence flag requires alternating fields with one and zero compositions,
and identical visible pixels on each hold field. Per-case timing, stack,
source-pixel comparisons and PNG captures stay in `default/native/`.
The explicit deferred-birds flag records the networking profile's reduced bird
visibility; it does not relax timing, pixel, stack or allocation checks. Omit it
for the local-only build to require all ten flying birds. `--build-dir` selects
an independently built profile such as `default/native-local`.

To request more stack headroom while filling the remaining SRAM with tiles:

```sh
(cd default && make STACK_RESERVE=512)
```

Auto-sizing recalculates the largest tile pool for the requested reserve.
Screen heights
184..192 are supported; restoring lines consumes blanking time and can require
fewer admitted sprites. Increasing tiles or commands must still satisfy the
linker's flash/SRAM limits and the strict native timing check. The native build
ignores old scaffold dependency files, so drive-letter `.d` paths cannot prevent
`make clean` in WSL.

## Iteration 106 update

This iteration removes the false upper-left spawn sprite caused by rendering `State_Born2` birds before coordinates were assigned. It also completes the Mode 13 score-popup path with six full-byte semantic variants and generated 16x8 popup graphics for 250, 500, 750, 1000, and 3000 point values.

See `docs/iteration_106_status.md`.

## Iteration 105 update

This iteration adds live Mode 13 HUD/message glyphs to the corrected preview pipeline. Score/life data now comes from `HudDisplayStringBuffer`, and active message lines come from the original message buffers instead of using blank reserved spans. The generated background bank now includes a 5x7 glyph tile range for score digits, life icons, and A-Z message text.

See `docs/iteration_105_status.md`.

## Iteration 103 update

This iteration begins the concrete Mode 13 pivot on the asset side. The old accidental `pixel & 0x0F` conversion has been replaced by an explicit 15-colour global palette and correct Mode 13 background/sprite encodings.

New in this iteration:

- Added a deliberate global palette with semantic colour ramps for every major Joust object family.
- Emits background tiles in Mode 13 extended-palette pair encoding.
- Emits sprite tiles in standard low-nibble-first 4bpp form with `0xF` transparency.
- Added exhaustive Mode 13 pair-encoding and generated-bank validation through `make mode13-assets-check`.
- Updated the desktop preview to decode the real formats.
- Added PNG frame and palette previews plus a palette report under `generated/`.
- Identified the current 10,240-byte flat translated RAM image as the next major AVR blocker; native Mode 13 presentation should follow RAM compaction.

See `docs/iteration_103_status.md`.

## Build

```sh
make
./joust7800_port

# deterministic regression harness
make test

# generated Mode 13 tile-bank data from ripped PNGs when available
make assets

# exhaustive Mode 13 encoding/bank validation
make mode13-assets-check

# generated desktop placement and Mode 13 palette previews (PPM + PNG)
make preview

# desktop sanity check for the Uzebox-facing Mode-3-like entry/video module
make uzebox-port-check

# Native AVR Mode 13 (160x184, auto-sized RAM tiles), with flash / SRAM checks
(cd default && make)

# optional old Video Mode 24 RLE bridge
make clean && make uzebox-port-check UZEBOX_USE_MODE24_RLE=1

# graphics ripper from the Atari 7800 ROM into 8-bit indexed PNG sheets
make rip-gfx GFX_ROM='/path/to/Joust (USA).a78' GFX_ASM=/path/to/joust7800-disassembly.txt

# alternate decode checks, useful when validating orientation/profile
make rip-gfx GFX_ROM='/path/to/Joust (USA).a78' GFX_DECODE_PROFILE=pairs_msb GFX_RIP_FLAGS='--reverse-pixels'
```

## Current scope

Translated or partially translated by this iteration:

- 7800 gameplay RAM map and key constants.
- Portable platform stubs for input, sound, messages, score display, lives display, and render-list dirtiness.
- Portable SFX scheduling/service semantics: valid-index filtering, new-channel encoding, active/demo blocking, free-channel preference, priority replacement/rejection, voice timer stepping, cursor advancement, and generated AUDF/AUDC/AUDV shadow values.
- High-score cartridge setup/score-entry RAM semantics: argument block, logo display-list bytes, difficulty text pointers, player masking, P0/P1 score-buffer packing, and display-time reset rules.
- Main object update ordering: pterry countdown, eggs, pterrys, bird objects, troll hook, then event scheduler.
- Generic object-collision semantics: per-object offsets/dimensions, effective-coordinate deltas, target threshold checks, and preserved collision temp-byte side effects.
- Bird-to-bird bounce semantics: horizontal velocity reversal, vertical-bounce threshold, and airborne side-bounce-to-vertical threshold.
- Troll target/grab/retreat behavior, with semantic helpers for target validity, grab-zone X thresholds, jump/retreat constants, pull velocity carry behavior, and held-object lava death threshold.
- Bird spawning setup: direction, timers, AI timer seed fields, AI mode thresholding, state setup, Born2 spawn blocking, spawn-platform X/Y assignment, and born SFX selection.
- Airborne physics core: X velocity clamp/LUT motion, subpixel position update, wrap handling, gravity/Y velocity clamp, top-screen bounce, troll-grab transition hooks.
- Egg lifecycle state machine: egg timer, hatching, rider-on-shell, standing rider, hunter-bird spawn setup.
- Player input/flap/skid/walk support core.
- Pterry/player collision result handling.
- Pterry spawn/countdown semantics: spawn tables, original proximity metric, spawn-blocking states, countdown borrow/expiry, max-alive gate, and pterry slot scan bounds.
- Generic object AABB collision routine.
- BCD score add and bonus-life counter behavior, now exposed through public/testable score arithmetic helpers.
- Death/life bookkeeping with a closer `StartPlayerDeath` translation.
- Platform collision classifier, collision-point selectors, shallow bridge windows, and platform edge/support checks.
- Bird platform interaction: landing, skip, side/glancing bounce, skid edge handling.
- Egg platform interaction: side/Y bounce, landing, hatch timer reset, with named/tested egg bounce and velocity helpers.
- Level/difficulty/random timer routine used by egg landing and pterry respawn.
- Bird-to-bird joust collision, including horizontal/vertical bounce response.
- Player-vs-enemy and player-vs-player joust death/scoring outcomes, with killed-enemy score values exposed through semantic helpers.
- Killed enemy to egg conversion.
- Player egg pickup collision and consecutive egg scoring, with egg score/progression helpers covering clamped score levels and raw popup values.
- RAM-backed score popup shim for gameplay side effects.
- Main enemy autopilot AI: altitude/event timer handling, AI decision timer, retargeting, proximity category selection, action timer selection, and turn timer processing.
  - public/testable helpers now lock action-category timer selection for passive/aggressive AI modes
  - public/testable helpers now lock spawn progression, turn-timer, AI-timer, troll parameter, and bird physics limit semantics
- Riderless hunter recovery states `$14`-`$17`, including slide/final approach and rider pickup.
- Level/difficulty enemy AI parameter setup for bird physics limits and target delay, now exposed through public/testable semantic helpers.
- End-of-wave award semantics for team, survival, and gladiator waves, including bonus score value, result messages, and scheduler side effects.
- Event-scheduler delay encoding/timer semantics, including active, delayed, cancelled, and invalid routine behavior.
- Wave/setup transition path:
  - normal wave enemy type unpacking from packed 2-bit LUTs
  - public/testable wave data helpers for packed enemy-byte decoding, slot lookup, clamped table indexing, and max-active-enemy-index selection
  - max active enemy index selection
  - standard enemy spawning through original object slots
  - egg wave detection and setup
  - pterry/team/gladiator/survival wave flags and messages
  - platform-present bitmask generation and transition-side effects
  - public/testable platform and egg-wave metadata helpers used by wave setup
  - public/testable egg-wave placement helpers for slot bounds, platform cycling, random-fit, X/Y placement, same-platform capacity, and spacing validation
  - public/testable spawn-platform safety helpers for player/enemy scan order, availability, ignored states, and proximity blocking
  - end-of-wave bonus checks
  - BCD wave increment and level repeat handling
  - public/testable next-level transition helpers for BCD wave increment, repeat-window handling, intro routine selection, and transition timer preservation
  - public/testable pterry respawn/random timer helpers for difficulty-loop count, level carry-in, demo countdown, ROL/ADC countdown construction, and countdown halving
- Minimal event scheduler core for wave transition, pre-wave delay, egg-wave setup, and platform dissolve cleanup hooks.
- Frame-driven console/menu/demo/attract control flow:
  - title setup/animation state
  - game-options menu text and difficulty/player selection
  - reset/select/pause debouncing
  - demo timeout and demo-exit routing
  - game pacing gate using `GamePacingTimer`
- Normal-game NMI timing shell:
  - SFX service before input sampling
  - P0/P1 fire latch/debounce behavior through `P0LastFire/P0CurrentFire` and `P1LastFire/P1CurrentFire`
  - active-low fire sample masking, press transition, one-NMI release delay, and release catch-up exposed through public/testable helpers
  - `TimerLo`/`TimerHi` frame increment and wrap behavior exposed through public/testable helpers
  - two RAM-backed SFX channels with interrupt-group scheduling and finite channel lifetimes
- Default target behavior now skips the Atari 7800 high-score cartridge path. The HSC code remains available behind `JOUST_USE_7800_HSC`, but the normal build treats it as a 7800-only peripheral rather than core gameplay.
- Added a Mode-3-like 160-pixel-wide tile/sprite view model:
  - 20 x 24 tile grid using 8 x 8 tiles
  - explicit sprite command list for birds, riders, eggs, pterrys, troll, explosions, dissolve particles, and score popups
  - no dependency on MARIA display-list rendering for the future Uzebox backend
  - output structure intended to feed a custom Uzebox tile/sprite renderer later
- Added a manifest-driven Uzebox asset export tool:
  - `tools/emit_uzebox_assets.c` validates the asset manifest and computes bank extents
  - `make assets` emits `generated/joust_uzebox_asset_banks.h` and `generated/joust_uzebox_asset_banks.inc`
  - generated files contain ripped/remapped 8x8 tile data with 32 bytes per tile
  - background data uses Mode 13 extended-palette encoding; sprite-source data uses standard low-nibble-first 4bpp with `0xF` transparency

- Added a stricter Uzebox runtime/input boundary:
  - `joust_uzebox_input.c/.h` maps active-high Uzebox-style buttons into the original active-low 7800 input RAM model
  - A/B map to fire, Start maps to pause, Select maps to select, and Reset maps to reset
  - optional `JOUST_UZEBOX_USE_KERNEL_INPUT` path is prepared for direct `ReadJoypad()` / `BTN_*` wiring later
  - `joust_uzebox_runtime.c/.h` owns fixed-frame execution: input -> gameplay -> Mode-3-like present by default
  - desktop `make uzebox-port-check` now runs the same runtime frame path for a deterministic number of frames
  - iteration 63 maps shared console controls from either controller, so P0 or P1 Start/Select/Reset can drive pause/menu/reset semantics

- Added explicit portable SFX semantics:
  - named `SFX_COUNT` instead of hard-coded 19-entry sound tables
  - exported sound metadata accessors for future Uzebox mixer translation
  - regression-locked the two-channel scheduling, priority, first-tick, and mute behavior

- Added a Video Mode 24 RLE bridge:
  - `videoMode24.h` mirrors the provided public interface: `extern u8 *vram`, `SetVramPointer(u8 *ptr)`, and `ClearVram(void)`
  - `joust_video_mode24_rle.c/.h` builds a 160 x 192 `[color][len]` stream from the existing Uzebox tile/sprite frame
  - the last run emitted for each scanline uses length `255`, matching the timer-terminated scanline assumption
  - desktop builds use an internal 8192-byte RLE buffer by default; AVR builds default to no internal buffer unless `JOUST_VM24_INTERNAL_RLE_BUFFER_SIZE` or `JoustVideoMode24Rle_SetFrameBuffer()` provides one
  - `default/Makefile` now defaults back to `VIDEO_MODE=3`; the Mode 24 bridge is optional with `UZEBOX_USE_MODE24_RLE=1`

- Added an AVR-facing Uzebox module scaffold:
  - root-level `joust_main.c` entry point for the future Uzebox build
  - root-level `joust_video_mode24_rle.c/.h` Mode 24 `[color][len]` RLE frame presenter
  - `default/Makefile` that keeps only the Makefile under `default/` while compiling sources from the project root, `src/`, and `uzebox/`
  - desktop `make uzebox-port-check` sanity target that builds the same entry/video module without touching AVR tools
  - local `videoMode24.h` compatibility header matching the public `vram`, `SetVramPointer()`, and `ClearVram()` interface
  - weak `videoMode24_stub.c` symbols for desktop tests; the real Uzebox video mode can override them
  - Mode 24 presenter converts the neutral 20x24 tile/sprite frame into 192 rows of `[color][len]` RLE data and calls `SetVramPointer()`

- Added a desktop Uzebox debug preview renderer:
  - `make preview` emits ASCII, PPM, and PNG frame previews plus Mode 13 palette previews/reports
  - preview consumes the platform-neutral `JoustUzeboxFrame`, not MARIA display-list output

- Added Mode-3-like background dirty-tile tracking:
  - first frame marks the whole 20x24 tilemap dirty
  - unchanged follow-up frames report zero dirty tiles
  - manual mark/clear helpers expose renderer-side tile invalidation
  - dirty bounding box is exposed in `JoustVideoMode3LikeStats`
  - ASCII output gives a quick 20 x 24 tile/sprite placement check
  - PPM output gives a simple 160 x 192 visual placement check before AVR video-mode work
- Added a Uzebox asset manifest layer:
  - stable static tile asset entries
  - stable sprite asset ranges
  - tile-bank IDs for background, actors, riders/eggs, effects, and HUD
  - palette slot IDs for later graphics conversion
  - manifest-backed sprite tile mapping using `sprite_id` plus `tile_id`
  - `tile_bank` carried through every emitted Uzebox sprite cell
- Deterministic gameplay regression harness:
  - fixed startup snapshot test
  - exact RNG/carry sequence check
  - NMI fire latch press/release timing check
  - skid same-direction no-cancel regression check
  - BCD score/bonus-life boundary check
  - wave setup and egg-wave placement invariants
  - spawn safety scan/rejection behavior
  - egg lifecycle and hunter-bird spawn transition
  - bird-to-bird joust win/loss outcomes
  - exact hard vertical bird-bounce shift/rotate behavior
  - pterry defeat and defeated-visual cleanup
  - player-vs-player team/gladiator scoring and score-popup placement
  - troll target selection, pull velocity, retreat, grab, and lava-death edge cases
  - egg pickup shifted-coordinate probes, standing-rider hunter cleanup, hatching/rider-on-shell enemy-count handling, and last-egg level advance
  - riderless hunter recovery states `$14`-`$17`: seeking, prepare-slide, slide retry/fail, final approach, and rider pickup
  - end-of-wave bonus message/score paths for team, survival, gladiator, and no-bonus outcomes
  - `SetupNextLevel` scheduling for wave 1/2 lava, end-wave transition timer, BCD increment, BCD-zero skip, and level repeat boundary
  - Video Mode 24 RLE clear/build/present path and `vram` pointer handoff

- Full pterodactyl countdown/spawn/state sequence:
  - exact countdown underflow path and 3-pterry cap
  - spawn delay while enemy birds are birthing/invincible
  - initial spawn coordinate/direction/velocity tables
  - player proximity rejection/re-roll behavior
  - normal/charging/leaving state flow
  - target acquisition and vertical tracking
  - defeated visual timer and score-popup side effects

## Iteration 35

Adds the first real Uzebox runtime/input boundary:

- adds `joust_uzebox_input.h` / `.c` with active-high raw button constants and active-low 7800 input mapping
- maps P0/P1 directions into `SWCHA`, A/B into `INPT4/INPT5`, and Start/Select/Reset into `SWCHB`
- adds a guarded `JOUST_UZEBOX_USE_KERNEL_INPUT` path for later direct Uzebox `ReadJoypad()` use
- adds `joust_uzebox_runtime.h` / `.c` so each frame runs input -> gameplay -> Mode-3-like frame build/present through one API
- simplifies `joust_main.c` to either run a deterministic desktop frame count or the final AVR infinite loop
- adds regression coverage for the input mapping

See `docs/iteration_35_status.md`.

## Iteration 33

Adds a desktop debug preview renderer for the Uzebox backend:

- adds `uzebox/joust_uzebox_debug.h` / `.c`
- adds `tools/dump_uzebox_preview.c`
- adds `make preview`
- emits `generated/joust_uzebox_preview.txt` as a 20 x 24 ASCII tile/sprite overlay
- emits `generated/joust_uzebox_preview.ppm` as a simple 160 x 192 binary PPM placement preview
- draws tile cells first and overlays backend-emitted 8x8 sprite cells in priority order
- keeps the renderer downstream of `JoustUzeboxFrame`, so it does not depend on Atari 7800 MARIA display-list output

See `docs/iteration_33_status.md`.

## Iteration 32

Adds a manifest-driven placeholder asset exporter for the Uzebox backend:

- adds `tools/emit_uzebox_assets.c`
- adds `make assets`
- emits `generated/joust_uzebox_asset_banks.h` for C/AVR inclusion
- emits `generated/joust_uzebox_asset_banks.inc` for assembly inclusion
- validates the manifest before export
- computes tile-bank sizes from the manifest instead of hand-maintained constants
- reserves 32 bytes per 8x8 tile as the current 4bpp Mode-3-like placeholder format

See `docs/iteration_32_status.md`.

## Iteration 27

Adds end-of-wave bonus and level-transition regression coverage:

- verifies team-wave success awards both players and schedules the original bonus-display timer
- verifies no-team, survival, no-survival, gladiator, and no-gladiator message routing
- verifies gladiator bookkeeping flags are cleared after the bonus check
- verifies `SetupNextLevel()` schedules wave 1/2 lava routines, the end-wave transition timer, BCD increment, zero-BCD skip, and the `$28 -> $20` repeat boundary
- no gameplay code change was needed; this locks the already-translated behavior against later wave/ES changes

See `docs/iteration_27_status.md`.

## Iteration 25

Adds egg pickup edge-case regression coverage:

- walking pickup through the original temporary `Y -= 5` collision probe
- last-egg/no-enemy pickup level advance while still scoring the pickup
- hatching and rider-on-shell pickup decrementing `EnemyBirdCount`
- standing-rider pickup killing the linked hunter bird without decrementing `EnemyBirdCount`
- airborne standing-rider probe order: `Y -= 3`, then `X += 4`, then restored-Y/shifted-X
- score-popup values for the rider bonus and the normal consecutive egg pickup bonus

No gameplay code changes were needed; this pass locks the already-matching behavior in the test harness. See `docs/iteration_25_status.md`.

## Iteration 24

Tightens player-vs-player gladiator popup behavior and adds troll edge-case regression coverage:

- fixes the player-vs-player gladiator score-popup coordinate source to match the original loop-Y object behavior instead of always using the score winner
- adds tests for player-vs-player team flag clearing, standard 2000-point joust scoring, gladiator 3000-point scoring, and gladiator popup slot/zone/x/value bytes
- adds tests for troll highest-index target selection, safe-band invalidation/retreat, grab-position pull velocity carry, held-player lava death timing, held-enemy death, and egg removal at troll grab height
- keeps the prior RNG, NMI fire latch, skid, score, wave, egg, joust, vertical-bounce, and pterry tests passing

## Iteration 23

Tightens bird-to-bird collision physics and extends the regression harness:

- fixes `VerticalBirdBounce()` so object X gets the same single sign-extended high-byte `ROR` as the original 6502 path
- removes an extra high-byte rotate that weakened/warped hard vertical rebounds in some velocity combinations
- adds `TestBirdVerticalBounceExactShift()` to lock the carry/shift behavior for a high-overlap enemy/enemy collision
- keeps the existing joust/death/egg/pterry tests passing

## Iteration 22

Adds broader deterministic gameplay tests and fixes one egg-wave placement divergence:

- expands `tests/gameplay_tests.c` with RAM-state scenarios for:
  - normal wave setup and special egg-wave setup
  - deterministic egg-wave placement invariants
  - spawn platform scan order and rejection of dissolved/occupied/same-platform invincible spawn points
  - egg countdown -> hatching -> rider-on-shell -> standing rider/hunter spawn
  - player-winning and player-losing bird-to-bird joust outcomes
  - pterry defeat, score award, and defeated visual cleanup
- fixes `CandidateEggLocationIsValid()` so it matches the 6502 validation loop and checks only already-placed eggs, not the current candidate against itself
- keeps egg-wave validation at the original allowance of up to five eggs on one platform, with at least five pixels X spacing between eggs on that platform

## Iteration 21

Adds a deterministic gameplay regression harness:

- `tests/gameplay_tests.c`
- `make test` target
- startup gameplay snapshot after 16 neutral frames
- exact `ReturnRandInA` value/carry/seed sequence check
- normal-game NMI fire latch press/release timing check
- player skid same-direction no-cancel regression tests for both directions
- BCD score add plus bonus-life threshold check

These tests are intentionally small and RAM/state based. They are meant to catch silent gameplay regressions while the rest of the translation continues.

## Known incomplete areas

These are intentionally not faked as complete:

- Lava sparkle/flame and platform dissolve scheduler routines now update the same RAM/display-list bytes as the original; actual MARIA output remains stubbed.
- High-score cartridge entry/attract/status hooks now copy the original HSC argument block, score buffer, difficulty text pointers, and logo display-list bytes into RAM before calling portable platform hooks. Real HSC I/O is still platform-provided/stubbed by default.
- Exact `ReturnRandInA` now uses the extracted `$B000-$B0FF` data and a CPU carry shadow. Some flag-sensitive callers may still need individual audit, but the regression harness now locks the base sequence.
- Video is still stubbed. Sound output is still representative, but SFX channel scheduling/timing and RAM-side audio state are now represented.
- Real MARIA output is still stubbed, but gameplay-side display-list/render-list RAM preparation is now represented.

## Porting rule for future iterations

Do not replace these routines with approximate modern gameplay logic. Translate the original routine control flow and tables first, then only wrap it with portable platform shims.

## Iteration status

### Iteration 20

Adds a player-control skid edge-case fix and movement audit:

- fixes the original `BNE RTS` behavior when a player reverses at skid-start speed while `GameObjectSkidDirection` is already nonzero
- prevents the C path from incorrectly falling through into skid cancel when velocity and skid direction are opposed by collision/state side effects
- verifies flap physics, airborne steering, platform joy delay, footstep animation, skid deceleration, and airborne X-speed clamps against the original branch structure


### Iteration 19

Adds the normal-game NMI/input/audio timing pass:

- portable `NmiProcessNormalGame()` ordering: SFX service, fire sampling, timer increment
- exact P0/P1 fire latch behavior using `LastFire`/`CurrentFire` RAM bytes
- removed incorrect per-frame `IncrementingRandSeed` advance
- two-channel SFX scheduler with original interrupt-group priority rules
- `$2100-$2107` SFX timer/cursor bytes and hardware audio register shadows
- finite SFX channel lifetimes based on original AUDF end-marker step counts


### Iteration 16

Adds the remaining display-side event scheduler RAM effects:

- lava sparkle ES `$01-$04` pointer-table animation and random restart delay
- flame animation ES `$05-$06` writing the original display-list bytes
- platform 4 dissolve/shake sequence `$1C-$2C`
- platform 5/6 dissolve/shake sequence `$2D-$3D`
- platform 0 dissolve/shake sequence `$3E-$4E`
- platform dissolve particle initialization, movement, frame advance, and cleanup
- buzzard-bait warning delay/text ES `$12-$13`


### Iteration 15

Tightens CPU carry/flag-sensitive random timer behavior:

- exported small CPU carry helpers for `ADC`, `SBC`, and `ROL`-style sequences
- corrected `CalculateLevelDifficultyRandomTimer` so carry from `ReturnRandInA` feeds the difficulty add loop
- corrected `UpdatePterryRespawnTimer` to use the original `ROL Temp5E` / `ROL Temp5F` / `ADC #$80` chain
- corrected `SetBirdRandomTurnTimers` so turn-check high byte ignores low-byte carry, matching the original load/store path


### Iteration 13

Adds high-score cartridge integration stubs and attract/game-over HSC routing:

- `src/hsc.c` with translated `InitForHsc`, `DoHscStatusCheck`, `DoHscAttractMode`, and `DoHscScoreEntry` wrappers
- HSC argument block copy to `$2500-$250E`
- game-logo display-list byte copy to `$18B4+`
- difficulty text pointer setup at `$2506/$2507`
- current-player score copy to `$27AF+`
- game-over sequence now attempts P0/P1 score entry, HSC attract, then returns to demo/attract
- attract mode now runs the four-difficulty HSC attract pass before starting the demo game
- portable platform HSC hooks for optional 7800 emulator/reference glue
- desktop-compilable Uzebox backend stub that consumes the neutral `JoustViewFrame` and emits a 20 x 24 8x8 tilemap plus split 8x8 sprite commands


### Iteration 12

Adds console/menu/demo/attract control-flow state while keeping the portable frame API non-blocking:

- title screen setup and border/color animation state
- options menu player/difficulty text setup
- menu joystick/select debouncing and easter-egg counters
- reset/select/pause switch latching
- demo-game timeout back to attract mode
- attract/menu/game/pause frontend mode gate
- two-frame game pacing latch through `GamePacingTimer`


### Iteration 11

Adds render-list/display-list preparation while keeping video hardware stubbed:

- background and HUD/message DL object initialization
- working display-list pointer setup
- object-to-render-list conversion in the original ordering
- multi-slice sprite insertion by 8-pixel DL zone
- render-list commit into RAM DL objects
- final DLL pointer storage update after sprites and score popups

### Iteration 09

Player death/explosion and game-over-delay exactness pass. This adds the hidden ES `$16`-`$1B` death-cloud frame sequence, including the original RAM alias through `SpawnPlatformDissolved1 + slot`, and adds the `GameActiveFlag` / `GameEndDelayTimer` transition countdown with audio mute at the HSC transition point.


### Iteration 07

Ports the troll state machine and lava/bridge event side effects. Adds `src/troll.c`, the object grab offset table, troll target search/jump/retreat/pull behavior, bridge burning width updates, and wave 1/2/3 lava rise scheduler behavior. Rendering and sound remain stubbed.

### Iteration 10

Adds HUD/message timers and score-popup lifecycle:

- score/lives HUD buffer updates
- four-line game message scheduling and timer clearing
- original 19 game message strings
- wave number digit insertion
- exact score-popup slot, zone, X clamp, value lookup, and timer aging



## Iteration 19

Per-frame gameplay ordering audit. Fixed pterry platform collision bit decoding to follow the original LSR/carry branch order and refactored player right/left input normalization to match the original two-ASL branch path. See `docs/iteration_19_status.md`.


## Iteration 26

Adds deterministic regression coverage for riderless hunter recovery states `$14`-`$17`. This verifies velocity normalization while seeking, prepare-slide entry and failure, slide skid behavior, final-approach reversal, vertical fail/retry, and rider pickup/removal. No gameplay code change was needed; the current C implementation matched these edge cases under the new tests. See `docs/iteration_26_status.md`.

## Iteration 28

Ports the output direction away from Atari 7800 peripherals and toward the planned Uzebox target:

- Adds `include/joust7800_config.h` with `JOUST_USE_7800_HSC` defaulting to `0`.
- Keeps HSC routines available for reference, but the default game-over/attract flow no longer calls them.
- Adds `include/joust7800_view.h` and `src/view_tilesprites.c`.
- Adds `JoustView_BuildMode3LikeFrame()`, which converts gameplay RAM into a 160-pixel-wide, 20 x 24, 8x8 tile grid plus a sprite command list.
- Adds regression tests proving the new view path emits tiles/sprites and that the default build skips HSC even if the platform says an HSC is present.

This is not final Uzebox rendering yet. It is the neutral bridge between the exact gameplay core and a later Mode-3-like 160-wide Uzebox video mode.

## Iteration 29

Expands the neutral tile/sprite view layer for the future Uzebox renderer:

- Adds stable `JoustViewSpriteId` values for player birds/riders, enemy birds/riders, eggs, pterry, troll, explosions, dissolve particles, and score popups.
- Adds per-sprite `tile_id`, draw priority, flags, draw size, and bounding-box fields.
- Adds `JoustViewFrameSummary` with actor/effect/HUD counts, first indexes, highest priority, and overflow count.
- Adds additional tile IDs for spawn-highlighted platforms and burned bridge gaps.
- Expands view regression tests to lock down stable IDs, tile IDs, priorities, and bounding sizes.

This gives the future Uzebox backend a stable 160-wide frame description without needing Atari 7800 display-list knowledge.


## Iteration 30

Starts the Uzebox backend stub while still compiling on desktop:

- Adds `uzebox/joust_uzebox_backend.h` and `uzebox/joust_uzebox_backend.c`.
- Adds `JoustUzeboxFrame`, containing a 20 x 24 tilemap and an 8x8 sprite command list.
- Adds stable view-to-Uzebox tile mapping for empty, platform, dissolving platform, bridge, lava, HUD text, message text, spawn platform, and bridge gap tiles.
- Adds stable view-sprite-to-Uzebox sprite-cell mapping. Wider/taller view sprites are split into 8x8 cells so the later AVR backend can feed a Mode-3-like sprite path.
- Preserves view sprite priority by emitting sprite cells in priority order.
- Carries source sprite IDs/object indexes through each emitted Uzebox sprite cell for debugging and later backend validation.
- Updates the Makefile to compile the desktop Uzebox backend by default.
- Adds tests for direct view-to-Uzebox conversion and gameplay-RAM-to-Uzebox-frame conversion.

This is still not AVR/video-mode code. It is the desktop-verifiable bridge the real Uzebox renderer can consume next.


## Iteration 31

Adds the Uzebox asset manifest layer on top of the desktop backend stub:

- Adds `uzebox/joust_uzebox_assets.h` and `uzebox/joust_uzebox_assets.c`.
- Adds manifest entries for all current static tile IDs and stable sprite IDs.
- Adds tile-bank IDs for background, actors, riders/eggs, large/effects, and HUD assets.
- Adds palette slot IDs for later graphics conversion.
- Adds sprite asset metadata: view tile range, output tile bank/start, frame stride, 8x8 cell dimensions, palette, and flags.
- Changes the backend to map sprite graphics through the manifest using both `sprite_id` and `tile_id`; this avoids ambiguous tile ranges such as riders vs. shadow-lord bird frames.
- Adds `tile_bank` to each emitted `JoustUzeboxSprite` cell.
- Adds manifest validation tests for counts, range overflow, bank IDs, overlap, and representative sprite mappings.

This still does not add AVR video-mode code. It gives the future Uzebox renderer and graphics converter a stable packing contract.

## Iteration 37

Adds the first graphics-ripping pipeline for the Uzebox target:

- Adds `tools/rip_7800_gfx.py`.
- Adds `make rip-gfx`.
- Emits 8-bit indexed PNG sheets aligned as 16 x 16 8x8 tiles per sheet.
- Emits `joust_gfx_manifest.json` and `joust_gfx_manifest.h`.
- Emits an optional ASM pointer-reference report when `GFX_ASM=...` is supplied.

Default usage:

```sh
make rip-gfx
```

This produces deterministic placeholder/layout sheets when no ROM is provided. Once the real `.a78`/ROM binary is supplied, use:

```sh
make rip-gfx GFX_ROM=/path/to/JOUST7800.a78 GFX_ASM=/path/to/joust7800-disassembly.txt
```

The ROM path currently performs a first-pass MARIA 2bpp linear preview from known render-pointer regions. It is a graphics-location and packing scaffold, not yet the final exact object decoder.

## Iteration 38

Uses the supplied `Joust (USA).a78` ROM in the graphics-ripping pipeline:

- Improves `tools/rip_7800_gfx.py` so it detects raw ROM vs. `.a78` headered files.
- Records ROM metadata in `assets_png/joust_gfx_manifest.json` and `.h`.
- Detects this ROM as a 32 KiB raw image mapped at CPU `$8000`.
- Fixes CPU-address mapping so RAM-only addresses such as `$2700` are not treated as ROM graphics.
- Fixes `make rip-gfx` quoting so paths with spaces work.
- Emits named object-anchor sheets plus full ROM-page preview sheets.
- The included `assets_png/` sheets in this zip were generated from the uploaded ROM.

Example:

```sh
make rip-gfx GFX_ROM='/mnt/data/Joust (USA).a78' GFX_ASM='/mnt/data/joust7800-disassembly.txt'
```

The decoder is still a first-pass MARIA 160A 2bpp linear decoder. The next graphics pass should start turning these ROM-page previews into exact per-object/frame tile sets.


## Iteration 39

- Graphics ripper no longer emits raw/page-linear sheets as primary art.
- Added MARIA fixed-low/descending-high object-frame extraction.
- Added 8-bit indexed frame sheets and scaled debug previews under `assets_png/debug_scaled/`.

- Graphics ripper improvements:
  - reads the real Atari 7800 ROM when supplied
  - emits 8-bit indexed, 8x8-aligned PNG sheets under `assets_png/`
  - uses MARIA fixed-low/descending-high sprite slicing rather than raw page sweeps
  - supports explicit decode profiles: `pairs_msb`, `pairs_lsb`, `planes_hi_lo`, `planes_lo_hi`
  - emits cropped `debug_contacts/*_contact_x8.png` sheets so tiny source frames are inspectable without the blank 128x128 padding
  - emits `debug_contacts/decode_profiles_contact_x8.png` plus `decode_profiles_legend.txt` for orientation/profile verification

## Iteration 44

Adds scanline-facing sprite-cell lists for the future custom renderer.

- 192 per-scanline sprite lists for the 160x192 display.
- Up to 16 8x8 sprite cells per scanline.
- Back-to-front sorting by priority, Y, X, and original cell index.
- Overflow tracking that keeps higher-priority cells when a scanline is crowded.
- New renderer-facing accessors for per-scanline lists.
- Regression tests for scanline coverage, ordering, and busiest-line stats.

## Iteration 43

Updates the desktop Uzebox preview path so it renders from the generated 4bpp tile-bank data instead of flat-color debug rectangles.

- Background tiles are fetched from `JoustUzeboxTileBankBg` per pixel.
- Sprite cells are fetched from their generated `tile_bank` and `tile` fields.
- Sprite color index 0 is treated as transparent.
- Horizontal sprite flip is applied during preview pixel fetch.
- `make preview` now previews the same packed tile graphics used by the Mode-3-like runtime helpers.
- `uzebox/joust_uzebox_debug.o` now depends on the generated asset-bank header, so clean builds regenerate assets before compiling the preview renderer.

This still uses a temporary 16-color RGB debug palette. It is not final color work; it is a placement/graphics-data sanity preview.

## Iteration 47

Adds a compact background VRAM update command list for the 160x192 Mode-3-like renderer.

- Adds `JoustVideoMode3LikeVramUpdateCommand` with `{ tile_index, tile_id }`.
- First Mode-3-like frame emits all 480 tile updates so real VRAM is initialized.
- Unchanged frames emit zero tile updates.
- Manual dirty tile marks append deduplicated commands.
- Adds command-list APIs:
  - `JoustVideoMode3Like_RebuildVramUpdateCommands()`
  - `JoustVideoMode3Like_GetVramUpdateCommands()`
  - `JoustVideoMode3Like_GetVramUpdateCount()`
  - `JoustVideoMode3Like_GetVramUpdateOverflowCount()`
  - `JoustVideoMode3Like_ApplyVramUpdateCommands()`
- Adds stats for update count and overflow count.
- Adds regression tests for full first-frame updates, zero unchanged-frame updates, manual dirty commands, rebuild, clear, and external VRAM application.

This prepares the real Uzebox renderer to apply changed background tiles before scanline sprite rendering without scanning all 20x24 tiles every frame.


## Iteration 49

Adds per-scanline workload tracking for the 160x192 Mode-3-like renderer path:

- Adds `JoustVideoMode3LikeScanlineCost`.
- Adds `JoustVideoMode3Like_GetScanlineCost(scanline)`.
- Adds `max_scanline_pixel_ops`, `max_scanline_sprite_pixel_tests`, and `costliest_scanline` to the frame cost estimate.
- Mirrors those worst-line fields into `JoustVideoMode3LikeStats` for runtime sanity checks.
- Tightens the desktop Mode-3-like `make uzebox-port-check` target so it fails on sprite overflow, scanline-list overflow, or VRAM-update overflow.
- Extends regression coverage to recompute and verify per-scanline renderer cost independently.

This is still not cycle-accurate AVR timing. It is the next practical step before writing the custom scanline routine, because it shows which line is the actual hot line rather than hiding that inside whole-frame totals.

## Iteration 51

Adds direct packed 4bpp scanline rendering to the 160x192 Mode-3-like path.

- Adds `JoustVideoMode3Like_RenderScanlinePackedDirect()`.
- Adds `JoustVideoMode3Like_RenderScanlinePackedDirectToInternalBuffer()`.
- Background tile rows are copied directly from generated 4bpp tile-bank bytes into the 80-byte scanline buffer.
- Sprite cells patch only the affected packed nibbles, preserving transparency, clipping, and sorted draw order.
- The public packed scanline renderer now uses the direct path; the unpacked scanline renderer remains as a validation/debug reference.
- Regression tests compare direct packed output against unpacked rendering plus `JoustVideoMode3Like_PackPixels4bpp()`.

This is the next bridge toward a real AVR scanline routine because it matches the byte-level buffer shape the renderer should consume without allocating or filling a 160-byte temporary scanline.


## Iteration 52

Adds compact scanline sprite-row commands for the 160x192 Mode-3-like renderer.

- Adds `JoustVideoMode3LikeScanlineSpriteRow` with `screen_x`, `local_x`, `local_y`, `pixel_count`, tile, bank, flags, and source sprite index.
- Adds `JoustVideoMode3Like_BuildScanlineSpriteRows()`.
- Adds internal row-buffer accessors:
  - `JoustVideoMode3Like_BuildScanlineSpriteRowsToInternalBuffer()`
  - `JoustVideoMode3Like_GetScanlineSpriteRowBuffer()`
  - `JoustVideoMode3Like_GetScanlineSpriteRowCount()`
- Updates `JoustVideoMode3Like_RenderScanlinePackedDirect()` to draw from those row commands.
- Keeps the existing per-scanline sprite-index lists as the sorted source of truth.
- Regression tests validate every generated row against the original sprite list and keep packed output identical to the unpacked reference path.
- The top-level desktop `uzebox-port-check` target now force-rebuilds the selected video variant so stale object files do not leak across Mode-3-like and Mode-24-RLE runs.

This prepares the real AVR renderer for a tighter scanline loop: copy 80 background bytes, then walk a small row-command list and patch only visible sprite pixels.

## Iteration 53

Adds masked packed-byte sprite-row spans for the 160x192 Mode-3-like renderer.

- Adds `JOUST_VM3LIKE_MAX_SPRITE_ROW_PACKED_BYTES`.
- Adds `JoustVideoMode3LikeScanlineSpriteSpan` with packed data and mask bytes.
- Adds `JoustVideoMode3Like_BuildScanlineSpriteSpan()`.
- Adds `JoustVideoMode3Like_ApplyScanlineSpriteSpan()`.
- Updates `JoustVideoMode3Like_RenderScanlinePackedDirect()` so sprite rows are composited by masked byte patching instead of one-pixel-at-a-time writes.
- Keeps the unpacked renderer and generic packer as reference/debug paths.
- Regression tests validate generated masks, data bytes, and application behavior against the existing pixel-level tile fetches.

This makes the renderer closer to an AVR scanline implementation: the loop can copy 80 packed background bytes, then patch a few masked sprite bytes per visible row without unpacking the scanline.


## Iteration 54

Adds a per-scanline packed sprite-span command list for the 160x192 Mode-3-like renderer.

- Adds `JOUST_VM3LIKE_MAX_SPRITE_SPANS_PER_SCANLINE`.
- Adds internal span-command storage and count tracking.
- Adds `JoustVideoMode3Like_BuildScanlineSpriteSpans()`.
- Adds `JoustVideoMode3Like_BuildScanlineSpriteSpansToInternalBuffer()`.
- Adds span buffer/count accessors.
- Updates `JoustVideoMode3Like_RenderScanlinePackedDirect()` to copy background bytes, build span commands, then apply span commands.
- Skips fully transparent row spans before they reach the renderer command list.
- Regression tests validate span-list counts, command data/masks, internal-buffer behavior, and invalid-scanline clearing.

This makes the renderer contract more AVR-like: the final scanline routine can consume a compact byte/mask command list instead of deriving span commands inside the hot rendering loop.


## Iteration 55

Adds sprite-span command-list accounting to the 160x192 Mode-3-like renderer cost model.

- Adds `JOUST_VM3LIKE_SPRITE_SPAN_COMMAND_BYTES`, currently 12 bytes per span command: two header bytes plus five data bytes and five mask bytes.
- Adds per-scanline span cost fields: visible span count, packed patch bytes, and command-list bytes.
- Adds whole-frame span totals to `JoustVideoMode3LikeCostEstimate` and mirrors them to `JoustVideoMode3LikeStats`.
- Adds worst-line span tracking: max span count, max patch bytes, max command bytes, and busiest span scanline.
- Clears the internal span buffer/count in `JoustVideoMode3Like_Init()`.
- Extends cost regression tests to independently rebuild span lists on every scanline and compare the results against the estimator.

This does not change renderer output. It makes the scanline workload visible in the same terms the future AVR loop will care about: how many compact commands are consumed and how many packed background bytes are patched on the busiest line.


## Iteration 56

Separates prepared sprite-span commands from the packed scanline render loop.

- Adds `JoustVideoMode3Like_RenderScanlinePackedFromSpans()`.
- The new span-fed renderer copies the packed 4bpp background row, then applies a caller-provided list of `JoustVideoMode3LikeScanlineSpriteSpan` commands.
- Updates `JoustVideoMode3Like_RenderScanlinePackedDirect()` to build the current line's span commands and delegate the actual packed-byte rendering to the span-fed path.
- Preserves invalid-scanline clearing and internal row/span buffer clearing behavior for the direct renderer.
- Extends packed scanline regression tests to render from separately built span commands and compare against the unpacked reference path.

This is another AVR-facing split: sprite command generation can now be moved before the hot renderer, while the scanline routine only needs to copy 80 background bytes and apply prebuilt `data/mask` patches.


## Iteration 57

Adds a desktop frame-level sprite-span command stream for the 160x192 Mode-3-like renderer.

- Adds `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM`; desktop builds enable it by default and AVR builds disable it by default.
- Adds `JoustVideoMode3LikeScanlineSpanRange` for per-scanline frame-span `start/count` metadata.
- Adds frame-span buffer, count, overflow, and range-table accessors.
- Adds `JoustVideoMode3Like_RenderScanlinePackedFromFrameSpans()`.
- Updates `JoustVideoMode3Like_RenderScanlinePacked()` to consume prebuilt frame spans on desktop while retaining the direct per-scanline builder as fallback/reference.
- Adds stream memory accounting to cost/stats: command bytes, range-table bytes, total stream bytes, and overflow count.
- Updates regression tests and the desktop Mode-3-like sanity check to catch frame-span stream overflows.

This makes the next AVR renderer target clearer: build or stream compact sprite-span commands outside the hot scanline loop, then render each scanline from only its prepared range.

## Iteration 58

Adds a compact variable-length sprite-span byte stream for the 160x192 Mode-3-like renderer.

- Adds compact span encoding as `[screen_byte][byte_count][data bytes...][mask bytes...]`.
- Adds `JoustVideoMode3LikeScanlineCompactSpanRange` for per-scanline byte-stream metadata.
- Adds `JoustVideoMode3Like_WriteCompactSpriteSpan()` and `JoustVideoMode3Like_ReadCompactSpriteSpan()`.
- Adds frame byte-stream buffer/range/overflow accessors.
- Adds `JoustVideoMode3Like_RenderScanlinePackedFromCompactFrameSpans()`.
- Updates the public packed scanline renderer to consume the compact frame byte stream on desktop builds.
- Keeps the fixed span-struct stream and direct per-scanline builder as reference/fallback paths.
- Adds compact stream accounting: encoded byte count, range-table bytes, total compact stream bytes, overflow count, and busiest compact-span scanline.
- Extends regression coverage to validate compact encode/decode, every compact scanline range, compact stream rendering against the unpacked reference, and compact cost/stats fields.

This is closer to the real Uzebox renderer contract: a scanline loop can consume compact byte commands from a staged buffer or SPI RAM source instead of walking C structs or rebuilding sprite rows during the hot path.

