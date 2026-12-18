# Gameplay parity status - 2026-12-17

Target: the supplied Genesis Enhanced v2.6 ROM, SHA-256
`666f6c9e28cc04e5903bdc6b3f4872a3ffe62029edd7f713c3ab56cf245fb3f5`,
at the port's existing sprite scale and palette. This is not an arcade-board
parity claim. Passing a finite regression does not establish full equivalence.

## Newer candidates

`HANDOFF_LINUX.md` lists the candidates built after the one described below: flash
space, Sonya's square wave and leg grab, CPU opponents, and Genesis timing for
specials, simultaneous hits and sound (`ab2cfb9d`, 66 checks).

## Current local candidate

`build/actors/MORTALK1.UZE`, SHA-256
`ab799dfc086138800acfdb1cdf2cde2dddfea8a2e39c77f342bf565b83494a84`.
One padded UZE with attached assets, built through packrom `dependency=`;
no separate runtime SD data files. This work does not publish a release. All 62 regression checks pass for this candidate, recorded in
`build/actors/validation.json`.

- Replaced approximate sweep recovery art with all 55 extracted native drawings.
- Replaced approximate uppercut/knee recovery art with all 147 extracted native
  drawings. The old capture folders labeled `recovery-native-*-sweep` are knees
  (native action `$10f`); true sweeps use separate captures (action `$106`).
- Installed 72 additional diagonal-kick recovery drawings from new native
  captures. The pinned Linux extractor reproduced all 16,660 saved trace words
  and six preserved VDP snapshots exactly before those captures were accepted.
- Losslessly trimmed transparent padding from the 193 idle/walk drawings and
  moved every fighter pose to the existing variable-size descriptor path.
  Both facings reconstruct the original canvases exactly.
- Added 28 measured Sub-Zero slide timelines: normal/lethal reactions for all
  seven regular fighters, plus attacker hit/block recovery against each fighter.
  The 85 added pose descriptors use 62 new image payloads and 23 aliases.
- Slide hit startup is now 11 fields in the selected phase. A miss moves 96
  logical pixels over 32 movement steps and recovers over 59 fields. Grounded
  hits now launch the victim and use the measured landing/get-up or lethal
  terminal drawings. Attacker hit recovery follows victim landing: 38–41
  sampled fields, including contact; block recovery uses 19 sampled fields.
- Preserved the old 40/20-field boss fallback and native visible-fighter
  timelines for Shang morphs. Extra scheduler phases, lethal attacker recovery,
  airborne victims, interruptions, walls and wider collision positions still
  require end-to-end comparisons.
- Fixed one Kano diagonal-kick displacement: field 4 is -24 Q4, rather than
  -48 Q4 from an opponent-relative measurement. Source actor X plus signed
  camera word AB9A removes the opponent/camera contribution.
- Shared 28 byte-identical existing native images and moved 210 unchanged
  contact-window bytes to SPI storage. Runtime helpers share recovery decoding
  and repeated predicates. No static SRAM or rollback fields were added.
- Flash: 60,968 / 61,440 bytes. Static SRAM: 3,750 bytes. Reserved image
  storage has 3,316 bytes free across recorded spans. Reptile cache:
  269,758 bytes, plus 23,332 inline color-image bytes. The loading map
  retains these images and excludes them from fatality scratch allocation for
  Scorpion/Reptile matches.

## Rush damage correction

- Corrected blocked rush chip for Johnny Cage, Kano, Raiden and Liu Kang to 6
  native HP, and Scorpion's teleport to 5 native HP. Sub-Zero's existing 3-HP
  slide chip is retained. Native health is 120; the port's existing fractional
  damage accumulator converts these amounts to its 100-point meter.
- Corrected Liu Kang's flying kick to 23 native HP (19 meter points on the
  initial hit), replacing its 12-point fallback.
- Added 108 controlled source trials across six fighters, both directions,
  three input phases, and hit/block/whiff setups. Ninety new observations
  establish hit/chip/miss totals for five fighters; prior slide captures cover
  Sub-Zero. Sonya's current damage placeholder is preserved and unverified.
- Linked-AVR checks cover 48 full-hit cases including Shang morphs, 44 guard
  cases with eight consecutive blocks each, 44 round-ending chip KOs, 44
  FINISH-window chip KOs with corrected lethal replays, 44 corrected block
  replays, and 352 duplicate-contact passes. No repeat chip or duplicate block
  cue is allowed. At the de6e7cd6 damage-only milestone, the complete embedded asset payload
  equaled the preceding 18658e1d candidate byte for byte. The subsequent
  torpedo pass below changes only its documented storage and timeline records. SRAM stays 3,750 and snapshots stay 203 bytes.
- Rule generation is byte-identical over two repeated runs. Preserve
  `rush-timing-opt/baseline/` for asset and source comparisons.

The new rush traces also expose remaining recovery differences. For example,
Raiden's tested hit sequences last 92–94 fields from native action entry, while
blocked sequences last 58. The later torpedo pass below implements the selected blocked recoil;
unblocked hit/miss scheduling remains incomplete. Native health loss drains across fields; this change matches total damage,
not that drain animation or its scheduling. More work is needed on rush victim
poses, recovery transitions, legal whiff scenarios and collision-dependent motion.

Probe position/health values are controlled in RAM. Whiff trials hold the target
at source Y=-512 to exclude vertical contact, so their durations must not be
promoted to general timing rules for legal match positions. Source ROM code is
unmodified. See `native-rush-timing-reference.json`, `rush-damage-rules.json`,
`rush-damage-checks.json` and `rush-rules-idempotence-checks.json`.

## Raiden blocked torpedo

- Captured 126 legal-position trials: two facings, three input phases, three
  starting gaps, and hit/block/duck/duck-block/jump/walk-away/jump-away inputs.
  Jumping produces legal misses; ducking does not evade this move. All observed
  entries are stationary in their first active field. The earliest health loss
  in these spaced trials is field 11; that is not a universal contact gate.
  The port now preserves the first stationary field and its existing later
  contact window. A fixed field-11 gate let close rushes cross through guards,
  so it was rejected before installation.
- Installed the selected startup's 14 display fields and the 44 fields after blocked
  contact. The recoil reaches height 38 and moves backward 1,032 Q4 units
  (64.5 logical pixels), measured from the post-contact root. Its drawing,
  height and fractional world motion follow actual VDP/WRAM fields, with no
  substitution from later drawings. No extra floor-impact sound is added.
- Added 38 descriptors: 30 image payloads and eight aliases. Retired 17 unused
  old torpedo preparation snapshots, preserving any shared image owners.
  Reclaimed the obsolete combat-only directory at 945268..954764 and kept the
  live packed pose directory in the reserved base region. At that milestone
  the pose count was 1,722. All other preceding live descriptors/images equal
  the de6e7cd6 baseline.
- Moved the unchanged 576-byte walk lookup from flash into shared SPI storage.
  Its 868 fields remain checked against the previous table. This makes room
  for the engine changes while saving 402 flash bytes overall. Static SRAM
  stays 3,750 bytes and rollback snapshots stay 203 bytes. Nine recovery modes
  use six-byte directory entries; existing eight-mode timelines are preserved.
- Linked-AVR checks cover eight recoil configurations, 352 corrected field
  replays, 12 complete startups at 18/40/70-logical-pixel gaps, four same-field blocked contacts, 20 hit/ice/spear/skull/throw
  interruptions, eight wall/morph cases and four round-ending chip cases.
  Independent rendered-pixel checks also cover both slots and facings.
- This is the selected blocked trajectory, not full torpedo parity. At the blocked-recoil milestone the generic
  unblocked hit/miss action still lasted 64 fields. The later miss pass below
  replaces its no-contact path. The hit-carry pass below replaces regular
  grounded victim reactions. Full contact timing and wider contexts remain open. Native
  blocked recovery can occupy 45 or 46 displayed fields in busy phases rather
  than this canonical 44. No global source scheduler equivalence is claimed.

## Raiden missed torpedo

- Added 30 legal jump-evasion trials: both directions, three input phases and
  five starting gaps. Both fighters retain their full native health in every
  trial. The selected gap-80, phase-zero miss lasts 44 fields: forward flight
  followed by seven stopped fields returning upright. Other recorded input
  phases can take 45 fields; this remains a selected schedule.
- Installed all 44 selected field drawings and world deltas. Forward travel is
  2,244 Q4 units (140.25 logical pixels); the final seven deltas are zero.
  Contact closes after field 36, when this selected flight loop ends. The
  existing early contact window is retained; full native contact timing is open.
- Removed source camera X/Y from the ripped canvases using the preceding
  sprite-emission root and AB9A/AB9E, calibrated against the original Raiden
  walk capture. A jumping opponent had otherwise introduced false vertical
  bobbing and many duplicate image variants. The normalized flight anchor is
  constant. Native sprite preparation can lag further at animation transitions;
  global source display/task scheduling is still outside this comparison.
- Added nine descriptors (four image payloads and five aliases), totaling
  6,542 new image/edge bytes and a 132-byte field table. All 1,722 preceding
  descriptors and their resident image bytes are unchanged. The pose count is
  1,731. Moved the same 576 walk bytes into another recorded free span to
  accommodate the larger directory. Incremental packing remains byte-identical.
- Misses now release control after 44 fields, replacing the old 64-field path.
  Upright return faces the opponent both after crossing underneath a jump and
  when the opponent stays ahead. At that milestone landed hits retained the
  preceding 64-field playback. The hit-carry pass below supersedes that path
  for regular victims; three contact ages now check entry into paired carry.
- Checks cover 88 facing canvases, eight slot/direction/morph miss cases,
  352 corrected field replays, eight wall/morph cases, 96 end-window contact
  cases, 12 legacy-hit cases and eight upright-facing configurations. Eight
  independently reconstructed rendered sequences use real jump and jump-away
  inputs, with and without crossing. No new persistent RAM fields were added.

## Raiden landed torpedo: carry and victim recovery

- Installed 14 selected timelines: normal and lethal hits against all seven
  regular victims. Normal contact-to-ready lengths are 98/104/93/94/101/112/91
  fields (Cage/Kano/Sub-Zero/Sonya/Raiden/Liu Kang/Scorpion). Lethal timelines
  hold the native terminal pose after 73/78/68/73/69/78/68 fields, including
  contact. Victims stay grounded, including during the held reaction.
- Carry lasts 32-34 selected video fields. Both actors use captured world deltas,
  including entry pauses and victim alignment corrections; the active velocity
  is 68 Q4 per field. Camera anticipation preserves world roots while panning.
  Movement stops at a stage boundary and enters post-carry recovery. Victims
  stop moving after release. At that milestone Raiden reused the blocked
  44-field backflip. The attacker-recoil pass below supersedes that reuse;
  FINISH still waits for both the victim terminal and attacker landing.
- Added 86 descriptors, sharing 24 images and installing 62 new payloads
  (83,388 image/edge bytes). All 2,400 new field/facing canvases match the
  extraction. The pose directory now contains 1,817 entries.
- Losslessly trimmed 78 existing padded bitmaps and shared byte-identical
  images. All 3,462 preceding regular facing canvases and 462 green canvases
  are preserved; normal sprite storage changes remain within proven prior
  bitmap/free spans and retired directories. The independent pixel check
  preserves 1,041 unrelated resident canvases against the earlier baseline.
- Moved the unchanged mechanics index, idle lookup and dizzy steps to shared
  SPI storage. Packed arena phase values into two bits without changing them.
  Existing globals for paired throws and recovery cursors carry the new state;
  no static SRAM or rollback fields were added (3,750 / 203 bytes).
- Checks cover 56 normal/lethal slot/direction cases, 4,744 corrected field
  replays, wall exits, owner/victim interruptions, morph/Reptile paths, eight
  boss fallback cases and FINISH waiting. Eight close-contact sound cases verify
  one rush voice per attack; four fractional wall cases check bounded roots. Independent full-frame comparisons cover
  28 normal/lethal sequences. The complete fixed-ROM suite has 56 checks.
- Source observations comprise 42 normal and 14 lethal trials. The extracted
  art/motion uses canonical phase-zero captures. Wider phases, airborne victims,
  simultaneous hits, native boss reactions, exact contact scheduling and
  complete source display/task cadence remain open. Total rush damage remains
  correct, but gradual native health drain is not reproduced. The reused
  44-field attacker recoil at that milestone is superseded by the selected
  per-victim curves below; complete phase scheduling remains open.

Preserve `torpedo-hit-opt/baseline/` (9f7d65f7), the optimized 1,731-pose inputs
in `torpedo-hit-opt/packed/`, the hit art/reference JSONs and all
`build/native-torpedo-victim-*` raw captures. The legal input states remain
`build/throw-pair-{victim-index}-4/final.state`. Recapture with
`capture_torpedo_victims.py` and the same script with `--lethal`; extract with
`export_torpedo_hit.py` against the optimized immutable inputs. On normal builds
`compact_combat_bitmaps` and `install_torpedo_hit` are idempotent. Never run an
old exporter against the newly trimmed descriptors without its original inputs. Live bitmap ownership comes
from the current pose directory and `poses` metadata. Earlier extraction records
retain historical addresses; `combat_bitmap_compaction.records` documents their
relocations.

## Raiden landed-torpedo attacker recoil

- Replaced the blocked-curve reuse after regular hits with 14 captured attacker
  curves: one normal and one lethal recoil for each regular victim. Selected
  normal lengths are 47/48/47/46/47/46/46 fields; lethal lengths are all 44.
  The normal curves include the recorded pauses, not an early control release.
- Checked 635 fields / 1,270 facing canvases, measured source heights (37 or 38
  logical pixels), and -1,032 Q4 backward travel per curve. Carry already moves
  both actors on the first recoil field, so that curve's first delta is zero.
- Added 17 descriptors using nine payloads (7,082 image/edge bytes) and eight
  aliases. All 1,817 preceding pose canvases and 484 existing green facing
  canvases are preserved. Source sprites use the established preceding-emission
  root convention. Original sprite palette indices map to the fixed port Raiden
  palette, including the source mirror-match shade; this does not change costume
  halfway through an attack.
- Reused the carry header's spare byte for the recoil marker (129-142). Markers
  select reserved SPI directory rows 8-21; row 7 aliases the original blocked
  curve for marker 128. The directory retains 11 modes and six-byte descriptors.
  Every previous live mode/table is preserved; row 7 mode 8 was previously unused.
  Early wall release now retires the flight voice trigger on recoil entry;
  four regression cases prevent repeated voice restarts.
  No SRAM or rollback fields were added (3,750 and 203 bytes). Flash increased
  by eight bytes to 61,432 / 61,440. There are now 1,834 poses; recorded free
  storage is 3,316 bytes and the Reptile bank is 269,758 bytes.
- New linked-AVR checks cover 56 combinations of victim, owner slot, facing and
  lethal/nonlethal contact, 2,540 corrected recoil replays and 4,308 integrated
  carry/recoil fields. Control returns after the final selected field. The
  complete current-ROM suite has 57 checks; the 28 hit framebuffer sequences
  and all previous blocked/miss/interrupt/FINISH regressions also remain gated.
- These are canonical source schedules, not a replacement for the cooperative
  source scheduler. Wider phases, airborne/boss victims, simultaneous contacts,
  absolute startup/contact alignment and gradual health drain remain open.

Preserve `torpedo-hit-recoil-opt/baseline/` (25ecd894), the existing normal/lethal
victim reference JSONs and raw captures, and `native-torpedo-hit-recoil-art.json`.
Re-extract with `export_torpedo_hit_recoil.py`, build with the incremental
installer, then run `check_torpedo_hit_recoil.py`. Keep the earlier hit baseline
and optimized inputs too; they belong to the separate victim exporter. The new
installer allocates only proven free spans and records its bitmap relocation,
header-byte patches, retired directory and private row inventory. Subsequent
builds must remain byte-identical and must not consume more storage.

## Secondary sweep recovery sound

Raiden's selected true-sweep reaction now plays source PCM request 71 at contact
+17, in addition to its unchanged impact request 2 at +4. The retained unpatched
source trace records both the request ID and sample bank; the bank matches the
sample table entry at ROM 0x281c50 + 71*8. The complete 7,053-byte sample at
0x2b3ad0, period 106 (8,000 Hz), is converted through the existing ADPCM2 path.
This names the cue by its observed context; it does not claim a general vocal
category, or establish priority equivalence in simultaneous-sound scenarios.

Only one high nibble in MK.DAT changes. Every prior pose, root-motion record,
recovery duration and primary impact event stays unchanged. All 64 prior audio
clips retain their encoded bytes. Jump-male (runtime 45) moves into the permanent
resident bank; other recovery clips occupy the relocated contiguous cue bank at
2,747,392. That bank ends at 2,796,470, before punch-extra storage at 2,797,266,
and begins above the four-slot endurance throw cache. Stage music and arena
storage move by 1,024 bytes. The largest precomposed stage ends exactly where
the scene cache begins (3,981,312); subsequent audio/arena growth must check this
boundary. Flash remains 61,432, SRAM 3,750, rollback 203 bytes.

The new regression checks the source sample and event, all old encoded clips,
3,668 old facing canvases and 484 green canvases, actual loaded audio bytes,
eight slot/facing/morph configurations, 488 corrected field replays and 12
interruption cases. All 58 current-ROM checks pass. A repeated full build is
byte-identical. The gameplay profile remains 59.813 draws/s for walking/idle and
57.116 for scripted combat, with no video misses or audio underflows.

Preserve `recovery-audio-opt/baseline/` (4769034e), the original true-sweep captures
and `sweep-recovery-reference.json`. Reproduce the cue manifest with
`python3 tools/export_recovery_audio.py`, then the bank with
`python3 tools/export_audio.py --preserve-existing`, and build normally.
The flag requires identical source hashes and trim/event metadata before reusing
old encoded clips, preserving prior conversions across host decoder versions.
`install_recovery_audio.py` installs the single event once; repeated installs
must be byte-identical. Run `check_recovery_audio.py` along with the full suite.
Native torpedo health-drain cadence, wider phases/positions and other specials
remain open.

## Torpedo damage clock

Landed Raiden torpedoes now apply one native HP per selected process field,
through the existing fractional 120-HP-to-100-meter accumulator. The contact
field applies the first HP; a separate pending clock applies the remaining 22.
KO/round resolution occurs when actual accumulated damage reaches zero health,
rather than when the total is projected at contact. Projected lethality still
selects the existing normal/lethal reaction art. A damage tick does not create
another contact, hit counter, blood burst or impact sound.

The new unpatched source reference contains 202 observations: all seven victims
at HP 1-24 and 120 (175 canonical cases), 18 stage-edge setups and nine real
Cage-projectile input trials. Two projectile trials interrupt Raiden after his
contact and still drain the full 23 HP. Stage-edge cases can enter recoil before
the drain finishes and likewise retain the total damage. Invalid out-of-screen
root trials from initial exploration are not retained in this reference.

Canonical normal skips remain Cage/Sonya none, Kano/Liu/Scorpion field 2,
Sub-Zero/Raiden fields 1 and 6. Lethal cases differ: Kano/Liu/Scorpion skip none;
Raiden skips field 1 when it still has HP to lose; Sub-Zero skips field 1 for
initial HP 9-23 and skips none for HP 1-8. These are selected display schedules
observed in the retained legal-selection fixture, not universal timing rules
for the original cooperative task scheduler.

The damage clock survives wall release and owner interruption, using each victim's
existing serialized `mk_stun` byte for remaining HP and the unused
`punch_queue` choice byte for pause bits. Input buffering is disabled during
these reactions; physics and punch subtype remain independent. Each victim owns a separate clock, including
simultaneous torpedo contacts. Victim-state
replacement cancels its pending process; round reset clears it. SRAM remains
3,750 and rollback snapshots 203 bytes. Every embedded asset byte equals the
preceding 4642eeae candidate; all pose, sound, motion and recovery tables remain
unchanged. Two complete builds produce identical UZE/payload bytes.

Disabling GCC loop-invariant motion saves 788 flash bytes on the preceding
engine. The damage logic plus alignment changes consume most of that space;
moving the unchanged announcer predicate out of the pre-mixer helper section
also avoids an extra 512-byte mixer alignment page. The final engine uses
60,968 / 61,440 bytes. Keep the option in both compilation
and linking. The final profile is 59.813 draws/s walking/idle and 58.064 for
scripted combat, with no video misses/audio underflows. The 59-check suite
includes 217 source-health/slot/facing configurations, 728 corrected field
replays, 28 wall, interruption, morph, Reptile, airborne-fallback and buffered-input
cases; two simultaneous torpedo cases protect both damage processes, and four
simultaneous punch cases preserve high/low-punch blood behavior. Existing carry,
recoil, visual, FINISH and networking regressions remain gated.

Preserve `torpedo-drain-opt/baseline/` (4642eeae), the source reference and
`build/native-torpedo-drain-*` provenance. Reproduce with
`probe_torpedo_drain.py`, build normally, then run `check_torpedo_drain.py`.
The narrow `--smoke` mode writes a separate report and cannot satisfy the gate.
The source-health helper also drives assertions in the older carry/recoil tests.

This closes the captured canonical health-drain and health-zero schedules. Interrupted/edge captures
have additional scheduler pauses which are not yet reproduced exactly. Their
continued damage and totals are checked, while per-field interruption/edge
calendars remain open. Partial-health motion and pose phases still use the
previously installed lethal/nonlethal curves; the new HP calendars do not
establish complete partial-health movement or display parity. Simultaneous KOs,
other phase/position contexts and native scheduler equivalence remain open.

## Sub-Zero partial-health lethal torpedo - 2026-12-16

The preceding health drain pass used the HP 1 lethal motion/pose curve for all
lethal hits. The source's canonical Sub-Zero traces instead form three groups:
HP 1-8, HP 9-23, and surviving HP 24/120. All 15 intermediate lethal cases have
the same actor poses, PCs and paired roots over the first 77 contact-relative
fields; a fresh HP 12 capture supplies their VDP art. The middle group holds for
33 fields, reaches the victim terminal drawing at field 68, and has 44 fields of
attacker recoil. It now selects private recovery row 22, preserving the older
normal and low-health curves. Port facings mirror this canonical trajectory.

Four new descriptors alias existing bitmaps; no new image payload is needed.
The pose directory grows by 32 bytes. Its immediately following 188-byte recoil
table is moved intact to proven free storage, and the recovery directory grows
by one 66-byte row. All 3,668 preceding normal facing canvases and 484 green
canvases remain identical; audio, frontend, arenas, punches and boss banks do
not change. Reptile's pose pointer directory grows by 16 bytes. Existing mode
numbers, rollback fields and state size remain unchanged.

`check_torpedo_partial.py` covers 100 health/slot/facing configurations, 7,796
integrated fields, 1,276 corrected field replays at the 8/9 and 23/24 boundaries,
all 226 extracted victim/recoil facing canvases, and eight partial-health
wall-release/owner-interruption cases. Older canonical tests now
explicitly initialize native HP 1, rather than calling HP 12 the low-health
curve. Rendered integrated hits retain HP 12 and exercise the new route.
Repeated full builds are byte-identical. Final flash is 60,952 / 61,440 (488
free); static SRAM is 3,750, rollback 203, and recorded sprite space 2,944.
Profiles are 59.813 walking/idle and 57.746 combat draws/s with zero missed
video deadlines and audio underflows. Distribute only the padded UZE with its
attached `dependency=MK.ALL` payload (38,360,042 bytes).

Preserve `torpedo-partial-opt/baseline/` (90c7b829), both partial-art JSONs,
`native-torpedo-victim-partial-reference.json` and its VDP/WRAM captures.
Reproduce with `capture_torpedo_victims.py --partial-subzero`, both torpedo hit
exporters with the same flag, then the normal build and partial checker.
The two original facing captures differ in scheduling (33 versus 31 held
fields); only the canonical trajectory and its port mirror are installed.
Other native facing/phase scheduling, initial absolute contact placement,
interruption/early-wall calendars and simultaneous KOs remain open. Low-health
idle behavior after surviving a torpedo is also outside this change.

## Native carry-process timing audit - 2026-12-16

This pass adds source evidence and comparison tools; it does not change the
playable 83975bf1 firmware or its assets. The existing 60 gameplay regressions
remain the release gate. `audit_torpedo_clock.py` is a source audit, not a new
runtime parity gate.

`probe_torpedo_clock.py` records 216 unpatched-ROM trials: all seven victims,
both facings, four input-start phases and initial HP 1/12/120 at the preceding
roots, plus two additional Sub-Zero root setups. It saves both actor process
PCs, wait counts and D5/D7 registers, paired roots/velocities/poses, health,
video time and the RAM word at 8882. Every trial restores the same legal roster
state before real P2 torpedo inputs. Core and fixture hashes are checked.
Repeating all 216 trials reproduces every recorded value.

The ROM at AD0E initializes D5 to 31; AD34 decrements it with DBRA, giving 32
carry process updates. The audit checks 6,434 held video fields and 25,451
subsequent pending-health fields. In the captured holds, 75 video fields leave
the process counter and both fighters' recorded states unchanged. All 147
counter-exhausted releases obey 32 updates plus these paused fields. The other
69 releases occur while D5 still has time remaining; the native loop also checks
the pair's handshake fields and whether either actor's velocity has become zero. Moving the initial roots changes
which direction releases early, establishing that some apparent facing
variation comes from wall proximity rather than a fixed facing delay.

All 21 canonical fighter/HP cases reproduce the preceding source traces
exactly. Damage still debits one native HP per observed completed update;
a sampled counter increment of two never causes two HP debits in one field.
The port's currently installed canonical calendars agree with 146 of these
216 source schedules; the remaining 70 are explicitly listed in
`native-torpedo-clock-audit.json`. This is measured remaining work, not a claim
that those 70 situations are fixed. Wider pose/motion parity is not established
by a matching damage calendar.

The older probes' `main_clock` label for RAM 8882 is too broad. That word resets
during startup, so the new capture calls it `counter_8882` and uses the actual
saved carry D5 as the process clock. After release, 62 observed video fields
contain partial root/camera or process changes while 8882 has not advanced.
Its value alone therefore cannot be used to freeze the entire simulation.
A runtime clock model must first identify which native subsystems have already
advanced at each sampling boundary. Existing fixed pause masks reproduce the
canonical observations; this audit does not replace them with an inferred
facing or global-freeze rule.

Keep `native-torpedo-clock-reference.json`, `native-torpedo-clock-audit.json`,
`native-torpedo-clock-repeat.json` and the seven native-torpedo-clock capture
manifests. Reproduce with the probe, then the audit. The supplied ROM and
pinned Linux core remain extraction dependencies only. Deployment continues
to require one padded UZE with its concatenated `dependency=MK.ALL` payload.

## Pending torpedo health survives recovery changes - 2026-12-17

The scheduler trace identifies a concrete lifetime mismatch. Native code at
4980 queues 23 HP in CAB8; the separate 49DA health-bar routine reduces that
pending count at 49E4 and health at 49F2. The main loop calls it after both
fighter processes. It does not require the victim to remain in a carry/fall
state. The port previously stored the remaining damage in mk_stun and canceled
it whenever the victim's action or recovery subtype changed.

Pending torpedo health now has its own serialized byte per victim,
mk_torpedo_drain[2]. The low five bits store the remaining native HP; the high
three bits store the existing canonical pause schedule's progress. Each clock
survives victim recovery replacement, owner interruption and wall release.
Freeze/spear timers and queued punch choices keep their own bytes. CombatReset
clears both damage clocks. No pose, sound, motion, arena or other asset byte
changes; MK.ALL is identical to the preceding 83975bf1 candidate.

The new host observation core uses the pinned official source revision's CPU
hooks. It records source instructions and writes without changing the ROM or
emulated cycle counts. All 165 observed save states equal the unmodified core
after excluding only 56 explicitly identified FM/Z80 host-pointer fields.
The complete modified core source, licenses and dependencies are supplied in
tools/vendor/genesis_trace_source.tar.gz; the binary/build hashes and build
command are in genesis-trace-build.json. These are host extraction tools only.
The independent audit verifies all 23 native health writes and all 24 pending
queue writes (one enqueue, 23 decrements).

Six additional unpatched-ROM trials check HP 12/120 with control, suspended
victim process and replaced idle process. The interventions alter WRAM at a
recorded field and preserve current health/pending damage. The native queue
still drains completely. They are controlled lifetime tests, not claims of
controller-reachable combos. check_torpedo_pending.py covers 192 AVR
fighter/health/slot/facing/reaction replacements, 5,760 corrected replays and
four round resets. Replacements include frozen, speared, ordinary hit, idle,
sweep recovery, launched fall, morph and punching states; freeze duration is
checked separately from damage. The prior 217 health cases and 100 partial-HP
motion cases remain gated.

Static SRAM is 3,752 (344 bytes stack headroom), and each rollback snapshot is
205 bytes, up by exactly the two independent clocks. All eight 512-byte slots
still fit the existing reserved SPI bank. Flash is 60,942 / 61,440 (498 free).
Both full builds are byte-identical. All 3,676 preceding normal facing canvases
and 484 green canvases are preserved. Profiles remain 59.813 walking/idle and
57.746 combat draws/s, with zero video misses or audio underflows. Deploy only
the padded UZE with its attached 38,360,042-byte dependency=MK.ALL payload.

The source hook also resolves the old 8882 label: writes at 139D4/139EC update
A1+14h, with A1=FF886E, the P2 controller structure. This is a controller hold
age derived from video time, not a global game-update clock. Its sampled
changes correlate with controller polling and can lag other work in the same
main-loop iteration. The 70 wider damage-calendar differences from the prior
audit remain open. This lifetime fix does not implement a global freeze or
claim complete source scheduling parity.

Preserve torpedo-pending-opt/baseline/ (83975bf1), both pending source-reference
and source-audit JSONs, the scheduler trace and its two capture manifests.
Reproduce the source with probe_torpedo_scheduler.py and
probe_torpedo_pending.py; audit_torpedo_pending_source.py validates the writes,
core hashes and intervention results. build_reference_trace.py rebuilds the
fully supplied observation core separately. The regular build plus
check_torpedo_pending.py checks the AVR change.

The row-damage test's private recorder now occupies unused fixture padding,
with only the overlay entry redirected by a JMP. This preserves neighboring
shared assembly helpers across linker layouts. It boots the production ROM
until the API is ready, then loads the fixture paused. The production renderer
and the RowDamage function under test are unchanged. The movement and clipping
fixtures likewise boot production before loading their main trampolines
paused; test-call registers are supplied only after the API connects.

## General queued health and blocked strikes - 2026-12-17

Measured grounded strikes, diagonal/vertical kicks, ordinary projectiles and
verified rushes now enqueue native HP instead of applying their entire damage
at contact. Paired throws feed the same queue. `mk_pending_damage[2]` contains
two independent 16-bit counts. `ExtendedContacts` only detects/applies contact;
`CombatContacts` then calls `DamageStep` once, after both fighter processes.
Repeating contact detection does not drain health twice. The existing torpedo
byte clocks retain the selected canonical pause positions.

Lethal reactions use applied plus queued damage, matching native `$4984`.
Round resolution waits for the actual meter to reach zero. Pending damage
survives recovery changes and continues counting down after HP reaches zero;
a new round clears both queues. This also installs native chip for ordinary
blocked punches, kicks, uppercuts, roundhouses and proximity strikes. Cage's
unblockable crouching HK is excluded from the chip table.

The new gate covers 364 real-input source trials (292 connected), another 84
proximity trials, 96 AVR health/count cases, 276 blocked-strike slot/facing
cases, 120 corrected field replays and accumulation of 150 pending native HP.
Attempt labels in source probes describe inputs; misses and unconfirmed move
recognition are not accepted as proof of a move's behavior. Native enqueue at
`$4980`, drain at `$49E4`, HP write at `$49F2` and the preceding lethal decision
are independently audited. The extended host observer matches 450 complete
native save states, excluding only 56 declared host-pointer fields.

All 62 emulator regressions pass. Two isolated complete rebuilds reproduce the
candidate and payload byte for byte. Flash is 61,366 / 61,440 bytes, static SRAM
3,756, stack headroom 340 and rollback 209 bytes in each of eight existing
512-byte slots. `MK.ALL` equals the preceding 7cd07d2a payload exactly; every
preceding drawing and encoded audio clip is retained. Current profiles are
59.813 walk/idle and 56.794 combat draws/s, with no video misses or audio
underflows. Physical testing remains assigned to the user; see
`HARDWARE_CHECKS.md`.

This is queue semantics and selected-calendar coverage, not a reproduction of
the original cooperative scheduler. Seventy of the 216 wider torpedo calendars
still differ. Air-punch placeholders, authored boss damage paths and other
unmeasured contacts still need native queue/rule conversion.

New source-only evidence, not installed gameplay in this candidate:

- Sonya square wave now activates with Forward, then continuously held Back
  while pressing punch. In 120 trials it misses standing targets and deals
  21 native HP on the connected jumping-target cases. The prepared canonical
  miss has 61 fields, 32 descriptors and 23,988 new image bytes; it is not yet
  allocated or integrated. The source fixture opponent is Sub-Zero.
- Sonya's Down + punch + low-kick command is captured in 108 cases. Connected
  full-health cases deal 30 native HP. Its first damage field is substantially
  later than the grab begins; HP changes alone must not label grab contact.
- 420 same-character simultaneous-input trials record ordering, proximity and
  interruption contexts. No case damages both fighters. Character poses,
  geometry and process timing still need comparison before changing collision
  order; a fixed player-priority rule alone is not proven by these trials.
- Sound arbitration captures reproduce 1,100 complete native states and all
  3,768,040 audio bytes. They expose shared PCM replacement/priority behavior
  that the port's player lanes have not yet been matched against. Empirical
  PCM pitch fits are preliminary, not runtime parity claims.

Reproduce with `probe_damage_queues.py`, the same command with `--close-only`,
`probe_extended_reference.py`, `audit_damage_queues.py`, the build and
`check_damage_queues.py`. `check_damage_queue_idempotence.py` rebuilds twice in
an isolated tree. `build_reference_trace.py --extended` rebuilds the fully
supplied optional observer from its source archive. Preserve
`damage-queues-opt/baseline` and all new native capture/reference files.

## Evidence and limits

| Area | Current evidence | Still needed |
| --- | --- | --- |
| Sweep, uppercut, knee and diagonal-kick victim art | Binary-directory comparison checks 398 sweep fields, 1,226 uppercut/knee fields and 477 diagonal-kick fields, both facings, against the native extraction | Wider scenarios including lethal terminal poses, interruptions, airborne victims and morphs |
| Idle/walk art | All 386 facing canvases equal the pre-packing originals | No new fidelity claim about the original extraction |
| Asset preservation | All 1,731 preceding poses (3,462 facing canvases) and 462 green canvases preserved; 1,041 unrelated resident canvases equal the earlier recovery baseline. Earlier 17 obsolete Raiden snapshots remain retired. Bytes outside proven bitmap/free spans and retired tables are preserved; other asset files remain unchanged except the rebuilt Reptile bank | Keep this check when changing allocation |
| Sub-Zero slide | 1,221 source fields / 2,442 facing canvases checked through the packed binary; AVR timeline/contact/rollback tests cover both slots and facings | Source scheduler phases, interruptions, walls, airborne victims and sound equivalence |
| Raiden blocked torpedo | 126 legal-position source trials; 58 selected display fields / 116 facing canvases; 44-field recoil, both slots/facings, interruptions, walls, morphs, chip KOs and corrected replay | Full contact timing, absolute roots through startup and wider phase/position comparisons |
| Raiden missed torpedo | 30 legal source trials; selected 44-field/140.25-pixel miss, 88 facing canvases, corrected replay and eight real-jump rendered cases | Wider phase/position equivalence, full early-contact scheduling and source display/task scheduling |
| Raiden landed torpedo | 14 native normal/lethal timelines; 2,400 facing canvases; 56 AVR cases, 4,744 corrected replays, 28 rendered sequences, wall/interruption/KO/morph cases | Wider source phases, airborne and boss victims, contact scheduling, wider damage-clock phases and wider recoil phases |
| Raiden landed-hit attacker recoil | 14 source curves; 635 fields / 1,270 facing canvases; 56 AVR cases, 2,540 corrected replays and integrated/rendered carry-to-recoil transitions | Wider scheduler phases and contexts |
| Rush damage | Native total hit/chip values for six regular fighters; independent queued HP; both slots/facings, repeated blocks, morph hits, chip KOs and corrected replay | Wider video-field drain timing, Sonya runtime behavior, rush motion/recovery and victim animation |
| Recovery physics and sounds | Existing native-reference and rendered-emulator checks cover all seven regular fighters | Extend comparisons when new circumstances are implemented |
| Movement, strikes, throws, collision and match flow | Existing scenario regressions compare selected native traces and renderings | Full input/phase/position coverage; source scheduler equivalence |
| Drawing performance | Scripted combat 56.794 draws/s; walk/idle 59.813; zero video misses/audio underflows | Hardware measurements and broader worst-case coverage |
| Networking | In-process rollback plus real relay/direct socket regressions pass, including loss, stalls, rematch and disconnect | Physical clients remain untested |

Slide world deltas are checked relative to the post-contact origin. The current
startup/collision implementation is tested at the canonical 40-logical-pixel
starting gap; these checks do not establish absolute source/port root alignment
through startup at arbitrary gaps. Source process phases can shift contact by
one video field. This pass installs a selected field schedule, not the original
cooperative task scheduler.

`build/actors/native-sweep-pixels-checks.json` is the independent binary/pixel
check. `recovery-checks.json`, `recovery-render-checks.json`,
`reptile-checks.json`, `slide-recovery-checks.json`,
`slide-idempotence-checks.json`, `render-gameplay-profile.json` and `validation.json`
carry the ROM hash. Use only reports matching the candidate above.

## Open parity work, in order

1. Extend end-to-end comparisons of published frames and move transitions
   across input phases, positions, interruptions and morphs. Native pose-table
   and pixel checks do not establish complete display/task-scheduler equivalence.
2. Sonya's wave and leg grab are installed (see HANDOFF_LINUX.md for limits).
   Continue special-move scheduler cadence and recovery after hit, block and miss.
   This pass covers canonical grounded Sub-Zero slide timelines; other specials
   and slide context/phase differences remain.
   The rush audit records distinct hit/block/miss recoveries. Raiden now uses
   selected blocked recoil, the 44-field miss and normal/lethal grounded hit
   carry/recovery. Wider source phases, airborne/boss reactions, other rush
   transitions and wider native health-drain schedules remain to be implemented.
   Existing measured move windows do not prove global task-scheduler parity.
3. Match simultaneous-hit interruption and context-dependent collision
   geometry against the new 420-case source set. Continue sound placement/priority and pitch variants. Raiden's selected
   true-sweep secondary request 71 is now installed at contact +17. Wider
   source contexts and simultaneous-sound priority still need comparisons.
4. Replace remaining authored boss decisions/attack schedules with measured
   behavior, then compare complete rounds across seeds and input scripts.
5. Keep the complete current-ROM regression current and run physical-client
   checks before any requested release. Publication is a separate action.

## Rebuild and reproduce

On Linux set `UZEBOX_SDK` and `UZENET_FIRMWARE` to the local SDK and firmware.
The preserved native CUzeBox fixture is selected automatically; `MK_EMULATOR`
can override its path. The Linux reference
extractor and its pinned revision/build provenance are in `tools/vendor/`. Then:

```sh
python3 tools/build_actors.py
python3 tools/check_native_sweep_pixels.py
python3 tools/validate_actors.py --no-publish --workers 3
```

The build calls `pack_native_sweeps.generate`, `install_recovery_audio.generate`,
then `pack_native_recovery.generate`, `pack_native_jump_recovery.generate`, then
`install_slide_recovery.generate`, `install_rush_rules.generate`,
`install_torpedo_recoil.generate`, `install_torpedo_miss.generate`,
`compact_combat_bitmaps.generate`, `install_torpedo_hit.generate` and
`install_torpedo_hit_recoil.generate` and `install_torpedo_drain.generate`.
They perform the conversion once and rewrite
only the descriptor directory on subsequent builds. Reptile recoloring also
reuses its recorded inline addresses on rebuild; the allocation must not grow.
Preserve
`build/actors/parity-baseline/` for independent comparisons. Preserve the native
recovery captures and `recovery-baseline/` for re-extraction. Keep the
`native-recovery-milestone/` metadata/MK.DAT snapshot: the diagonal exporter uses
it to keep pose IDs and deduplication stable on repeated exports. Do not rerun the
legacy full-export chain over packed assets without restoring its expected
baseline; old installers deliberately target earlier layouts.

Preserve `special-timing-opt/baseline/` (the e036 ROM/assets/source snapshot)
and all `build/native-slide-victim-*` raw captures. The slide exporter uses this
immutable snapshot for stable IDs and image deduplication. The installer records
fragmented free spans; subsequent allocators must honor those spans instead of
assuming a single unused tail. Source world-X provenance is recorded in the
slide reference JSONs. Re-extraction order: `capture_slide_recovery.py`, the same
script with `--block`, `export_slide_recovery.py`, then the build. Installation
from the preserved baseline is a one-time conversion; normal rebuilds must be
byte-identical and must not consume more storage.

The incremental build installs rush damage rules from the preserved source
traces. To reproduce those traces run `python3 tools/probe_rush_timing.py` before
building. Preserve `build/native-rush-timing-*` provenance and the referenced
`build/strikes-*/final.state` inputs. The probe's final states contain its last
controlled whiff setup; use the original strikes snapshots for future captures.

Preserve `torpedo-opt/baseline/` (de6e7cd6), `native-torpedo-reference.json`,
`native-torpedo-complete-art.json` and `build/native-torpedo-*` raw captures.
To recapture: `probe_torpedo.py`, then `export_torpedo_recoil.py --include-startup`.
The exporter reads the immutable baseline to keep IDs and aliases stable.
`check_torpedo_recoil.py` validates the linked directory, source pixels, world
trajectory, interruptions and replay. `sprite_storage.py` tracks explicit free
spans; allocators must not overwrite any live image, table or inline color span.

Preserve `torpedo-flight-opt/baseline/` (2207d595), the native miss reference/art
JSONs and `build/native-torpedo-miss-*`. Recapture with `probe_torpedo_miss.py`,
then run `export_torpedo_miss.py` against that immutable baseline. Use
`check_torpedo_miss.py` for binary/storage, trajectory and corrected simulation
checks. `check_recovery_render.py --miss-only` runs the targeted visual checks
in a separate fixture/report; the full release regression still runs all prior
recovery cases. The miss installer never retires a preceding live image.
