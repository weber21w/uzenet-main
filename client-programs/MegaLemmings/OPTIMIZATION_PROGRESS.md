# Optimization checkpoints

Use focused linked-instruction tests for each change. Run full-game checks
roughly every 3-5 substantial optimization passes, rather than after each
routine. Bring a full check forward for SPI/video timing or bus-ownership
changes, or an integration failure. This cadence follows the user's request.

The last full-game checkpoint is Pass 105: full host suite, 216,678 linked world
assembly cases, 70,688 new hazard-chunk cases, 25,600 UART and 57 SPI cadence
cases, 459 focused preview cases, 592,047 linked age cases, and a paired actual
AVR match through natural results/session closure. Both consoles exercised the
immutable preview path; all 347 confirmed ticks matched across 3,183 fields.
Passes 102-104's main-frame, hazard-batch and occupancy changes are covered.
Ten actual-AVR hazard scenarios compare complete caches against a scalar oracle
on every slice, with real SPI/scanline interrupts. Their baseline runs observe
18-24 bytes more clearance after this pass. The 192-scenario / 1,950-slice host
comparison matches the saved Pass 104 implementation's complete SPI digests.
Pass 106 redraws the HUD at native five-column width, with stable selection,
explicit status separators and corrected DAC colors. Focused host, 28 actual-AVR
layout captures and SPI checks pass; all 178 linked HUD scanout bytes match
Pass 105 exactly. Pass 107 adds a two-second local skill card: enlarged tool
icon, white/yellow flash and action label opposite the cursor. Its stack-free
assembly painter passes 5,184 linked cases; 56 host and 28 actual-AVR renders
pass bounds, immutability and lifecycle checks. Elapsed-field tests now cover
594,863 cases and the separate notice timer. Pass 108 replaces the large card
with seven logical text lines immediately below the HUD, richer descriptions,
and shifted RATE/WAIT/4X status. Its 56 host renders, 28 native skill draws,
four status/expiry draws, host gameplay and elapsed/SPI checks pass. Broad
world-model checks remain at Pass 105; publication network checks are recorded
with Pass 108. Resume batched full checks after another 3-5 substantial passes,
sooner for timing/ownership changes or failures.

Current ROM: `default/MEGALEMM.uze`, 61,268 bytes application flash (172 free),
3,887 bytes static SRAM including network storage. SPI RAM layout is unchanged.
Bounded flat-ground Walker display prediction uses one new SRAM byte; every
draw rebases on confirmed render data, and expiry counts actual elapsed VSYNC
fields including skipped fields. There is no speculative skill/world mutation.
Packing unchanged circle/contact workers in world_early.s into alignment space
recovers 84 flash bytes versus the same objects without packing.

Pass 108 observed online gameplay margins are 45/47 bytes and startup/loading
minimum 29 (Pass 105: 42/46 and 30; Pass 101: 34/38 and 22).
The main-frame removal contributes to the online gains;
online play does not run hazard animation. Stack remains tight; these are
observations for exercised paths, not hardware bounds. Current hash and exact
scope of the world checkpoint are in `PASS105_VALIDATION.txt`; current HUD ROM
and validation are in `PASS108_VALIDATION.txt`. The 88-byte observed draw-only
margin is separate from the current paired-network observations.
Hazard preparation's local frame is now
26 bytes (was 52), with 18 saved registers unchanged. Its new chunk worker saves
six registers with no locals: deepest builder-owned path removes 18 stack bytes.
Temporary context/buffers borrow 34 bytes of the inactive HUD page, whose front
remains immutable. No nested foreground scratch borrower/page flip occurs;
physics initializes its cache before reuse. ROM grows 206 bytes for this change.
Physical ESP/public Room and a dedicated actual-AVR v3 gadget scenario remain
untested. Pass 108 is published on uzenet.us as development build 2, entry 30;
build 1 / Pass 90 is retained. Public HTTP download hash and full 8,036,878-byte
length match the tested ROM. Receipt/proof: default/publication-20261030-build2/.

The next large C frame worth investigating is `triggeredAtGadget` (39 local
bytes). Preserve gadget ordering/cooldown behavior. Hazard preparation retains
26 local bytes for C control/spills; preserve its row/read budgets and HUD
ownership if further splitting it. Flash has 172 free bytes; prioritize
changes that recover ROM as well as stack. Keep focused semantic oracles;
moving code alone does not demonstrate an improvement.
Main's age-dispatch register pressure is resolved in Pass 102. The previewWalker
local probe/call chain remains worth inspecting before spending more headroom.
# Pass 109: source-clock replay tracing and landing fix

Pinned Lix 0.10.36 verifier and original replay corpus now produce per-phyu
actor and projected solid-plane traces alongside the host probe. No production
trace buffers or extra SPI storage. Minimalism * initially diverged at tick 9:
two-bit Faller.frame wrapped and incorrectly selected the short-fall path.
Saturating at phase 3 preserves all landing-relevant distinctions; Lander now
uses the source's two updates. The first difference moves to blocker handling
at tick 62. Keep that ordering/field mismatch as the next accuracy target.

Refresh results: 33 winning WATCH streams, including two replacements using
unaltered source commands at offset -60. Eight failing entries were withdrawn;
all level data remains. Original streams and before/after hashes are archived.
Host gameplay/33 WATCH checks and all 592 world decodes pass. Linked 57-case
SPI cadence audit passes. Flash 61,268, static SRAM 3,887, SPI allocation
unchanged. No full paired AVR/network checkpoint this pass; no publication.
Evidence: PASS109_VALIDATION.txt and default/lix-accuracy-validation/.

# Pass 110: blocker current-foot timing

Blocker force now checks current foot X rather than proposed next X, and
turns before the Walker/Runner job. Normal movement follows in the same tick;
Runner's two-cycle decision captures direction after the blocker force.
Rebuild blocker occupancy after replay assignments so a new field acts now.
No extra collision reads or scratch bytes. Minimalism * first divergence
moves62->113 (Walker-assignment pause); 33/33 WATCH proofs still win and DAT
is unchanged. Host mirrored-boundary, same-tick assignment and Runner tests
pass. Flash61268/static SRAM3887 unchanged; linked57-case SPI audit passes.

Focused actual AVR validation now explicitly uses the newer October30 local
CUEX Windows build/public API, hash7304377a9afd10a7c0b5d685d809ddbb77977e9ee4372b61b6df05baef81ae37.
Its native headless mode and seven blocker fixtures pass with real SPI and
scanline interrupts. Isolate ROM/EEPROM directories: saved MENU preference
otherwise legitimately stops in the resident bootloader. Existing Linux
NET_PROBE/STACK_PROBE paired harness remains a separate older private build;
no full paired checkpoint repeated. Evidence: PASS110_VALIDATION.txt.

# Pass111: Walker assignment frame-0 pause and cleanup

Walker/Runner turning assignments now reuse the packed hold flag for one
phyu. Runner consumes two hold cycles during that phyu, then resumes both
walking cycles. Lander assignment retains its job and restarts at frame -1,
represented by work255 with defined u8 increment wrap. No new state bytes.
Original Minimalism * trace
first diverges in scoring at125 rather than X at113; first actor pose/position
differences occur174. Next targets: half-scale exit boundary encounter and
Batter action/flight timing. Worker/Blocker cancellation timing remains separate.

Focused checks only:16 host assignment cases,3 affected embedded WATCH wins,
3 actual AVR input/inventory/physics cases on the selected October30 CUEX
API build. Application flash now explicitly compared to the ROM, and debug
PC checks normalized to the AVR15-bit word address. No full checkpoint.
Flash61268/SRAM3887/SPI128KiB allocation/DAT unchanged. Not published.

Archived51 obsolete paths with per-object hash verification and a tested
restore helper; reclaimed202612645 bytes. Current/published builds, source,
reports, screenshots, saves and EEPROM remain. Historical baseline files
can be restored via default/archive/files.json and the helper.
Evidence: PASS111_VALIDATION.txt, default/walker-accuracy-validation/.

# Pass112: nominal 6x6 source goal rectangle

Exit C/assembly bounds change from [-3,5)x[-4,9) to [-3,3)x[-3,3), matching
the bundled goals' centered12x12 source dimensions at half scale. Remove the
valid-GR34-v1 unmatched-code3 fallback so the broad trigger plane cannot bypass
exact center filtering. All22 source-backed goal types audit as12x12. Center
rounding/half-pixel limitations remain; no trigger-plane/world geometry rewrite.

Minimalism * first source divergence moves125->174 (Batter); first save now127
in both engines. CUEX's public API runs all256 WATCH physics ticks through the
normal selector/game path, matching every host actor field and all counts.
Full host check:33 WATCH proofs, no progress unlock/cancellation,592 decodes.
One old custom Donkey command at808 had never executed under the earlier
termination time; remove it without retiming the useful375/565 commands.
It still saves24/26. DAT changes only by that4-byte replay deletion/directory
compaction. Proof count stays33. Host73740 goal contacts and linked14330 exit
cases pass; linked57-case SPI cadence passes. No new RAM; flash61268/SRAM3887.
No paired network/hardware checkpoint or publication. Next target: Batter174.
Evidence: PASS112_VALIDATION.txt and default/exit-accuracy-validation/.

