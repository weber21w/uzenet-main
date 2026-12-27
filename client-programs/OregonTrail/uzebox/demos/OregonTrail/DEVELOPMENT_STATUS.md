# Oregon Trail Uzebox port — Pass 91

Current emulator verification uses upstream CUzeBox-ex `f508393`, built cleanly
and retained as `tests/build/cuzebox-latest/cuzebox`. The outer UZE and both
embedded programs now declare `areaweight=1`. With `.UZE HINT` selected, the
live emulator confirms high-resolution area sampling on the title, journey,
end choice and raft instructions. Raw cycle and actual display captures are
kept separate. See [current emulator verification](docs/EMULATOR_VERIFICATION.md).

Title-menu alignment follow-up: option 4 was missing the two-space indent used
by options 1–3. Its dependency-resident drawing origin moves from x32 to x48,
matching the original 16-pixel indent without changing any string/table offsets.
Latest local single-file ROM: [default/OREGON85.UZE](default/OREGON85.UZE),
356,864 bytes; SHA256
`1ecca8d39a6f774345debdf4d425215a14ce4b2b7aaa99577a7de946dcff1eba`.
See `tests/results/title_indent/` for the fresh title capture and pixel-shift
verification of the preceding alignment build. The added video hints change
only container metadata and integrity fields; all AVR code/assets and program
budgets are unchanged. Published downloads are unchanged.

## Section/color audit build

The [menu section/color audit](docs/UI_STYLE_AUDIT.md) compares 34 original/native
screen contexts, with two supplemental post-game views. It corrects solid white
inverse headings, intended monitor colors, blue pace underlines, green store
rules, travel status numerals, arrival caption/date and score-heading modes.
MENU and WIN Top Ten headings now retain their distinct source styles. The
original hunting keyboard illustration is resident again. Idle name/epitaph
editors stop repeatedly blanking their screens while waiting for input.

This is evidence for the named sections and color classes, not all-screen pixel
or layout equivalence. River-result backdrops, shortened score labels and some
hunting-instruction presentation remain documented differences. RGB fringes,
raft timing and hunting cadence are unchanged.

Audited color build: [frozen OREGON85.UZE](tests/build/parity-ui91/OREGON85.UZE), **356,864 bytes**.
SHA256: `20a8f35bee5a40963f5b857bbb449fbd6a3c25ce49455107191909eef1703565`.
Menu 45,950/61,440; journey 61,380/61,440 (**60 free**);
raft 61,112/61,440 (**328 free**). Static SRAM 2,560/2,816/3,072.
Runtime assets and embedded programs remain in the one padded UZE. Resident
menu execution has zero programming/SPM hits and unchanged FLASH/EEPROM. Three
repeat-hunt checks use the byte-identical final journey executable/dependency;
the final menu build directly verifies score/save/return and visible idle editors.

This local Pass 91 build has not replaced the published Pass 90 downloads.
Frozen evidence is under `tests/build/parity-ui91/`.

# Previous release — Pass 90

Hunting's logical engine now has continuous actual packed-AVR evidence: all7500
ticks from original idle, armed and moving hunts match hunter state, actors,
projectiles, ammo/meat/kills and LC RNG. Each port run receives one labeled
initial hunt seed, then only the original accepted logical keys at the control
boundary. No later gameplay/RNG corrections occur. All2500 ticks complete in
each hunt, results match, and all three preserve FLASH/EEPROM with zero SPM/
programming hits. This verifies the real resident program, beyond the host model.

The original draws directly and uses instruction-paced busy loops without a
VSync wait in its engine loop. Original idle/armed/moving durations are1463/
1454/1539 fields. Its variable partial-raster cadence remains an explicitly
accepted adaptation; the port retains its1464-field budget. This is not a claim
of wall-clock key delivery or original seed-clock phase equivalence. The LC RNG
seed transformation and subsequent stream remain source-exact on equal inputs.

Two fresh unmodified original shooting replays reproduce all5000 frozen tick
states, HGR hashes, cycles and fields while adding speaker observation. No
speaker-state edges are observed. Headless PCM output is unavailable here;
no analog waveform or invented gunshot claim is made.

No gameplay correction or assembly rewrite was needed. Runtime bytes remain
Pass89/88. Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), **356,864 bytes**.
SHA256: `71a61478249e120590aa26d5f9768fbd604e8594641b504892c0c6cf3cc345af`.
Menu45,840/61,440; journey61,344/61,440 (**96 free**);
raft61,066/61,440 (**374 free**). Static SRAM2,560/2,816/3,072.
All assets/programs stay in one padded UZE and hunting remains resident.

See [Pass90 evidence](PASS90_HUNTING.txt), docs/RESIDENT_HUNTING.md and
hash-bound tests/build/parity-hunt90/. Hunting rules are reasonably verified for
the documented scope, with accepted timing kept separate. Physical hardware,
main-game startup seed-clock equivalence and broader whole-game histories remain
outside a blanket1:1 claim. Raft timing is unchanged.

# Previous release — Pass 89

The named river-outcome gaps now have bounded original evidence: nine new
keyboard-only histories cover wet supplies, dry fording, minimum-depth floating,
safe/stuck mud, shallow float/ferry rejection, ferry refusal and ferry break-loose
losses with/without drowning. Production C and resident AVR match126 menu states,
all result/compaction endpoints and1808 individual animation RNG draws across904
strokes. Original runs retain supplied TAS prefixes and use no guest patches;
port runs use labeled initial river checkpoints with no later state injection.
All nine preserve FLASH/EEPROM and hit zero programming/SPM guards.

Source/data checks show rocky-river fording and guided fording are unreachable
in ordinary play: nonnegative water keeps those rivers at least20/6 feet deep.
For the unusually unlikely ferry trouble with zero loss, sixteen explicitly
synthetic post-wait inputs execute original BASIC50120→50125, including the
actual loss subroutines and message selection. All match production C. These
are rule-boundary checks, separately labeled from the nine natural histories.
Together with Pass86, all15 river outcome codes have original replay, source
reachability or original-statement boundary evidence; this is not exhaustive
proof over every input/seed/history.

No gameplay correction was needed. Release/assets/executables are byte-identical
to Pass88. Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), **356,864 bytes**.
SHA256: `71a61478249e120590aa26d5f9768fbd604e8594641b504892c0c6cf3cc345af`.
Menu45,840/61,440; journey61,344/61,440 (**96 free**);
raft61,066/61,440 (**374 free**). Static SRAM2,560/2,816/3,072.
Everything remains in the padded UZE; repeatable gameplay stays resident.
Raft presentation timing stays at the accepted best effort.

See [Pass89 evidence](PASS89_RARE_RIVERS.txt), docs/RIVER_GAMEPLAY.md and
hash-bound tests/build/parity-rare89/. Full preflight passes. Prior Pass88
continuous TAS-route/party/hunt results apply to the identical release and are
identified as carried evidence, rather than rerun claims. Broader travel/control/
seed histories, other literal expressions, presentation and physical hardware
remain unverified. **Full1:1 gameplay remains unproven.**

# Previous release — Pass 88

Winter travel now matches a complete original Fort Laramie→Independence Rock
variant:33 outer travel days plus11 forced rest days, six blizzards and a
four-day snowbound delay. It reaches January15,1849 with724 food and original
RNG80294f3585. Stored numeric state, inventory/cash, half oxen, names, medical
conditions, cached factors and probability matrices match production C and
actual resident AVR gameplay. Native checks also match217 preparation rest days.

This exposed and fixed three rule details: original parsed probability literals
and an unrounded H/1500 intermediate, both rounded water assignments during a
blizzard, and refreshed event probabilities during nested rest. The15-entry
probability matrix now occupies existing SRAM alignment padding and reduces the
caller stack. Journey space improves from61372 to61344 bytes; no assembly or
rendering change is needed.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), **356,864 bytes**.
SHA256: `71a61478249e120590aa26d5f9768fbd604e8594641b504892c0c6cf3cc345af`.
Menu45,840/61,440; journey61,344/61,440 (**96 free**);
raft61,066/61,440 (**374 free**). Static SRAM2,560/2,816/3,072.
Every runtime asset/program stays in the padded UZE. Repeatable gameplay remains
resident; winter travel hits zero programming/SPM guards and preserves all
FLASH/EEPROM. Raft presentation timing stays at the accepted best effort.

Build preflight passes. Fresh continuous TAS-route and party/audio/resident-hunt
regressions are recorded in tests/build/parity-snow88/. See
[Pass88 evidence](PASS88_SNOWBOUND.txt). The original winter movie boots an
unmodified verified core/game and changes only keyboard inputs after13096 TAS
frames; all53641216 prefix RAM bytes match. Port checks start at labeled rest/
travel checkpoints, with no later state injection inside either window.

Other rare/input histories, mountain-region climates, arbitrary parsed-literal
expressions, hunting real-time/seed phase, presentation and physical hardware
remain open. **Full1:1 gameplay remains unproven.**

# Previous release — Pass 87

A complete original winter run exposed a one-bit fatigue rounding gap on day232.
The daily FS+.8 path now retains the original FIN literal extension until the
sum is stored.1058 independent original-ROM literal cases pass;132 disagreed
with the previous rounded-literal path. A bytewise FAC loader preserves numeric
semantics and fits the correction while reducing application space overall.

Native production C and actual resident AVR menus match two complete original
survival sequences:150 days on filling rations to starvation/party death, and386
days on bare-bones rations through winter, year rollover,80 snow days, thaw and
spring starvation/party death. All536 complete/terminal day endpoints match
numeric/RNG/inventory/name/condition/cache state, including21 medical follow-ups
and10 deaths. Port runs use one labeled initial checkpoint per case with no
later state injections. FLASH/EEPROM stay unchanged and programming/SPM hits
remain zero through ordinary rest, up to the terminal story boundary.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), **356,864 bytes**.
SHA256: `12ac0a0370197147ea426db18957e0dd72efb07467c494065b1e3c25c078f032`.
Menu45,840/61,440; journey61,372/61,440 (**68 free**);
raft61,066/61,440 (**374 free**). Static SRAM2,560/2,816/3,072.
Every asset/program remains in the padded UZE; the170,434-byte asset prefix is
unchanged. No new flash boundary, runtime file, timing coefficient or delay is
introduced. Raft presentation timing stays at the accepted best effort.

Build preflight and all three linked HGR dispatch checks pass. Existing8992 FAC
primitives,4096 chain operations and2057 numeric-text cases pass. The fresh actual continuous TAS-route run reaches Oregon on July9 with five
survivors,524 food,$853.20 and1798 points, with no later party/RNG injections
and12 landmark/music/mixed-input checks. Party/audio/arrival and three resident
hunts pass with zero hunt programming/SPM hits. Hash-bound evidence and source
are in tests/build/parity-survival87/ and [Pass87 notes](PASS87_SURVIVAL.txt).

These are early-trail winter/rest cases. Snowbound mountain travel, broader
rare/input histories, other parsed-literal expressions, original seed-clock/
hunting real-time behavior, presentation and physical Uzebox/Uzenet remain open.
See docs/DAILY_SIMULATION.md. **Full1:1 gameplay remains unproven.**

# Previous release — Pass 86

Four complete alternate original river branches now match production C and the
actual resident AVR menus: Kansas ford losses, a six-day ferry, Green ford with
four drownings, and a failed Green float after nine camp days with one drowning.
Inventory/cash, dates, five-byte simulation values, weather/RNG, names, conditions,
durations and cached factors match, including post-crossing compaction. All 678
animation RNG draws match across 317 strokes; all nine camp-menu states match.

Original captures boot the unmodified, hash-verified game/core and retain the TAS
prefix before keyboard-only alternate choices. Port runs use labeled initial
river checkpoints and no later state injections; these are complete crossing
checks rather than four new full port journeys. All four hit zero programming/
SPM guards and preserve FLASH/EEPROM in the resident journey executable.

No gameplay divergence was found, so production code and release bytes remain
identical to Pass85. Deploy only [default/OREGON85.UZE](default/OREGON85.UZE),
**356,864 bytes**; SHA256:
`4cac7a092b5be58cab4ae462ce931a6259bc7d3267086018ad3ffec5079bd624`.
Menu 45,972/61,440; journey 61,432/61,440 (**8 free**);
raft 61,194/61,440 (**246 free**). Static SRAM 2,560/2,816/3,072.
All runtime assets/programs remain in the padded UZE. Build preflight passes;
the new original fixtures need no firmware for routine checks.

See [Pass 86 evidence](PASS86_RIVER_BRANCHES.txt), docs/RIVER_GAMEPLAY.md and
hash-bound tests/build/parity-river86/. Ferry trouble, shallow/muddy/rough paths,
winter/starvation/medical death and broader forks still need complete original
coverage. Physical Uzebox/Uzenet testing and presentation differences remain.
Raft timing is left at the accepted best effort. **Full 1:1 gameplay is unproven.**

# Previous release — Pass 85

The arrival score page now shows occupation-scaled category points and rounds
half oxen as the original END/WIN handoff does. Its rows now sum to the displayed
total; the previous total calculation was already correct. Shared production
arithmetic serves both the arrival page and terminal Top Ten processing.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), **356,864 bytes**.
SHA256: `4cac7a092b5be58cab4ae462ce931a6259bc7d3267086018ad3ffec5079bd624`.
Menu: 45,972/61,440; journey: 61,432/61,440 (**8 bytes free**);
raft: 61,194/61,440 (**246 bytes free**). Static SRAM: 2,560/2,816/3,072.
The complete asset payload and journey executable match Pass84. Menu/raft
executables change for scoring. All runtime assets/programs remain inside the
padded UZE; repeatable gameplay remains resident without new flash boundaries.

Unmodified original END/WIN instructions supply 1,313 scoring cases: the actual
TAS finish plus labeled health, population, half-ox, occupation, cash and inventory
boundaries. Production C matches all 10,504 category values, totals and source
rating thresholds without changing party/inventory/RNG. These numeric inputs
are not 1,313 complete reachable games. The prior page disagreed in 1,089 cases.
A fresh original TAS replay with score observation preserves all 124,755,968
recorded low-RAM bytes relative to the earlier replay.

Actual AVR checks read all eight numeric renderer calls for banker, carpenter
and farmer, verify their totals and sum, guard score display against programming/
SPM, and confirm the terminal menu persists matching scores/ratings after name
entry. Party/audio/arrival and three resident hunts also pass; hunts hit zero
programming/SPM guards. Build preflight, linked glyph/S24/audio and HGR checks pass.
See [Pass 85 evidence](PASS85_SCORE_RULES.txt) and tests/build/parity-score85/.

Current priority remains gameplay rules, RNG, inventory, losses, scoring and input
semantics. Raft presentation timing is left at the accepted best effort; no
fractional-field tuning or rendering redesign was made. The original WIN two-pass
score reveal, proportional layout and timing remain presentation exceptions.
Broader rare/hunting branches, arbitrary histories, A001 color/analog audio and
physical hardware remain unverified. **Full 1:1 gameplay is still unproven.**

# Previous release — Pass 84

Current priority: verify and close gameplay-rule, RNG, inventory, loss, scoring
and input-semantic gaps. The user accepts current raft presentation timing as
best effort; further fractional-field tuning or a rendering redesign for timing
is out of scope. Existing timing exceptions remain documented, and general
logical gameplay parity still needs verification. This preference update does
not change the released ROM.

Normal raft landings now show the original final river picture before the
arrival transition. Both normal and missed landings include source 900's live
sprite work, setup and pre-disk hold, retaining fractional timing from travel
or the final glide. Repeatable gameplay remains resident.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), **356,864 bytes**.
SHA256: `44d04639b44c8810eefb4e37278a72d6fdd6db056f08d4520af205a2c9e39d5f`.
Menu: 45,632/61,440; journey: 61,432/61,440 (**8 bytes free**);
raft: 61,400/61,440 (**40 bytes free**). Static SRAM: 2,560/2,816/3,072.
All assets/programs remain inside the padded UZE. Menu, journey and asset bytes
match Pass83. No repeatable action gains a flash boundary.

A fresh controller-only original replay lands at 206. It matches the previous
stationary input prefix across 142,114,816 low-RAM bytes before the added DOWN
input. Two independent original paths plus nine labeled source boundaries
match 11 native framebuffers, complete DPB state and numeric graphics cycles.
The normal final picture restores 104 previously skipped HGR bytes. Actual AVR
normal/missed paths match both final images and preserve party/RNG/FLASH/EEPROM;
the picture/gate checkpoints are within 1.119 original fields.

To fit the change, 199 existing clock weights are stored losslessly in signed 24-bit
flash values. A 16-byte,17-clock AVR reader preserves their 32-bit arithmetic.
All 199 linked coefficients and 8800 reader cases pass; no model is refitted.
See [Pass 84 evidence](PASS84_RAFT_LANDING.txt) for source and regression reports.

Regression checks pass all 171 glide frames, 340 dialog images and 360 guarded
drawing batches, plus early input, queued steering, party/audio and three
resident hunts. Hunts trigger zero programming/SPM hits.

Authenticity exceptions: verified operation endpoints remain bounded tests;
partial-stage/scanline drawing, arbitrary heap/input histories, 33000 disk/read
work, WIN startup/arrival/score clocks, A001 color, analog audio, rare/hunting
branches and physical hardware remain open. **Full 1:1 gameplay is unproven.**

# Previous release — Pass 83

The final raft glide now budgets its first picture, actual sprite work, BASIC
loop pauses and the final gate separately. It retains fractional timing through
missed-landing restoration, including quiet losses. Fresh-party timing also
preserves the source's H1-array allocation state.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), **356,864 bytes**.
SHA256: `087b066bac97b4f83e4acf6957a508189c7290e4223e9ced284a004f511b7140`.
Menu: 45,632/61,440; journey: 61,432/61,440 (**8 bytes free**);
raft: 61,430/61,440 (**10 bytes free**). Static SRAM: 2,560/2,816/3,072.
Menu, embedded journey and all asset bytes match Pass82. Shared dialog strings
make space. The verified assembly glyph writer remains in use; all runtime
assets/programs remain inside the padded UZE, and repeatable play stays resident.

One unmodified original glide and 378 labeled boundary sequences cover all 18
positions, nine prior sprite histories, and independent H1/T$ arrays. Production
C matches 3,593 graphics cycle counts, DPB endpoints and HGR frames. Calibrated
BASIC timing accumulates at most 0.048 original fields of error on these cases.
The actual AVR matches 171 glide pictures, with picture/final-gate errors below
0.960/0.520 fields and no party, RNG, FLASH or EEPROM changes during the glide.
Details and final regression reports: [Pass 83 evidence](PASS83_RAFT_GLIDE.txt).

Regression checks also match 340 dialog images, guard 360 drawing batches
against active-HGR SPI use, and pass early-input, queued steering, party/audio
and three resident hunts. Hunt programming/SPM hits remain zero.

Authenticity exceptions: operation endpoints are verified; per-scanline pixels,
arbitrary heap/GC histories, normal 900 and loading/arrival/score clocks, A001
color, analog audio, broader rare/hunting branches and physical hardware remain
open. **Full 1:1 gameplay is still not established.**

# Previous release — Pass 82

Missed landings now spend the original loss-roll time, reveal the loss dialog
in measured stages, reject early acknowledgments and wait through restoration
before the final glide. Quiet losses retain their preparation delay and skip
the popup. The original collision audio and population rules stay intact.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), **356,864 bytes**.
SHA256: `d4f6dde2ceb9c266e012dc172e268d190c489a4c2238da3b224cbf0cded64fed`.
Menu: 45,632/61,440; journey: 61,432/61,440 (**8 bytes free**);
raft: 61,222/61,440 (**218 bytes free**). Static SRAM: 2,560/2,816/3,072.
Menu, journey and all asset bytes match Pass81. The padded UZE contains the
complete appended payload; repeatable gameplay and trades remain resident.

A new original-instruction fixture checks one unmodified missed landing plus
2,048 labeled inventory/RNG/history mutations. Production C matches all loss
and RNG outcomes, including 214 quiet cases, and 1,313 intermediate images.
Input-ready timing residuals stay below 0.163 original fields on tested GUI
cases. Lossless graphics-word compression, shared item labels and narrower
unchanged coefficients make space. The verified AVR glyph assembly remains
the drawing hot path. See [Pass82 evidence](PASS82_RAFT_MISSED.txt).

Guarded production AVR matches all 340 original stage images through the fatal
dialog and missed landing, with zero SPI/HGR overlaps across 360 batches.
Early keyboard/joypad input expires; missed-landing restoration finishes within
0.597 original fields. Audio, party handoff and three resident hunts pass;
repeatable hunts trigger zero flash/SPM hits. Input probes retain 453 stack bytes.

Authenticity exceptions: source clocks remain calibrated; source scanlines and
partial glyphs within native batches, arbitrary heap GC, broader terminal
clocks, A001 display color, hunting/rare branches and physical hardware remain
open. **Full 1:1 gameplay is still not established.**

# Previous release — Pass 81

Raft collision dialogs now reveal their clearing, frame edges and buffered text
lines in the original order, with a live work model for each drawing stage.
Updates run in guarded vertical-blank batches while the scene remains visible.
The separately validated SPACE-ready clock still discards early acknowledgments.
Missed-landings retain their previous final-image path and are not retimed here.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), **356,864 bytes**.
SHA256: `bd63aa3da0d4b1a65b7199724088c3797d1c19be2a68f1a91821eb929e8ca8e9`.
Programs: menu 45,632/61,440; journey 61,432/61,440 (**8 bytes free**);
raft 61,276/61,440 (**164 bytes free**). Static SRAM remains
2,560/2,816/3,072 bytes. Menu, journey and the asset prefix match Pass80.
All runtime assets/programs remain inside the padded UZE dependency, and no
repeatable action gains a flash-loading boundary.

The new bank-0 glyph merge uses AVR assembly. Linked instruction checks cover
14,912 shift/width/bitmap/row combinations, preserve call-saved registers and
verify at least 19 clocks between SPI bytes. Eliminating repeated per-character
division and zero-ink space work further reduces drawing cost. A sparse lookup
table is compacted losslessly to keep the program below 60 KiB.

The original unmodified emulator independently matches 316 intermediate
checkpoints. Production C matches the intermediate framebuffer sequence across
14 original dialogs and 4,096 labeled source boundaries. There are 97,366
predicted stages, with maximum timing-model residual below 0.089 original
fields; final footer readiness retains its prior clock. Details and actual AVR
measurements: [Pass81 evidence](PASS81_RAFT_PROGRESS.txt).

The production AVR matches all 316 source checkpoints through 13 drift
collisions (including the fatal dialog) and the stationary collision, without
later state/RNG injections. Maximum stage error is 1.173 original fields;
SPACE-ready errors stay below one field. All 334 drawing batches pass the active
HGR SPI guard; the maximum is 61,284 AVR clocks against the 72,800-clock
reservation. Early input, queued steering, audio/mutes, arrival, missed-landing
branches and three resident hunts pass. Hunts trigger zero flash/SPM hits.
Input probes observe 346 bytes of untouched stack margin.

Authenticity exceptions: the updates reproduce source operation checkpoints,
not each original scanline or partial glyph between checkpoints. The stage
clock remains calibrated. Arbitrary heap GC, terminal clocks, the A001 display
color exception, broader hunting/rare branches and physical hardware remain
open. **Full 1:1 gameplay is still not established.**

# Previous release — Pass 80

Raft loss dialogs now use the original variable-height frame, proportional
MECC font, word wrapping, loss-list indentation and centered SPACE footer.
The renderer also reproduces the original vertical cursor wrap and glyph
bounding-box overwrites when a long loss entry fills the text window.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), **353,792 bytes**.
SHA256: `b13d3f27b6e9c61da0b69efd1728d15418e030ed041fcc338817cc642b6876d8`.
Programs: menu 45,632/61,440; journey 61,432/61,440 (**8 bytes free**);
raft 57,880/61,440 (**3,560 bytes free**). Static SRAM remains
2,560/2,816/3,072 bytes. Menu, embedded journey and the asset prefix match
Pass79 exactly. Repeatable gameplay and trades retain their existing resident
execution and flash-write boundaries; all runtime data remains inside the UZE.

Production C matches all 31,572,480 framebuffer bytes across 14 independently
captured collision dialogs, one original missed-landing dialog, and 4,096
labeled source text boundaries. This includes the surrounding scene and phase
bits. All 96 original font descriptors agree with the stored glyph bounds used
by the renderer. Continuous AVR drift (219 ticks) and stationary (225 ticks)
runs match 14 complete dialog framebuffers, including the missed landing,
without later state/RNG injections. Collision input-ready errors remain below
one original field, with zero overruns and 497 bytes of measured stack margin.
Early acknowledgments, post-acknowledgment steering, audio/mutes, arrival, party
transfer and three resident hunts pass; the hunts trigger zero flash/SPM hits.
Native preflight and linked HGR/IRQ checks pass. See [Pass80 evidence](PASS80_RAFT_DIALOG_PIXELS.txt).

Authenticity exceptions: final dialog framebuffers match these bounded source
cases; progressive drawing and per-field pixel equivalence remain unproven.
The existing clock is calibrated, and arbitrary heap GC, terminal clocks,
broader hunting/rare branches, analog audio and physical hardware remain open.
**Full 1:1 gameplay is still not established.**

# Previous release — Pass 79

Raft collisions now retain the original delay between the sound player returning
and the first accepted SPACE input. Previously, the port skipped 42–64 original
video fields of window/footer construction. A live text/glyph/variable-count
model supplies that budget; early keyboard/joypad acknowledgments are discarded.
It uses no movie/tick lookup and consumes no game random numbers.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), **352,768 bytes**.
SHA256: `3f9734bfebc37d95c2519da266771f06723e923777beba619f427112a9157864`.
Programs: menu 45,632/61,440; journey 61,432/61,440 (**8 bytes free**);
raft 56,910/61,440 (**4,530 bytes free**). Static SRAM remains
2,560/2,816/3,072 bytes. Menu/journey executables and asset prefix match Pass78.
The dependency still contains all assets and both embedded programs. Repeatable
play and trading retain their resident execution and flash-write boundaries.

Fourteen unmodified original-emulator boundaries match the full instruction
oracle in cycles, active RAM and language-card RAM. Production C estimates are
within 0.044 original video fields across these originals and 4,096 varied text
boundaries, including 1,041 held-out cases. Production AVR drift (219 ticks) and stationary (225 ticks)
runs reach 13 surviving input gates within one field, without later state/RNG
injections, timing overruns or stack exhaustion (388 bytes untouched).
Early simultaneous keyboard SPACE/joypad START are discarded; a fresh press
continues normally and later steering remains latched. Native preflight and
linked HGR/IRQ timing checks pass. Party transfer, audio/mutes, arrival and
three resident hunts also pass with zero ordinary-play flash/SPM hits. Details: [Pass79 evidence](PASS79_RAFT_DIALOG.txt).

**Gameplay is still not certified 1:1.** The added clock is calibrated; native
window drawing is immediate and its geometry remains adapted. Arbitrary heap
GC, progressive input/pixels, terminal clocks, broader hunting/rare branches,
analog audio and physical hardware remain open.

# Previous release — Pass 78

Fixed a completed-exchange replay gap: after active journal markers were cleared,
a stale OPEN message could allow the same transaction to be confirmed again.
The client now checks retained CRC-valid applied records before preparing any
new confirmation. Previously applied IDs and older IDs are rejected across
ordinary play and cold startup, without more EEPROM writes. A review also closes
when the server reports a terminal decision. Existing active-journal recovery
continues to resolve its own transaction normally.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), **349,696 bytes**.
SHA256: `eec5e79c35ea2944011d227706dc138b1a84c574518fd68c551c3d47af6bae85`.
Programs: menu 45,632/61,440; journey 61,432/61,440 (**8 bytes free**);
raft 53,792/61,440. Static SRAM and the appended asset layout are unchanged.
The persistent server database and its monotonic transaction IDs remain required.

The new paired-player test injects stale OPEN and COMMIT messages after a
completed trade, repeats the replay after a cold start, and completes a second
legitimate transaction. Old replays change neither inventory nor EEPROM; the
new trade succeeds with conserved totals and zero flash/SPM hits. Native checks
also cover unsigned 32-bit ID boundaries and ID-exhaustion rollback on the server,
11 capacity boundaries (including fractional oxen), interrupted writes, and
four rejected completed/older transaction IDs.

The ordinary disconnect/restart tests, linked renderer/IRQ timing checks and
continuous original-route comparison pass on this release (July 9 arrival,
1,798 points, no later injections, and 12 landmark checks). Full 1:1 parity
and physical Uzenet hardware behavior remain outside these checks.

## Previous release — Pass 77

Online trading is now wired into the resident Travelers screen, network protocol,
and startup recovery. Both players review and confirm immutable quantities; one
confirmation changes no inventory. A confirmed exchange keeps the party locked
until the server's durable decision and receipt are recovered. Back requests
cancellation and cannot roll back an already committed transaction.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), **349,696 bytes**.
SHA256: `deaea9d202436eb09443fbc9ac2d5e354729d41f4222163c69ff9de4f8e14d73`.
The updated sidecar requires a persistent `--trade-db` SQLite path; no production
server deployment was performed. See [controls and setup](docs/UZENET.md).

Programs: menu 45,540/61,440; journey 61,342/61,440 (**98 bytes free**);
raft 53,792/61,440. Static SRAM remains 2,560/2,816/3,072 bytes. The dependency
contains 170,434 asset bytes and both embedded programs. Resident data loads in
122 startup fields (two more than Pass 76), within its 64-KiB bank.

Five paired-ROM TLS tests pass: cancellation after one confirmation/disconnect,
lost committed replies, cold recovery before application, cold recovery after
application with a lost receipt, and cancellation racing with commitment. They
verify conserved item totals and zero ordinary-trade bootloader/SPM hits. Native
C journal tests cover 189 interrupted preparation writes, 189 interrupted commit
writes, six clearing boundaries, duplicate replies and inventory capacity limits.
The journal uses EEPROM slots 0x0200/0x0300, separate from the kernel header,
graves, scores, preferences and chapter handoff; no SD data files are required.

ROM space comes from nested/shared HGR tails and dependency-resident text/route
lookups. All 262,144 linked HGR paths retain their pixels, SPI phases and 28-clock
cost. All 3,456 linked UART/audio cases retain the 144/143-clock ABI. Journey
compilation disables IPA SRA and loop-invariant motion to reduce code expansion.
Party transfer, raft/audio/mutes and three resident hunts also pass on this ROM,
including 80 paused fields and zero flash writes during repeatable actions.

The continuous original-route comparison also passes on this exact ROM: Oregon
arrival on July 9, 1,798 points, no later snapshot injections, and 12 landmark
picture/music/control checks. This remains a semantic comparison, not a full
frame-synchronous fidelity certification.

Real-hardware Uzenet behavior and earlier 1:1 parity gaps remain unverified.

## Previous release — Pass 76

Optional Uzenet presence and nearby traveler conversations are implemented.
Title item 4 opens Options; Select or O opens it on the trail. Uzenet defaults
to on and its toggle persists. The game uses only an existing saved connection;
it continues offline without waiting, setup prompts or module reset commands.
Players meet by trail location regardless of their in-game dates. Conversations
currently use four preset phrases. Online trading remains unimplemented; both
players must confirm the exact exchange when it is added.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), 348,672 bytes.
SHA256: `ed9ecb7a27d2e771bb286e172cf61b15717f7828515acabdf9286d74a1452aaa`.
The Oregon sidecar is implemented and tested locally but has not been deployed
to production. See [Uzenet setup and protocol](docs/UZENET.md).

Program budgets: menu 43,568/61,440; journey 60,020/61,440 (1,420 free);
raft 55,116/61,440. Static SRAM: 2,560 / 2,816 / 3,072 bytes. The single
appended dependency contains 169,410 asset bytes and both embedded programs.
The resident asset preload is 61,440 bytes, 120 sectors.

HGR codelet prefixes now share four-pixel suffixes, saving 3,776 bytes while
preserving every DAC pixel, SPI phase and 28-clock dispatch path. All 262,144
linked byte-pair/terminal paths pass. UART receive uses the old 54-clock audio
delay slot, with no new interrupt or SYNC changes; all 3,456 linked UART/audio
paths pass at the original 144/143-clock ABI.

Two actual AVR ROMs met through emulated saved ESP TLS and real local Room and
Identity services, exchanged a phrase, and restored their original trail menus.
Party/RNG, flash and EEPROM stayed unchanged during conversations. The explicit
off preference changed only its three reserved EEPROM bytes and survived a new
boot. Native tests cover absent modules, disabled networking, malformed frames,
branch/distance/date rules, expiration and restricted message delivery. A
separate TLS test verifies restarting the client on an already identified socket.
Party transfer, raft/audio/mutes and three resident hunts also pass on this ROM,
including 80 paused fields and zero bootloader/SPM hits.

The completed continuous original-route comparison on this exact ROM also
reaches Oregon on July 9 with 1,798 points and no later snapshot injections.

This does not certify 1:1 gameplay or real-hardware networking. The existing
raft dialog-construction timing investigation remains open and is not linked
into this release. Earlier parity limitations below still apply.

## Previous gameplay milestone — Pass 75

Raft collision loss calculations now use a live work delay, and the four audio
sweeps include original player gaps. Ordinary loss rolling matches native
inventory/RNG on 3,072 new source boundary cases and 14 original paths. Timing
is calibrated: maximum original-path rolling error is 0.086 fields.

The collision player now contains84 tones and 84 rest events,8,323 samples,
including all original body gaps. Its leading BASIC setup is counted from
live dictionary/array state. Source waveform/analog behavior and the subsequent
dialog drawing delay remain open. The larger audio queue shares temporary
graphics scratch; persistent sprite history is preserved and all source graphics
clock/metadata checks pass. Static raft SRAM stays 2,816 bytes.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE), 351,744 bytes.
Menu 44,780 / journey 61,272 / raft 57,412 flash bytes; journey has 168 bytes free,
raft 4,028. Repeatable gameplay remains resident. Current evidence and remaining
work are in docs/PARITY_WORK_IN_PROGRESS.md.

**Gameplay is not yet1:1.** BASIC/heap, GUI/terminal timing, source input/drawing
phases, hunting/travel cadence, broader branches and hardware remain open.

--- Historical milestones ---

## Current milestone: pass 67 — continuous observed TAS route through Oregon

The native simulation and actual emulator now continue the same party from the
original departure checkpoint through Oregon: **July 9, 1848, five survivors,
524 food, $853.20, RNG `8025aadc99`, 1,798 points**. No later party/RNG snapshot
is injected. Startup/store behavior is checked separately through real inputs.
This establishes the observed route's semantic checkpoints, rather than timed
movie-input playback or general game equivalence.

New coverage passes the Green River shortcut/float, Fort Hall, Soda Springs,
Snake River's two-clothing guide/float, Fort Boise, Blue Mountains shortcut,
The Dalles, real Barlow transfer and final travel/scoring. All checkpoint
inventory, names, dates, cash, RNG and condition/duration values match. Health
and water retain Q8 rounding; final health error is 0.00380. Twelve landmark
pictures pass original-art, music and mixed keyboard/joypad checks.

Programming/SPM guards protect the continuous journey through The Dalles with
zero hits and unchanged 65,536 FLASH / 2,048 EEPROM bytes. All four crossings,
trade, menus and event rest days stay resident. Existing resident hunting and
Back/Escape reports cover the identical binary. Only infrequent Barlow/ending
transitions load programs.

No production code or ABI changes were necessary. Build/preflight pass, and the
release is byte-identical to Pass 66. Deploy only
[default/OREGON85.UZE](default/OREGON85.UZE) (**325,632 bytes**), with every asset
and program appended using packrom `dependency=`. Journey/hunting uses
**60,778 / 61,440 flash bytes**, leaving **662**; static SRAM is 1,510 bytes.
Menu flash/SRAM: 43,852/1,188; endgame/raft: 36,882/1,113. Party version 4 is
123 bytes, with v1/v2/v3 migration unchanged. SHA-256:
`57ebaf72f7634343541e8afab221fa16ec9093cde362ef4cdf4a7cb0e0da9b6e`.

See `docs/TAS_CONTINUOUS_ROUTE.md`, `docs/TAS_ACCURACY.md` and
`tests/results/pass67_release.json`. Pass 66 evidence is archived under
`tests/results/pass66/`. Unobserved branches, exact FP edges, renderer/audio/
minigame/timing differences and physical hardware remain open.

## Previous milestone: pass 66 — seasonal events and continuous TAS through South Pass

The original freezes RE(11), the seasonal fruit probability, when a leg begins
(OREGON TRAIL line 3060). The port now preserves that starting month rather
than recalculating each day. This removes a false 20-food award on May 3 while
traveling the leg begun April 29.

One continuous party from Independence now matches the original TAS through
Independence Rock (May 9 / 1,419 food / RNG `803e3495c7`) and South Pass
(May 14 / 1,344 food / RNG `7d137d5d5d`). Repair/rest, dysentery, measles and
clothing theft are included. Inventory, conditions/durations and random state
match; health/water retain Q8 rounding. Five landmark pictures are checked
against original art, with music and mixed keyboard/joypad controls.

Party version 4 is 123 bytes and appends the leg-entry month. Versions 1, 2 and
3 migrate while retaining all available prefix fields; missing entry month
uses the saved calendar month because old checkpoints cannot reconstruct it.
Actual Barlow transfers preserve all 123 bytes, including a leg-entry month
that differs from the calendar month.

Hunting, rest, trade, information and menu/back actions remain resident. Three
consecutive playable hunts pass programming-entry/SPM guards with zero hits,
unchanged 65,536 FLASH bytes / 2,048 EEPROM bytes and exact restore backgrounds.
They also preserve the leg-entry month. Legacy migration, menu/back, rest,
Barlow/raft timing/audio/landing/mute and original-state scoring pass. Full
journey equivalence and physical hardware remain unverified.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE) (**325,632 bytes**).
All assets/programs use packrom `dependency=`; no loose runtime files are
required. Flash/static SRAM: menu **43,852/1,188**, journey with hunting
**60,778/1,510** (**662 flash bytes free**), endgame/raft **36,882/1,113**.
Resident cache: 55,808 bytes / 109 sectors. SHA-256:
`57ebaf72f7634343541e8afab221fa16ec9093cde362ef4cdf4a7cb0e0da9b6e`.

See `docs/JOURNEY_EVENTS.md`, `docs/TAS_ACCURACY.md`, `docs/RESIDENT_HUNTING.md`
and current JSON reports in `tests/results/`. Previous Pass 65 reports are
archived under `tests/results/pass65/`. Capacity changes must keep repeatable
actions resident and use appended data or infrequent chapter boundaries.

## Previous milestone: pass 65 — resident hunting and infrequent flash boundaries

Hunting now runs **inside the journey ROM**, with no programming request,
EEPROM handoff or program reload. Instructions, playable field, results and the
rest day stay local. Ordinary Back/Escape in the main trail menu also stays
resident. Stage 1 is now endgame/raft only; program loads are reserved for
startup, infrequent endgame/terminal transitions and invalid-startup recovery.
The packaging and flash-boundary policy is recorded in `AGENTS.md`.

Three consecutive playable hunts pass programming-entry/SPM breakpoints with
**zero hits**, unchanged **65,536 FLASH bytes / 2,048 EEPROM bytes**, and exact
7,680-byte packaged restore backgrounds. Aborts use both joypad and keyboard.
Rest-day food/calendar/conditions and ammunition/name/distance preservation pass.
Back/Escape likewise passes a programming guard and unchanged-memory checks.

Resident testing exposed an existing hunting stream bug: source exhaustion was
checked before the final buffered bytes were consumed, truncating the field and
allowing an immediate result-screen abort. The reader is fixed. A native test
executes the production reader/decoder against chunk boundaries and the actual
7,680-byte field plus restore copy. Event/help text now lives in the appended
resident blob to fit hunting within 60 KiB. There is no hunting cooldown.

AVR build, all preflight/native checks and actual emulator regressions pass,
including the continuous Fort Laramie TAS route, landmark art/music/mixed input,
legacy migration, rare party transfers, Barlow, raft landing/six-field timing,
collision/arrival audio and mute. The original accuracy exceptions remain;
full-journey equivalence and physical hardware are not claimed. Timing assembly
is unchanged. The party ABI remains version 3 / 122 bytes.

Deploy only [default/OREGON85.UZE](default/OREGON85.UZE) (**325,120 bytes**).
All assets and embedded journey/endgame programs use packrom `dependency=`;
no loose runtime files are required. Flash/static SRAM: menu **43,798/1,188**,
journey with hunting **60,716/1,510** (**724 flash bytes free**), endgame/raft
**36,860/1,111**. Resident cache: 55,808 bytes / 109 sectors. SHA-256:
`59fee88de2ba6f44cfc7cf57a5cfaef9913ebf2c310e9b7a8e48c0dd4401dbf4`.

See `docs/RESIDENT_HUNTING.md` and current JSON under `tests/results/`.
Pass 64 reports are archived under `tests/results/pass64/`. Further capacity
work must use data extraction or genuinely infrequent chapter boundaries;
repeatable gameplay must not reflash. Later route/event/numeric/renderer/audio/
minigame/hardware exceptions retain the existing backlog.

The sections below retain the earlier implementation history.

The project now contains a first hardware-oriented **280x192 custom Uzebox video mode** driven directly from the original Oregon Trail Apple II graphics, plus a game-specific custom audio/timing shell so the stock Uzebox sound engine is no longer a dependency.

## Asset pipeline completed

- The user's original Side 1 and Side 2 `.dsk` images are retained under `reference/disks/` for development/reference.
- DOS 3.3 extraction is deterministic.
- The MECC `.PCK` decompressor has been reverse engineered.
- `L0.PCK` through `L17.PCK`, `M0.PCK`, `TS.PCK`, and `RIVER.PCK` all decode to exactly 7,680 HGR bytes.
- All decoded full-screen assets are generated row-major as 192 x 40 bytes under `data/generated/landmarks/`.
- Real scene host previews are verified and recognizable.

## 280x192 video mode

`videoModeApple2/` contains:

- `videoMode.def.h` for `VIDEO_MODE=0` custom-mode integration;
- `videoModeCore.s`, a Mode-9-style frame shell plus SPI-RAM scanline renderer;
- `videoMode.c/.h` kernel callbacks and framebuffer-address API;
- generated codelet banks in a separate `a2hgr_codelets.o` object.

Current renderer target:

```text
280 x 192
4 AVR clocks/pixel
40 source bytes/scanline
1,120 active-video clocks/line
1,510-clock renderer / 1,820-clock HSYNC-to-HSYNC envelope
```

Every HGR byte selects one of two parity banks of generated executable codelets:

```text
2 x 256 codelets x 22 words = 22,528 bytes flash
```

Each codelet emits seven pixels at cycles `0,4,8,12,16,20,24`, receives the next SPI-RAM byte, launches another transfer, calculates the next 22-word codelet address, and indirect-jumps to it at cycle 28.

## SPI timing

The renderer uses one sequential SPI-RAM READ transaction per scanline. The source-level schedule provides:

- 17 clocks for the tight startup transfer before its `SPDR` read;
- 27 clocks for steady-state transfers;
- enough completion time before final SPI-RAM deselect;
- 16 clocks required for one byte at the expected `F_CPU/2` SPI rate.

The framebuffer allocation is 7,682 bytes: 7,680 visible bytes plus two safe speculative lookahead bytes.

## Custom Oregon audio core

Pass 5 exposed an unnecessary dependency on the stock Uzebox mixer ABI. Pass 6 removes it.

The Makefile now selects the kernel's **INLINE timing configuration** (`SOUND_MIXER=1`, channel 5 disabled) but does **not** compile/link `uzeboxSoundEngine.c` or `uzeboxSoundEngineCore.s`.

Instead, `audio/oregonAudioCore.s` supplies:

- `update_sound`;
- `process_music`;
- `sound_enabled`;
- a 28-byte kernel-visible `mixer` footprint;
- `tr4_params`, `tr4_barrel_lo`, and `tr4_barrel_hi` boot-compatibility fields;
- `InitSoundPort`, `EnableSoundEngine`, and `DisableSoundEngine` helpers.

The timing shell originally output silence. It now uses 24 clocks from the already-reserved HSYNC delay budget for a single 16-bit phase accumulator that reproduces the original MECC `MS*.BIN` monophonic Apple-II speaker tunes. The stock MIDI/patch/mixer code and VSYNC ring buffer remain absent.

Source-level audio timing verification currently proves:

```text
pre/post-EQ SYNC rise : 68 clocks from CBI
HSYNC SYNC rise       : 136 clocks from CBI
HSYNC update_sound    : 144 clocks including RET
EQ update_sound       : 143 clocks; COMPB restores SYNC
```

The landmark/departure music path now needs only one tonal voice because the recovered original player is strictly monophonic. Additional noise/SFX work can still use the remaining reserved timing budget later, but must preserve the 144-cycle HSYNC ABI.

## Source-level verification

`tools/project_preflight.py` now runs:

- `tools/verify_a2hgr_timing.py`
- `tools/verify_oregon_audio_timing.py`
- `tools/verify_mecc_music.py`

and additionally verifies the original disk images, all 21 generated 7,680-byte screens, the embedded L0 test asset, the 7,682-byte render span, and all 512 codelets.

Current host preflight passes:

```text
512/512 semantic codelet mappings
22 words / 44 bytes per codelet
1,120 active-video cycles
1,510 renderer cycles; 1,820 HSYNC-to-HSYNC cycles
28-byte custom mixer state
144-cycle HSYNC audio ABI
```

This remains source-level validation. The local environment does not contain `avr-gcc`/`avr-objdump`; the user's normal Uzebox tree is the authoritative build/disassembly test.

## First ROM test scaffold

`OregonTrail85.c` remains deliberately small:

1. rendering stays disabled during boot;
2. SD interface is initialized first;
3. SPI RAM is initialized/detected;
4. the real decoded `L0.hgr` is copied from flash to SPI RAM;
5. first/last framebuffer bytes are verified;
6. 192 render lines are enabled;
7. the program holds the static scene.

The test embeds L0 in flash only to remove filesystem/resource-loading variables from this first timing test. The final game will load scenes from SD.

See `docs/HARDWARE_TEST_PASS6.md` for the current build/test procedure.

## Artifact-color accuracy

The renderer intentionally uses the fast HGR rule set for the first timing pass. It does not yet use the neighboring source byte when deciding whether bit 6/bit 0 across a byte boundary should become white.

Across real L0-L17 scenes, the fast renderer differs from exact host HGR adjacency on roughly **0.55% to 2.76%** of pixels (`L0`: about **1.11%**). Boundary correction can be considered after timing is stable.

## Pass 16: exact disk-derived boot title

The hand-reconstructed MECC splash has been removed. The original track-0 boot
code at `$0A38` loads 11 pages through `$0B97` into `$7400-$7EFF` and calls
`$7400`. That hidden module contains the actual HGR title decompressor and a
packed 7680-byte title page at `$7623`. `tools/extract_mecc_boot_title.py` now
reconstructs that module from original Disk 1, decodes the exact title,
transposes only its storage order for sequential Uzebox scanlines, and emits a
2318-byte runtime repack. The resulting HGR page SHA-256 is
`d3b7bedde30922db0abda5504869382e4178b4219c2178a5df27309ac08cb020`.
No title text, MECC logo, footer, or color bars are drawn procedurally anymore.
See `docs/MECC_BOOT_TITLE.md`.

## Still unresolved

- Pass 56 supersedes the earlier `ORSPRITE.IMA` blocker: all six nonzero records are raw row-major images/masks. See `docs/RAFT_STAGE.md`.
- Some `.IMA` slots use other record formats.
- The resident machine-language `HUNT` wrapper and the complete `$D000-$FFFF` language-card hunting image are recovered. `$E003` is `JMP $E098`; exact hunter/animal sprite banks, six-class tables, controls, slot count and scoring are now generated from the recovered runtime image. See `docs/MECC_HUNT_ENGINE.md`; scenery/RNG/projectile/collision/cadence remain partial under A027.
- The current scanline core has no sprite/overlay compositor yet.
- The custom audio core is currently silence-only.

## Next steps

1. Build pass 6 with the user's AVR toolchain; resolve any remaining custom-core link/assembly issues.
2. Inspect `OregonTrail85.lss` and verify generated codelet placement/instruction timing.
3. Display L0 on CUzeBox/hardware and tune only centering/timing if necessary.
4. Once the static picture is stable, replace the custom audio delay slots with the tiny 2-tone + noise mixer without changing the 144-cycle ABI.
5. Load scenes from SD instead of flash while keeping SD traffic outside rendering.
6. Close the remaining recovered-HUNT gaps: `$D430` scenery placement, Apple RNG, projectile/collision machinery, cadence and gunshot sound.
7. Trace the true `ORSPRITE.IMA` consumer and determine whether any remaining hunting/instruction art depends on it.
8. Continue replacing compatibility approximations with source/runtime-derived native behavior.

## Pass 7
- Pass 6 successfully linked at 32376 bytes program and 56 bytes SRAM on the user's AVR toolchain.
- The cycle-critical renderer is unchanged from pass 6.
- Hardware test scene is now selectable at build time: L0..L17, M0, TS, or RIVER.
- The flash-to-SPI transfer is now verified exhaustively across all 7680 visible bytes before rendering is enabled, still using only a 40-byte scratch row.
- Runtime SD scene loading remains deliberately deferred until static renderer stability is proven.


## Pass 8 / Pass 9 timing calibration

Pass 8 corrected the ordinary manual scanline period from the earlier short
value to the full 1820 CPU clocks. The resulting CUzeBox capture showed the
192 normal lines stable, with only the two frame-boundary manual HSYNC markers
remaining slightly offset in opposite directions.

Pass 9 therefore separates boundary calibration from normal-line timing:

- `ENTRY_TRIM` advances the initial alignment/wasted-line CBI, then pays the
  same clocks back immediately after that pulse so visible pixels and the next
  ordinary CBI do not move;
- `FINAL_DELAY` delays only the terminal CBI after the final rendered line.

Defaults are `ENTRY_TRIM=8` and `FINAL_DELAY=8`, both adjustable on the make
command line in 1-clock units (2-clock tuning steps recommended). Ordinary
rendered lines remain 1820 clocks and the renderer remains 1510 clocks.

## Pass 10: mixed HGR + 40-column text mode

The travel/status UI no longer needs to be represented as a full-screen HGR
bitmap. The original BASIC explicitly snaps horizontal coordinates to multiples
of seven (`FN X(Z)=INT(Z/7)*7`), confirming that a 40-column grid is naturally
**40 x 7 = 280 pixels**. The Uzebox mixed mode therefore uses 7x8 1bpp glyphs,
not 8 pixels horizontally.

Pass 10 adds a one-way per-frame mode split:

```text
scanline 0 .. split-1 : existing 280-pixel HGR/SPI renderer
scanline split .. 191 : 40-column 7x8 1bpp text renderer
```

The split may occur on any scanline. The default bring-up screen uses line 60,
matching the lower status area immediately under the prairie/wagon graphics;
text row 0 begins exactly there, even though 60 is not divisible by eight.

Text-mode storage is deliberately simple and fast:

- 40 x 24 = 960 bytes of SRAM character cells;
- one byte/cell: 7-bit ASCII plus one alternate-style bit;
- 24 x 4 = 96 bytes of SRAM row palettes;
- each text row has two foreground/background pairs, allowing green fields,
  normal black-on-white text, and white-on-black inverse banners;
- 2,048-byte flash font table arranged as eight 256-byte scanline planes;
- 256 generated text codelets, 46 bytes each = 11,776 bytes flash.

The text renderer does **not use SPI RAM during active text scanlines**. Each
28-clock codelet outputs seven pixels while fetching the next character from
AVR SRAM and its current glyph row from flash. Pixel OUT instructions remain at
cycles 0,4,8,12,16,20,24, so text and HGR have the same 280-pixel width and the
same 1,510-clock line-renderer contract.

`tools/verify_a2text_timing.py` verifies all 256 text codelets, the 2,048-byte
font-plane layout, the 1,510-clock renderer, and the balanced 68-clock HGR->text,
text->text, and terminal tails.

The default pass-10 build uses an authentic `PRAIRIE.IMA` grass strip, mountain,
and wagon frame above a synthetic status-text test. `STATUS.hgr` is only a
bring-up composition; the bitmap elements themselves come directly from the
original disk. Full-HGR testing remains available with `MIXED=0`.

## Pass 11 — mixed-mode boundary refinement

The first mixed HGR/text CUzeBox capture showed the 8-clock pass-9 boundary
corrections overshooting: entry early and terminal late, while ordinary lines
remain stable. Defaults are now ENTRY_TRIM=4 and FINAL_DELAY=4. No steady-state
renderer timing changed.

## Pass 12 first-line HSYNC balance
Hardware testing showed that pass 11's ENTRY_TRIM correction was being paid back on the first rendered scanline, making that one CBI-to-CBI period 1820+ENTRY_TRIM clocks. Pass 12 removes that coupling. ENTRY_TRIM now affects only the wasted/alignment pulse; FIRST_DELAY is a separate diagnostic knob (default 0), and FINAL_DELAY now defaults to 0 based on the closest hardware test. Ordinary and first rendered scanlines are both 1820 clocks by default.

## Pass 13 - hunting sprite throughput test

A real dirty-rectangle hunting stress path is now present. It keeps a pristine
static HGR page plus a writable display HGR page in SPI RAM and restores/draws
several moving white sprites every frame. The default test uses six 28x19
pixel-granular animals at 60 Hz; 8 and 10 sprite builds are available to find
the hardware limit. The active scanline renderer is unchanged from pass 12.


## Pass 14: original boot/menu flow

The project now starts behaving like the game instead of a renderer test. The
default build boots through a reconstructed MECC loading screen and then builds
the 1985 Apple II main menu directly into the HGR SPI-RAM page.

The main-menu header and ornamental flourishes are decoded from the original
Side 1 `FIRST.IMA` file used by `MENU` (`IMAGE,2` and `IMAGE,3`). The Oregon
Top Ten header is also taken from `FIRST.IMA`. The MECC loading screen is
reconstructed at runtime from HGR primitives and scaled glyphs so another full
7,680-byte bitmap does not have to live in AVR flash.

Controller adaptation for the original keyboard menu is deliberately small:

- Up/Down changes the visible numeric answer at `What is your choice?`;
- A or Start accepts;
- B returns from submenus/pages;
- option 4 toggles the displayed sound on/off state.

Implemented paths from the original `MENU` BASIC source:

- main menu;
- `Learn about the trail` informational pages;
- Oregon Top Ten using the original `HISCORE.SEQ` values;
- occupation menu (banker/carpenter/farmer);
- `Find out the differences`;
- transition to the original wagon-leader name prompt.

The actual name-entry editor is intentionally the next milestone. This gives us
a clean place to decide how to map the Apple II keyboard text entry to an SNES
controller without changing the original game flow.

Full-screen menu rebuilds explicitly disable active HGR rendering for one field
before touching SPI RAM. This avoids an interrupting scanline renderer taking
over the shared SPI transaction when a menu rebuild takes longer than vertical
blank. Small one-character choice updates remain safe inside the blank interval.

Legacy renderer tests remain selectable with `STARTUP=0`; pass-13 hunting stress
is still available and the calibrated `ENTRY_TRIM=4 FIRST_DELAY=0 FINAL_DELAY=0`
timing is unchanged.

## Pass 15: exact MECC proportional HGR font

The temporary DejaVu-derived bring-up font is no longer used for the game UI.
The exact software font used by MECC's HGR text routines was recovered directly
from the user's original Side 1 disk image:

- raw DOS-disk offset: `$37EB`;
- runtime font header address: `$6BEB`;
- 96 descriptors for ASCII `$20-$7F`;
- descriptor fields are character advance, vertical top/flags, bitmap height,
  and a bitmap offset relative to the font header;
- `$` and `*` are the two flagged 8-pixel-wide glyphs; every other glyph uses
  one 7-bit bitmap byte per stored row;
- lowercase ascenders/descenders and proportional widths are preserved.

`tools/extract_mecc_font.py` now regenerates the runtime font tables from the
original disk on every build. It emits a compact proportional runtime table
(96 advances + 96x8 normalized bitmap rows) and also regenerates the old
2,048-byte fixed-cell text table from the same exact source for diagnostic
mixed-text builds.

The main menu now uses pixel-coordinate proportional rendering with the
original MENU geometry (`DFW/WIND` at x=32/y=63, `HSP=2`, `VSP=3`) rather than
40-column approximations. Character strings are composited directly into the
SPI-RAM HGR page while active rendering is disabled. One 40-byte framebuffer
row is used as scratch, so proportional rendering does not materially increase
SRAM pressure.

This also changes the architectural conclusion from the early mixed-text
bring-up: the original MECC interface is software-rendered HGR text, not Apple
hardware 40-column text. The cycle-matched 40-column renderer remains useful as
a diagnostic/optional mode, but normal Oregon Trail menus/status UI should use
the recovered MECC proportional HGR font for fidelity.


## Pass 16-17: exact flash title and visible runtime preload

The exact original boot/title HGR is now displayed through a dedicated flash +
two-row-buffer renderer while Disk-1 runtime data is preloaded to SPI RAM. The
visible title is kept for at least 120 fields; slow media extends the dwell
rather than exposing a black loading screen. The cache is 49,152 bytes (96
sectors) and retains its OTC1/FNV validation.

## Pass 18: packed UZE dependency and party-name entry

The runtime cache is now a true `packrom` dependency rather than a second
SD-card file. The final ROM is deliberately named `OREGON85.UZE` so bootlib can
reopen it with an unambiguous FAT 8.3 name. `packrom` pads the UZE header/program
area to byte 61,952 (sector 121) and appends the 49,152-byte `OTDATA.BIN`; the
runtime validates the UZE header and then streams those appended sectors into
SPI RAM. A post-pack verifier rejects missing, misplaced, truncated, or altered
dependency data.

This pass also closes the Pass-14 name-entry placeholder. Occupation selection
now proceeds through wagon-leader entry, four other party members, and the
original `Are these names correct?` review/edit step. Names are limited to nine
characters and use the original permitted character set and ten-name default
pool. The next original game-flow milestone is BUY SUPPLIES.

A pass-17 integration defect was also fixed: the flash-title mode existed in
assembly and was called by startup code, but lacked its C API constant/setter.
`videoMode.h`/`videoMode.c` now expose `A2VIDEO_FLASH_TITLE` and
`A2VideoUseFlashTitle()`, with a verifier enforcing that contract.
## Pass 20: native keyboard + joypad input

The startup/menu flow now links the stock Uzebox `keyboard.c` driver and polls
it once per video field through `SetUserPostVsyncCallback(KeyboardPoll)`. The
keyboard uses the Uzebus data line on controller port 2; the existing joypad
path remains on port 1. `gameinfo.properties` advertises `keyboard=supported`.

The first MENU prompt now follows the original input model: keyboard users type
1-4 and press Return, while joypad users select with Up/Down and confirm with
Start. Keyboard arrow keys are also accepted. The occupation screen supports
the same keyboard/joypad split. Party-name entry accepts the original MECC name
character set directly from the keyboard, with a 9-character maximum,
Backspace/Delete, Return to accept, and Escape to cancel; the joypad character
picker remains available in parallel. Informational/confirmation pages also
accept Return/Escape in addition to their joypad controls.


## Pass 41: fort stores and context-sensitive command menu

The trail command menu now follows OREGON TRAIL 4040-4090: while travelling,
option 8 is Hunt for food; at landmarks it is Talk to people; and Independence
plus the six supply forts add option 9 Buy supplies. BUY.LIB is implemented for
trail stores with the original seven items, base prices, +25%-per-fort pricing
formula, cash checks, inventory updates, ammunition box scaling, and ox/food/
spare-part capacity limits. Pass 42 replaces the temporary unported action with a playable approximation while keeping the exact HUNT.LIB wrapper/state rules and tracking the unrecovered `$E003` core in docs/AUTHENTICITY_BACKLOG.md.


## Pass 42: HUNT.LIB wrapper + playable hunting core

Hunt for food is now connected while travelling between landmarks. The BASIC-
side interface, ammunition update, raw-score post-processing, food/carry caps,
and one-day intent are recovered from HUNT.LIB / OREGON TRAIL. The hidden MECC
resident wrapper at `$8A9A` is also verified directly from Disk 1 and calls the
language-card routine at `$E003`.

The `$E003` minigame itself has not yet been recovered, so the interactive field
is explicitly approximate: it uses the original-game hunting capture for the
static field/animal/hunter masks, a dirty-rectangle SPI-RAM renderer, and
Uzebox-native keyboard/joypad controls. All invented duration/spawn/hit/score
details are listed under A027 in `docs/AUTHENTICITY_BACKLOG.md` so the core can
be swapped out later without disturbing the exact wrapper/state logic.


## Pass 43: recovered $E003 hunting engine data

An AppleWin save-state dump of the original language card recovered the complete
`$D000-$FFFF` hunting runtime. The project preserves the 12 KiB image under
`reference/recovered/` and verifies its SHA-256 before generating assets.

The playable Uzebox hunt now uses the original two animal slots, 2500-tick
counter, six `$E068` animal definitions, regional class list, four-hit spawn
cutoff, +/-4 horizontal entry motion, -2..+2 initial vertical motion, exact raw
meat ranges, all 18 animal frames, all 15 hunter frames, recovered direction
vectors, frame/flip mapping, RETURN/SPACE behavior and expert key table. The
BASIC-side ammunition/meat/carry rules remain unchanged and source-derived.

A027 is reduced but not closed. The field is still the Pass-42 capture-derived
background; the recovered `$D430` scenery placement/collision engine is not yet
ported. The Apple RNG, projectile/hit path, full collision/revectoring routine,
cycle-accurate cadence and gunshot sound also remain pending. Joypad and abort
controls remain Uzebox-specific additions.

## Pass 44: AVR build recovery / production flash trim
The first full ATmega644 link exposed missing flash-title assembly contracts and
an unused legacy mixed-text renderer still resident in the production link.
Pass 44 defines the two 41-byte flash-title line buffers, imports `defines.h`
for `VIDEO_PORT`, compiles the unused mixed-text codelets/tilemap out by default,
and reuses the exact compact MECC font rows for framebuffer text. Production C
also enables LTO, linker relaxation and shared AVR prologues. No current visible
game path depends on the removed mixed-text renderer. Final AVR size remains to
be measured on the normal Uzebox toolchain.


## Pass 45: production flash-budget streaming

Pass 44's external `size-objects LTO=0` report showed the production image was
still far beyond the ATmega644 flash budget: `a2flash_title.o` was 14,980 bytes,
`startup_flow.o` 45,068 bytes, and `hunting_game.o` 8,000 bytes, in addition to
the mandatory 22,528-byte HGR codelet bank.

Pass 45 removes the dedicated flash-title renderer from the production link and
keeps the exact 7,680-byte Disk-1 title in a resident `UZEBLOB.BIN` payload.  It
also moves 413 static UI strings (8,539 bytes), the store scene/Matt pixel data,
the capture-derived hunting field, and the exact recovered hunter/animal pixel
banks out of AVR flash.  The latter are verified byte-for-byte against the
recovered language-card data.  `L0.PCK`-`L17.PCK` and `M0.PCK` are cold streamed
from the same packrom-appended dependency, leaving the resident preload at
58,368 bytes / 114 sectors.

The remaining hunting behavior tables stay in PROGMEM because they are tiny.
`snprintf` has also been removed from `startup_flow.c` in favor of a small local
integer/text formatter, avoiding AVR printf-family linker overhead.  The normal
HGR UI now fetches cataloged static text from resident SPI RAM.

Authenticity: exact title and recovered hunting sprite bytes are unchanged.
Startup presentation differs from the Apple II and is tracked by A002; Matt and
the hunting field remain the existing A009/A027 capture-derived exceptions.
Final AVR/LTO size is still an external-toolchain verification item under A026.

## Pass 46: final flash-fit offload

The first real Pass-45 AVR/LTO link was only 2,502 bytes over the ATmega644
flash limit.  Pass 46 therefore leaves the 22,528-byte cycle-counted HGR codelet
bank alone and removes more non-renderer flash instead.

All remaining static `PSTR()` UI text in `startup_flow.c` is now cataloged in
the resident runtime blob: 520 strings / 10,397 bytes total.  The exact MECC
proportional font is also dependency-resident (96 advance bytes + 768 bitmap
row bytes) instead of AVR-flash-resident.  The normal HGR UI reads those exact
font bytes from SPI RAM while rebuilding a page.  Unused PROGMEM-only UI entry
points were removed.  This also corrected an AVR Harvard-memory bug inherited
from Pass 45: dynamically constructed RAM strings are now sent through the RAM
print path rather than being incorrectly read with `pgm_read_byte`.

Store/trail money is represented internally in exact five-cent units
(`uint16_t`): every original base price and every 25% fort markup is an exact
multiple of $0.05.  This preserves all original monetary values while avoiding
several AVR 32-bit multiply/divide paths.  Affordability checks are structured
to avoid overflow before accepted multiplication.

The packed dependency is now 137,131 bytes total.  Only 60,928 bytes / 119
sectors are resident at startup, still fitting one 64-KiB SPI-RAM bank with
about 4.5 KiB spare; the minimum one-sector-per-field preload is about 1.98 s.
The remaining landmark PCKs stay cold-streamed.

A host `-Os` compile is only directional, but measured `startup_flow.o` +
`oregon_ui.o` about 5.0 KiB smaller than Pass 45.  This exceeds the 2,502-byte
observed AVR overflow, but the actual ATmega644 fit must still be verified with
the user's AVR 5.4 toolchain.  No new authenticity exception is introduced: the
HGR software-blit rendering method is considered source-concordant; A002 now
tracks only startup preload/title timing and drive overlap.



## Pass 47: 60 KiB `.uze` fit + visible title/preload overlap

The user's real AVR 5.4/LTO build of Pass 46 linked at 63,858 bytes (97.4% of
physical ATmega644 flash), but native `packrom` reserves only 61,440 bytes for
the application below the bootloader. Pass 47 therefore targets the actual
`.uze` ceiling rather than the MCU's raw 64 KiB capacity.

252 constant UI print records (learn/points pages, Matt text, store purchase
paragraphs, pace/rations help, hunting instructions, trail command labels and
supply labels) are now encoded as 5-byte records in `UZEBLOB.BIN` and rendered
through one shared interpreter. The strings, coordinates, inverse flags and
MECC-font choices are unchanged; this is a storage/code-size transformation,
not a presentation rewrite. A directional host `-Os` compile measures
`startup_flow.o` at 35,590 bytes versus 40,942 bytes for Pass 46, a reduction of
about 5,352 bytes. The final AVR/LTO result remains external-toolchain evidence.

The exact 7,680-byte boot title is no longer resident in bank 1. It is a cold
entry in the same appended UZE dependency, streamed directly into bank-0 HGR
before resident preload. The title remains visible while the 107-sector /
54,784-byte resident cache loads, reducing minimum preload to about 1.78 s and
bringing startup behavior closer to the original visible drawing/loading delay.

No new authenticity approximation is introduced. Existing capture-derived
screen geometry remains tracked under A005/A009/A027; A002 is narrowed to exact
drive/read cadence and hardware timing rather than a blank-vs-visible startup
sequence.

## Pass 48: shared-SPI startup black-screen fix

Pass 47's visible title/preload overlap was unsafe on the actual Uzebox bus:
the 280x192 HGR scanline engine fetches pixels from SPI RAM while bootlib uses
the same hardware SPI peripheral for SD-card sectors.  The startup loader now
keeps active rendering disabled for the complete resident preload, cold-streams
the exact title only after that preload finishes, then enables HGR output.  This
keeps the source-concordant software-blit title architecture while restoring the
same bus-safety rule already used for page rebuilds and cold landmark loads.
A002 remains open for a future measured vblank-only loading scheduler.

## Pass 53: Bootlite / Bootloader5-only SD path

Oregon Trail no longer links the kernel's full `bootlib.s`. The new project-
local `bootlite.s/.h` exports only the five filesystem calls the game uses and
requires the Bootloader5 brown-interface ABI at version 5.0.06 or newer. A
missing/old loader makes `FS_Init()` return `0x80`; there is no local CMD0/SD
initialization, sector-write path, or legacy FAT fallback. Each public routine
and helper is in an independent linker section so unused pieces can be garbage-
collected. `FS_Find()` remains a small client-side 8.3 directory scan because
the fixed Bootloader5 table has no direct find call; all sector/FAT positioning
for it is still delegated to Bootloader5.

Pass 53 also isolates the known Bootloader5 short-screen initialization issue
from Bootlite itself. `A2VIDEO_BOOT_SAFE` emits 200 black scanlines without any
SPI access only while `FS_Init()` runs. Startup then disables active rendering
again for the existing shared-SPI SD-to-RAM preload and enables the normal
280x192 HGR raster only after the framebuffer is ready. The 200-line workaround
is platform-specific and tracked under A002 for the later authenticity pass.

The obsolete `BOOTLIB_LOCAL`/`boot-diag-local` path and
`tools/make_local_bootlib.py` are removed. `tools/verify_bootlite.py` provides
source-level checks; final AVR link size and hardware behavior remain external-
toolchain tests.


## Pass 57: raft audio, fixed deadlines and supplied TAS

The embedded program now plays FLOAT’s four descending collision sweeps and
WIN’s MS17 on the Willamette landscape/date before quiet congratulations and
score pages. Traced speaker-cycle durations drive an optional sample-rate
sequencer inside the unchanged 144-clock ISR budget. The old oscillator’s
constant-PWM bug is fixed in both programs. Sound-off is preserved.

Movement now uses six-field deadlines inclusive of redraw; original FLOAT
wall-clock timing remains unmeasured. Linked AVR execution checks 432 ISR
paths and the emulator observes stable tick intervals, actual PWM transitions,
30-field collision playback, music stop/mute, complete party handoffs and
hunting return. Release: one 266,240-byte `OREGON85.UZE`; parent 58,512 bytes
flash / 1,906 SRAM; child 40,090 / 1,213.

The user-supplied adelikat BK2 is indexed (30,278 input frames, one disk switch,
no directions). Original-core playback and multi-disk hash/firmware matching
are pending; the index does not claim gameplay accuracy or verify raft cadence.
See `docs/RAFT_AUDIO_TIMING.md`, `docs/TAS_REFERENCE.md`, and Pass 57 notes for
remaining A013/A023/A007/platform exceptions and exact validation artifacts.


## Pass 58: verified original TAS baseline

`tools/replay_reference_tas.py` runs the original release's unmodified Virtu
binary through a narrow .NET 8 adapter. Firmware, bundled disk and core hashes
are checked before replay. `analyze_reference_tas.py` decodes original live
Applesoft state, `compare_tas_gameplay.py` exercises actual port checkpoints,
and `verify_reference_replay.py` checks capture identity and deterministic
repetition. Sixteen original landmark stops and explicit MATCH/DIFFERENT
results now replace the prior input-only audit. See Pass 58 notes for scope
and remaining authenticity exceptions.


## Pass 59: daily physiology and weather

`daily_sim.c` implements the deterministic daily equations, with an explicitly
non-original PRNG adapter. Ninety-nine observed original updates, source boundary
cases and actual emulator rest/transfer/migration checks now guard the model.
The one-file deployment remains unchanged in form; see Pass 59 notes and
`docs/DAILY_SIMULATION.md` for state compatibility, precision and remaining gaps.


## Pass 60: original RNG and setup sequence

`oregon_random.c` reproduces the five-byte state transition and negative integer
seed operation. The observed menu RND(-7), ten-draw linear-probe names and
snow/rain/talk order now match the original setup. RNG state persists in the
122-byte version-3 party record. See Pass 60 notes for oracle coverage and
remaining event-order, range-projection and minigame distinctions.
