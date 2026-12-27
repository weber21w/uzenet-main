# Authenticity backlog

Purpose: track every current implementation detail that is not yet proven to be
an exact reproduction of the original 1985 Apple II Oregon Trail disks/runtime.

This file is intentionally conservative. If a feature uses exact disk text or
assets but its layout, timing, RNG, renderer, controls, or surrounding behavior
is adapted/estimated, it stays on this list until that part is traced and
verified.

Current user priority: original gameplay rules and RNG/state behavior must be
verified independently of presentation timing. Current raft timing is accepted
as best effort; leave fractional-field tuning and rendering redesign for timing
out of scope unless a demonstrated gameplay/input defect or new user request
requires it. Timing entries stay documented, but do not by themselves imply a
logical gameplay mismatch or justify further timing work.

Status tags:

- **APPROX** — implemented, but some behavior/presentation is estimated.
- **CAPTURE** — matched from screenshots/video rather than fully recovered code.
- **PLATFORM** — deliberate Uzebox adaptation; preserve unless an optional
  strict-authentic mode is desired.
- **UNRESOLVED** — original asset/routine format is not yet fully understood.
- **INCOMPLETE** — known original behavior is still missing.
- **VERIFY** — source/data derivation is strong, but hardware/cycle comparison is
  still required.

## Rendering / platform

### A001 — HGR cross-byte artifact-color adjacency — APPROX

The fast AVR HGR renderer does not consult adjacency between bit 6 of source
byte N and bit 0 of byte N+1 when deciding white-vs-artifact color. Across the
original L0-L17 screens this changes about 0.55%-2.76% of output pixels versus
the exact host renderer (`docs/APPLE2_HGR_VIDEO_MODE.md`).

Later pass: add a cycle-safe boundary correction and compare captures.

The [actual emulator visual audit](VISUAL_COMPARISON.md) also observes much more
visible differences between Virtu output and native output: solid Apple II green
ground becomes striped native green/black patterns, with similar effects in
landmark skies/grass. The percentages above concern the project's host preview,
not actual Apple II emulator RGB equivalence. Pixel-identical presentation is
not established by matching source HGR bytes. See the audit for paired captures,
text/layout differences and coverage limits.

### A002 — startup/loading dwell — PLATFORM / VERIFY

The exact Disk-1 title pixels are preserved.  The normal SPI-HGR framebuffer /
software-blit path used from Pass 45 onward is source-concordant with the Apple
II program's HGR drawing model and is **not** itself considered an
approximation. Pass 47 attempted to keep that title visible while the resident
bank-1 cache loaded; Pass 48 deliberately removes that overlap because the
Uzebox HGR renderer and Bootlite/Bootloader5 SD path both own the same hardware SPI port.
Concurrent active HGR fetches and SD transfers are therefore unsafe without a
measured vblank-only scheduler. The 107-sector resident preload runs with active
rendering disabled, then the exact 7,680-byte title is cold-streamed into the
HGR framebuffer and displayed for two seconds.

Pass 53 adds one more explicit platform-only startup substitution: Bootloader5
SD initialization is run under a 200-line black no-SPI raster because the
published Bootloader5 implementation can time out when the active screen is too
short. This raster is not Apple-II/MECC behavior; it exists only around
`FS_Init()`, after which startup returns to rendering-disabled SD transfers and
then the normal 192-line HGR presentation.

Pass 56 also fixes zero-line `WaitVsync()` starvation through a blank-only
vertical callback, and resumes HGR at a fresh vertical boundary after SPI/page
work. The assembly scanline schedule is unchanged. This adds platform blanking
cadence under A002; the original Apple-II disk/read timing is still unmeasured.

What remains non-exact is the precise Apple-II disk-drive/read cadence and the
exact moment individual title drawing/loading operations overlap. A future pass
can restore visible loading only after proving that all SD traffic fits wholly
inside a renderer-safe blanking interval (`docs/STARTUP_TIMING.md`).

### A003 — keyboard/joypad substitutions and UI hints — PLATFORM

Pass 64 verifies mixed keyboard/pad use on landmark pictures: keyboard Y opens
and joypad Start closes, without a mode switch. Both input paths stay polled;
physical serial-keyboard/hardware verification remains open. See `LANDMARK_SCENES.md`.

Original keyboard input is supplemented with joypad Up/Down/A/B/START and, on
some screens, extra keyboard keys. Several screens include Uzebox-specific help
text. These controls are intentional but not present on disk.

Later pass: consider a strict presentation mode that hides all control hints
while retaining joypad support.

### A004 — INP cursor appearance/blink timing — APPROX

Several numeric/menu prompts use an underscore or local stippled block rather
than a proven reproduction of the MECC `& INP` cursor raster/blink cadence.

Later pass: trace the hidden input routine and replace all prompt cursors with
one exact shared implementation.

## Menu / informational presentation

### A005 — static information wrapping and geometry — VERIFIED / DYNAMIC OPEN

Pass93 displays source-exact HGR pages for Learn1..7, points-earned1..3 and the
occupation explanation. All84,480 bytes match the original input-only capture
in the actual AVR framebuffer. These pages live in the appended cold payload
and use the resident reader/decoder; complete startup and journey menu tours
preserve FLASH/EEPROM with zero programming/SPM hits. Existing line-set fallbacks
remain for read errors. Dynamic occupation selection, naming, Matt/store and
other generated dialogs still have adapted geometry. See
[PRESENTATION_POLISH.md](PRESENTATION_POLISH.md).

Later pass: recover original text-flow primitives for the remaining dynamic
screens, without changing the accepted rendering/timing exceptions.

### A006 — monitor color-adjust swatches — SOURCE BYTES VERIFIED

Pass93 restores the entire original Learn6 page, including all four MENU7410
color-adjust rectangles, their positions/sizes and source phase bits. The actual
AVR framebuffer matches every source byte. Physical-TV calibration and RGB
fringes remain outside this claim.

### A007 — Top Ten records and persistence — IMPLEMENTED / PRESENTATION VERIFY

Pass69 implements original strict qualification, tie order, descending insertion,
15-character name correction and the three rating thresholds. Ten original
HISCORE.SEQ records remain in the appended payload. EEPROM0610..06E9 stores a
CRC-protected overlay;217 interrupted writes are rejected. Actual AVR tests
verify all ten rows after insertion and unchanged EEPROM when viewing scores.
Pass85 corrects arrival-category rows: WIN625 occupation scaling now applies to
each row and END50050 half-ox rounding applies to the oxen row. The prior total
was already correct. Shared production arithmetic matches 1,313 original
END/WIN instruction cases (10,504 category values), including all occupations,
four health classes, 644 half-ox cases and source rating thresholds. A fresh
original TAS replay preserves 124,755,968 low-RAM bytes. Actual AVR numeric
renderer calls and terminal saved score/rating match for three occupations;
read-only display preserves party/RNG/FLASH/EEPROM and hits no programming/SPM.
Numeric boundaries are labeled seeds, not complete reachable games. Details:
`../PASS85_SCORE_RULES.txt` and `tests/build/parity-score85/` from project root.

Pass92 adds full quantities, health/resource descriptions, singular/plural labels
and cash cents. Pass93 restores WIN's base-then-multiplied reveal and separate
acknowledgment gates for carpenter/farmer. Actual AVR checks cover all five
base/final pages, original totals, exact quantity/description/point/explanation
glyphs, both input devices and terminal save/rating persistence, with unchanged
party/RNG/FLASH/EEPROM during display. The1,313-case original numeric oracle
also covers every base category and source display quantity. Progressive printing
and exact dynamic score geometry remain presentation work (A012).


## FIRST.IMA / OREGON.IMA artwork

### A008 — wagon-family naming scene — IMPLEMENTED / TEXT VERIFY

Pass71 replaces the substitute composite with the original FIRST.IMA record0,
selected by MENU6015's IMAGE1. DFT7 still selects FIRST, rather than OREGON.
The 38-byte by100-row illustration now decodes directly from the resident
appended asset. Its region matches the original TAS and the running AVR ROM.
Surrounding name-entry text and cursor geometry remain A004/A005.

### A009 — Matt — IMPLEMENTED / TEXT VERIFY

Pass71 replaces the screenshot reconstruction with FIRST.IMA record3: seven
bytes by132 rows, drawn at0,50 by BUY SUPPLIES2020. The IMA decoder now handles
alternating-byte runs, rather than treating them as blank runs. The footer moves
to row183 so it does not overwrite Matt's last three rows. Original machine-code
IMAGE execution, the TAS crop and actual AVR framebuffer agree. Text/window
layout and printing cadence remain A004/A005/A011.

### A010 — food/clothing/ammunition illustrations — IMPLEMENTED / TEXT VERIFY

Pass71 restores all three directly from OREGON.IMA records1/4/5 at the original
150,140 /146,140 /149,140 coordinates. Precomputed HGR rows preserve pixel shifts
and phase bytes;1,078 bytes reside in the appended payload. Original IMAGE
execution and actual AVR framebuffers match all three regions; food/clothing
also match the supplied original TAS screens. The food paragraph/prompt rows
move above its picture. Whole store text/window geometry remains A005/A024.

## Timing / transitions

### A011 — capture-tuned transition delays — CAPTURE

Several visible waits were chosen from observed video rather than recovered
machine timing, including approximately:

- `Going back to 1848...` dwell;
- bare L0 background before BUY SUPPLIES overlays;
- redraw pause between the two supply-intro overlays;
- `Now loading the wagon...` dwell.

The original delays often emerge from disk/file-loading time rather than an
explicit timer, so a later pass should decide whether to emulate original
logical sequencing or drive-speed timing.

### A012 — progressive Top Ten timing — CAPTURE

Separate from A007 data: the few-frame delay between name, points, and rating is
observational, not yet tied to the Apple II print/runtime timing.

## Audio

### A013 — Apple speaker reproduction — PLATFORM / TIMING VERIFY

Recovered disk tunes and speaker code drive the Uzebox phase accumulator.
Collision/MS17 queues retain original traced speaker-edge durations, with a
144/143-cycle linked audio ISR and exact sync edges. Actual emulator tests
verify84 collision notes,7821 samples, two PWM levels, mute gates, silence and
arrival ordering. The raft now accepts Control-S through the keyboard driver.
Apple pulse duty, analog output, BASIC overhead between calls and hardware
calibration remain unverified; parent tunes retain field quantization.


## Randomness / simulation

### A014 — random generator and arithmetic — IMPLEMENTED / BROADER INPUT VERIFY

The five-byte Applesoft stream matches2362 original TAS calls,4501 isolated
seeds,512 negative integer seeds and3072 continuous oracle steps. Pass69
preserves E97F's carry-sensitive consecutive-zero multiplication shortcut and
BASIC operand order.8992 original ROM primitive operations,4096 chained
operations,800 structured multiplications and2057 FOUT/FIN conversions match.
Weather, trade, river and quantity expression checks use full stored numbers.
Hunting uses its separate recovered48-bit LC generator; FLOAT uses Applesoft.
Pass87's long original winter sequence exposed right-literal precision in
3225's FS+.8: FIN retains extension$80 before addition. The daily path now does
so;1058 original-ROM literal cases pass, including132 that disagreed previously.
The equivalent FAC loader packs bytes directly; existing primitive/chain/text
checks pass. Pass88 also preserves original FIN probability constants, H/1500
extension through addition and both rounded blizzard water assignments. Its
complete winter travel fixture verifies refreshed nested-rest probability
matrices. Other parsed-literal expressions, arbitrary initial menu input/
seed-clock equivalence and broader branch coverage remain open.


### A015 — daily simulation — IMPLEMENTED / BRANCH VERIFY

Daily production state uses original stored Applesoft numbers. All693 numeric
outputs across99 original days match exactly, as do weather/RNG states;
480 further original-ROM weather entries and7200 event thresholds match.
The observed route runs continuously from departure through Oregon, with no
later state injections. Cached BS/FC/OP refresh boundaries, half oxen, medical
follow-up, death compaction and pending-day recovery are ported and tested.
Pass87 adds native continuous comparisons of two complete original keyboard-only
rest sequences through starvation/medical terminal death:150 and386 daily
attempts,534 completed updates plus two terminal partial days,21 medical
follow-ups and10 removals. The longer case spans winter,80 snow days, thaw,
year rollover and28-day February. Numeric/actor/cache/RNG state matches with
temporary source rest P=0/D=0 normalized. Source3225's literal precision is fixed.
Actual AVR rest menus also match all536 endpoints with zero programming/SPM
hits and unchanged FLASH/EEPROM. Pass88 adds a complete Fort Laramie-region
winter travel branch:33 outer days,11 nested rest days, six blizzards and a
four-day snowbound delay. Native and actual AVR state/probability matrices
match, with zero programming/SPM hits. Native setup also verifies217 rest days.
Other mountain climates and arbitrary complete branches remain open. Variable travel animation and user-
interruption timing remain A018/A019. See `../PASS87_SURVIVAL.txt`.


### A016 — rest days — IMPLEMENTED / BRANCH VERIFY

Resident rest/trade/hunting return/crossing delays share the exact daily engine,
including original calendar behavior and cached-factor call boundaries. Forced
replacement trading and pending travel resume have native and actual AVR checks.
Pass87 adds the full original150/386-day rest-to-death sequences underA015,
including medical cached-factor refresh at source rest P=0, illness expiry,
food exhaustion and terminal partial-day behavior. Broader rest/input histories
remain open.


### A017 — river water/rain/snow — IMPLEMENTED / BRANCH VERIFY

Full stored water/snow/thaw values replace Q8 arithmetic; Q8 fields are mirrors
for UI/legacy migration. Original daily values, strict weather/event boundaries,
frozen river geometry and1536 original-ROM crossing expression cases match.
The crossing matrix composes rest from the separately checked daily engine;
it is not1536 complete original-game replays. Pass86 adds complete keyboard-only
original Kansas ford/ferry and Green ford/failed-float captures, including five drownings, nine camp days and six ferry
waiting days. All four match production C and actual AVR numeric/RNG/inventory/
compaction/cache state. Pass89 adds nine complete original/AVR shallow, wet,
muddy, rejected/declined and break-loose ferry histories, including drowning.
All126 menu states and1808 animation draws match. Rough fording and guided
fording are unreachable under checked original source/data water invariants.
Sixteen synthetic original50120→50125 cases verify ferry trouble with zero loss.
Broader input histories and river presentation remain open.


## Travel animation / events

### A018 — prairie scroll and wagon animation cadence — APPROX

Pass71 corrects the wagon placement from182 to the original186 pixels, including
the four-bit shift in all three frames. Original IMAGE hashes verify those
placements; precomputed rows remain in the resident appended payload.
PRAIRIE.IMA horizon and three wagon frames are exact. Their Uzebox scroll rate,
frame cadence, and some pause/update intervals are chosen for visual similarity;
the exact `WX/WP` machine-language timing has not been reproduced. Pass 59
blanks rendering for foreground sprite/scroll SPI writes and resumes at a safe
boundary. Its 24 animation steps now include those additional fields.

### A019 — travel interruption controls — PLATFORM

Original routine checks RETURN to size up the situation. Uzebox additionally
accepts SPACE/A/START for accessibility.

### A020 — event coverage — IMPLEMENTED / BROADER BRANCH VERIFY

All fifteen rolls, including zero probabilities, run in original order. The
successful TAS matches continuously through repair, illness, trading, graves,
South Pass, all later landmarks, crossings/guide, Barlow and1798 points.
Resident graves, forced spare/zero-ox blocks, event Return, cached-factor
refreshes, half-ox theft and medical/death handling are implemented.1536 LF
source/ROM cases include the original100.5-ox overlapping-comparison quirk.
Pass86 additionally matches complete original river-rest/loss/death paths,
including repeated drowning compaction without cached-factor refresh. Pass87
adds complete long-rest/starvation/medical-death original captures and a winter/
year-rollover rest sequence. Pass88 adds an input-only original snowbound
winter-travel capture and C/actual AVR comparisons through Independence Rock.
It corrects nested-rest RE refresh, probability precision and blizzard water
rounding. Pass89 adds the rare river evidence underA017/A021. Other travel/
control/seed histories still need broader original coverage. Presentation remains
underA005/A018/A021.


## River crossings

### A021 — CROSS.LIB animation/presentation — APPROX / BRANCH VERIFY

Pass92 keeps the completed crossing picture behind wrapped results and fixes
loss-list/name spacing. Four actual AVR histories preserve3,640 background
bytes outside the dialog/footer, with exact gameplay endpoints. Exact crossing
bank rasterization and dialog/frame geometry remain unverified.


Full-FAC river rules and frozen geometry replace the old Q8 arithmetic. All
four observed TAS floats and 912 animation RNG transitions match. The 1,536
crossing-expression matrix includes ford, float, ferry, guide/loss and drowning
boundaries, composed with independently checked daily rest. Pass86 adds four
complete original input-only crossing variants: Kansas ford loss and six-day ferry, Green ford with four drownings, and failed Green
float after nine camp days with one drowning. All678 animation RNG draws and
source numeric/name/condition/cache endpoints match production C; the same four
choices/compaction paths pass actual resident AVR menus with unchanged FLASH/
EEPROM and zero programming/SPM hits. Port tests seed only initial crossing
checkpoints. Pass89 adds nine natural rare/rejected crossings with126 exact
AVR menu states,1808 individual animation draws, unchanged FLASH/EEPROM and zero
programming/SPM hits. Source invariants classify rough/guided fording unreachable;
16 explicit original-statement synthetic inputs cover zero-loss ferry trouble.
All15 outcome codes have classified evidence, rather than a blanket full-history
claim. Broader complete input histories remain open. See `../PASS89_RARE_RIVERS.txt`. Bank strokes
follow CROSS.LIB; exact line rasterization, IMAGE alignment, framing and animation/input cadence still need
screen-by-screen comparison. Tombstone and death compaction are implemented.


### A022 — later river screen-by-screen visual verification — VERIFY

Kansas has user captures; Big Blue, Green, and Snake were generalized from the
same original engine/data but have not yet been compared screen-by-screen to
original captures/hardware.

### A023 — Columbia FLOAT — IMPLEMENTED / TIMING APPROXIMATE

Both original input-only FLOAT variants match continuously:219 ticks/13
collisions to death, and225 ticks/one collision plus tick226 missed landing.
Full RNG, inventory, source name-only compaction and initial/full hit box match.
The renderer now preserves DPB priority, saved-background history and shifted
spill phase.444 original tick frames and two missed-landing glide frames match
all 3425280 HGR bytes. An initial stationary raft remains invisible until moved,
matching FLOAT1140. Quiet no-loss missed landing, glide, source singular labels,
loss-before-audio order and Control-S are implemented. Top Ten is A007.

Pass 73 replaces six-field ticks with exact native graphics work and calibrated
BASIC costs. Pass 74 also times accepted-input restoration, original compaction,
rock removal and box reset.3,072 new boundary cases plus13 unaltered original
paths match production compaction and exact numeric removal clocks/DPB state.
Calibrated resume phase residual is below 0.278 fields in that fixture. Both full
AVR variants pass 444 bodies total without later state/RNG injections; all 13
surviving resume phases are within one field, with zero overruns. Arrow input
survives restoration, and a struck rock stays visible until after compaction.
C restoration/removal matches 199,680 original HGR bytes at 26 phase endpoints.

Pass75 adds calibrated live loss-roll work and the full collision player
envelope:84 tones/84 rests,8,323 samples.3,072 source boundaries plus14 original
paths match loss/RNG and source RND counts; original rolling residual is below
0.086 fields. Leading setup and body gaps match the original instruction
components. The queue shares only temporary graphics scratch, preserving
persistent DPB history. Source dialog construction after audio, BASIC/heap and
cancellation/held-level analog details remain unproven. Terminal
transitions, per-field input/progressive drawing and physical hardware remain
unproven. The glide's88427-clock spacing is measured for16→17, not every
position/cache state. UI geometry and analog speaker differences are open.
Do not call FLOAT real-time gameplay1:1 from these bounded checks.

Pass79 adds the previously missing collision750-to-SPACE-ready construction
budget (42–64 source video fields in the captured paths). An instruction oracle
matches all 14 independent unmodified-emulator boundaries in cycles, active RAM
and full language-card RAM. A live text/glyph/variable-count model, without
movie/tick lookup, is within 0.044 fields on 14 originals and 4,096 varied text
boundaries (1,041 held out before fitting). Actual AVR drift (219 ticks) and stationary (225 ticks)
runs reach 13 surviving first-poll boundaries within one field, with zero dialog
overruns and 388 bytes of measured stack margin. Early keyboard SPACE plus
joypad START expire before polling; a fresh acknowledgment succeeds, and
post-acknowledgment steering remains latched. This closes the missing input
gate, not progressive drawing or exact dialog geometry. Arbitrary heap GC,
terminal-transition clocks, broader input histories and analog/hardware
equivalence remain unproven.

Pass80 replaces the adapted loss-dialog geometry with the source800/41000/
41005/41100 frame, proportional text, word wrapping, SPC3 indentation and
centered footer. Production C matches 31,572,480 HGR bytes across 14 independent
original collision dialogs, one original missed-landing dialog and 4,096 labeled
source text boundaries. Text-window overflow wraps to the top and paints only
stored glyph bounds, preserving the source overprint behavior. All 96 disk font
descriptors verify that the padded cache glyphs preserve those bounds. Final
dialog framebuffer geometry/text is therefore matched on these cases. Live
AVR drift (219 ticks) and stationary (225 ticks) also matches 14 complete dialog images (including the
missed landing), with collision input gates within one field, zero overruns
and 497 bytes of measured stack margin. Source progressive construction and per-field pixel/color equivalence remain open.
The A001 display-color exception and the other A023 timing/hardware limits are
unchanged. Evidence: `../PASS80_RAFT_DIALOG_PIXELS.txt`.

Pass81 follows the source's clearing, HPLOT edge and buffered-line reveal order.
The native stage model matches 97,366 source checkpoints with maximum residual
below 0.089 fields. All 316 visible checkpoints from two unmodified original
replays match production C and the actual AVR, including the fatal drift dialog.
The guarded continuous runs reach their checkpoints within 1.173 original
fields; SPACE readiness remains within one field. All 334 drawing batches pass
the active-HGR SPI guard, with a 61,284-clock peak against a 72,800-clock
reservation. The glyph merge is AVR assembly, checked over 14,912 linked opcode
cases. Sparse clock-table compression preserves the previous input estimator.
This closes immediate whole-dialog presentation on collision dialogs, while
partial pixels inside each native batch and exact per-field/scanline playback
remain unproven. Missed-landing progression, arbitrary heap GC, A001 color,
terminal clocks and physical hardware remain open. Evidence:
`../PASS81_RAFT_PROGRESS.txt`.


Pass 82 adds measured 950 loss preparation, progressive window construction,
first-input gating and restore-to 960 timing, including the quiet branch. One
unmodified source path plus 2,048 labeled inventory/RNG/history boundaries match
production loss results. 1,313 intermediate images match production C. Combined
stage/input-ready residuals are below 0.250/0.163 original fields; restore is
below 0.146. The longer header has a measured full-GUI correction, and all clocks
remain calibrated. Graphics-word packing and 16-bit loss weights are lossless;
resident execution and the single-UZE packaging remain intact. Exact arbitrary
heap/GC histories, partial-stage pixels, terminal/loading/arrival clocks, A001
color and physical hardware remain open. Evidence: `../PASS82_RAFT_MISSED.txt`.


Pass 83 replaces fixed 960 spacing with measured first/new-B/loop/final work and
exact native DALLES call clocks, preserving fractional timing through 950. One
unmodified path and 378 labeled source boundaries match3593 graphic-cycle/DPB
endpoints and 3593 HGR frames across all 18 positions and nine prior sprite
histories. The accumulated BASIC model residual stays below 0.048 fields.
Production AVR matches 171 pictures, within 0.960 fields, and the900 gate within
0.520 fields. Source H1 allocation flags, full party/RNG, FLASH/EEPROM and zero
SPM guards pass. Frame-internal pixels, arbitrary heap histories, normal 900
painting/loading/arrival clocks, A001 and hardware remain unproven. Evidence:
`../PASS83_RAFT_GLIDE.txt`.


Pass 84 adds900's final raft picture and pre-disk 33000 gate to normal and missed
landings. A fresh input-only original landing at 206 preserves 142114816 prior
low-RAM bytes; a second original missed path and nine labeled boundaries match
11 C framebuffers, complete DPB and numeric call cycles. The normal picture
restores 104 skipped bytes. Source setup/tail constants match all 11 measured
paths; actual AVR image/gate residuals remain below 1.119 fields. Signed24 clock
packing and the 17-clock assembly reader preserve all 199 existing coefficients.
Exact per-scanline/input/heap behavior,33000 disk/read work, WIN presentation,
A001 and hardware remain open. Evidence: `../PASS84_RAFT_LANDING.txt`.


## Trail command/game coverage

### A024 — journey fort/store presentation — APPROX

Pass92 fixes initial Matt-store item/price row spacing so the last row does not
overwrite the lower green separator. Other store/window geometry remains adapted.


Pass 41 implements the original `BUY.LIB` purchasing mechanics: store
availability only at `LM$(LM,1)=1` locations, the seven original item types,
base prices from `VAR.BIN`, 25% price increases at the exact landmark
thresholds, affordability checks, ox/food/spare-part capacity limits, ammunition
boxes adding 20 bullets, and live inventory/cash updates. The screen geometry is
a manual HGR translation of the recovered `DFW/WIND/CO` layout rather than a
pixel-verified reproduction.

Later pass: compare every fort-store screen to Apple II captures or implement
the original window/text primitives closely enough to generate the recovered
BASIC layout directly.

### A025 — landmark progression — IMPLEMENTED / BRANCH VERIFY

The supplied TAS route reaches every observed later landmark through Oregon;
twelve actual picture/music/mixed-control inspections pass. Resident graves can
be declined or viewed without changing party state or writing flash/EEPROM.
Pass86 adds complete alternate original crossing/loss/drowning coverage on
four variants with matching resident AVR results. Broader route forks and
winter/starvation/medical death still need complete original input-only coverage.
Manual presentation exceptions remain.


### A027 — hunting — AVR LOGICAL MATCH / TIMING ACCEPTED

Pass 91 restores HUNT50010's original inverse keyboard illustration from the
resident cache. Pass92 replaces the whole static instruction page with the original captured
HGR bytes, including the rifle and geometry. Pad hints use verified blank space;
every other byte matches. Hunting timing and logical rules are unchanged.

The recovered LC image SHA2565a2a820c89b3c7d3fa9ef4332504e762811c4d2719123a7b0a1d181bed859eb0
supplies RNG, scenery, hunter/animal/corpse banks, projectiles and collision rules.
The capture fallback and ray-shot approximation are removed.7500 continuous
original ticks match controls, actors, ammo, meat and RNG;5000 complete HGR
frames match.20480 additional player-control ticks cover80 sequences/five zones.
Original initial period1, acceleration, pending turns/speed across hunts,
three-tick polling, Control-P pause and two-Escape abort are preserved.
Pass71 also translates the physical keyboard's P+CTRL modifier to the original
control code16; previously only already-translated injected input paused.
A paused hunt also leaves its completed framebuffer untouched.

Pass90 compares all7500 logical ticks in the actual packed resident AVR,
including final ammo/meat and exact hunter/actor/projectile/RNG state. Initial
seed only, then accepted logical key events; no later state correction. All
three complete2500-tick hunts have zero SPM/programming hits and unchanged FLASH/
EEPROM. Earlier repeated hunts also exercise mixed controls and Control-P/Escape.

Original drawing is instruction-paced without a main-loop VSync wait. Idle/
armed/moving captures take1463/1454/1539 fields, with variable tick costs. The
user explicitly accepts approximate hunting timing; port1464-field scheduling
remains. Physical key delivery/seed-clock phase is not claimed identical, while
the seed transformation and LC RNG on equal inputs remain source-exact. This
acceptance does not close main-game startup RNG or prove arbitrary input histories.

Fresh original armed/moving observation preserves all5000 tick states, HGR hashes,
cycles and fields. No speaker-state edges are observed. No PCM waveform is
available from this headless core; analog audio and physical hardware remain
unverified. No new gunshot or rendering/timing redesign is introduced.
See `../PASS90_HUNTING.txt`.


## Verification debt

### A028 — embedded ROM transitions — PLATFORM / VERIFY

The single padded UZE contains startup, journey/hunting and endgame programs
plus every runtime asset. The party wire is version 5 / 165 bytes with CRC and
migration checks. Repeated hunting, rest, trade, information and ordinary Back/
Escape never program flash; emulator SPM/programming guards and unchanged
FLASH/EEPROM checks cover them. Startup and infrequent terminal/endgame chapter
boundaries use Bootloader5. Returning scores/terminal tombstones use EEPROM
overlays; no SD runtime files or per-tick writes are added.

Stage checkpoints are entry/return snapshots, not general journey saves.
Resetting a stage can restart from its entry. Loading latency, blanking and
physical hardware behavior remain Uzebox adaptations requiring verification.


### A026 — AVR build/disassembly and real-hardware comparison — VERIFY

Pass89 preserves Pass88 menu/journey/raft at45840/61344/61066 of61440 bytes, with2560/2816/
3072 static SRAM and one356864-byte padded UZE. The parsed-literal correction
fits alongside an equivalent smaller FAC loader. Physical hardware remains
unverified; current build/test scope is documented in the Pass89 evidence file.

Historical Pass75 kept menu/journey at44,780 /61,272 bytes; raft was57,412 bytes
with body/loss/player/resume work timing. Journey has168
application bytes free, and the single padded release is351,744 bytes. All three linked HGR dispatchers pass262,144 path checks each.
The following sizes are historical milestones. Physical hardware capture remains
open; emulator/source checks do not replace it.

Host syntax/preflight/timing-source checks pass. External AVR builds now provide
real size data. Pass 46 linked at **63,858 bytes**, which fits the physical
ATmega644 flash but exceeds the Uzebox `.uze`/bootloader application reservation
of **61,440 bytes** by 2,418 bytes.

Pass 47 therefore moves 252 constant UI drawing records out of AVR instructions
and into the resident appended-data blob, while leaving the exact 22,528-byte
cycle-counted HGR renderer untouched. A directional host `-Os` compile reduces
`startup_flow.o` by about 5.35 KiB versus Pass 46, but only the user's AVR 5.4
link can establish the final `.uze`-eligible program size. Pass 47 also cold-
streams the exact boot title, reducing resident preload from 119 to 107 sectors.

Pass 54 now has a local AVR toolchain and a successful production link/packrom
build: **59,996 program bytes**, **2,006 static SRAM bytes**, and a verified
**200,619-byte single UZE** with the original dependency appended at byte
61,952. This leaves **1,444 bytes** below the bootloader application ceiling.
Source timing checks pass; independent linked-disassembly timing confirmation
and real-hardware startup/display/audio captures remain required.
Each authenticity-closing pass should include hardware comparison where timing,
color, or audio is involved.

Pass 56 now links **58,522 program / 1,906 static SRAM bytes** in the parent
and **38,870 program / 865 static SRAM bytes** in the embedded raft/hunt ROM.
The verified **264,704-byte** single UZE contains all assets/code. An ELF budget
guard rejects overflow before packrom can silently truncate it. Gameplay test
results and exact ROM SHA-256 are in `tests/results/party_raft_emulator.json`.

---

## Rule for future passes

Every future `PASSxx_*.txt` should contain an **Authenticity exceptions** section.
For each changed feature, it must either state `none` or list the relevant Axxx
entries/new entries. Any new approximation, capture-derived substitution,
platform exception, unresolved asset, guessed timing, incomplete mechanic, or
non-original RNG/math path must be added to this backlog in the same pass.

Closing an entry requires documenting the original disk/source/runtime evidence
and the verification used to replace the approximation.


## Original-game comparison evidence (Pass 58)

The supplied TAS completes in the unmodified BizHawk 1.10.0 Virtu core with
verified disk-bundle and firmware hashes. Two complete captures match all
recorded frame, RAM and video data. Original result: July 9, 1848, five
survivors, score 1,798, using Barlow. `TAS_REFERENCE.md` documents the adapter
and provenance; `TAS_ACCURACY.md` separates confirmed local matches from
daily/RNG differences. Full port journey equivalence remains false. This TAS
skips FLOAT and does not close A023's original raft cadence verification.


## Daily state and compatibility (Pass 59)

Party version 2 adds daily carries/weather in 116 bytes, retaining the old
105-byte prefix offsets. Valid version-1 checkpoints migrate with zeroed added
state; new saves and child returns carry version 2. Nonzero daily fields survive
actual ROM transfer. Original daily observation does not change frame/RAM/video
results. See `DAILY_SIMULATION.md` for validation and remaining numeric/model gaps.
