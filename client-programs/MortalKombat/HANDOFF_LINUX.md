# Faster loading and smaller ROM file - 2026-12-18 (current candidate)

`build/actors/MORTALK1.UZE`, SHA-256
`440c3c664e63fd44dab238b2a0d087923ef722efe5e6cffe37841484f9462cad`, 36,367,574 bytes (was
38,431,958). Flash 61,280 of 61,440 (160 free); static SRAM 3,765 (331 stack headroom).
Gameplay code is unchanged; SPI RAM after boot and after real match loads is byte-identical to
the previous loader (boot and matchups 0-6, 5-5, 8-3, endurance 0-1 ladder 7).

- `LoadCopy()` (loading.inc) reads whole 512-byte sectors into the actors' `bounds` array, which
  the loading screen does not use, instead of 128-byte pieces that each re-read the full sector
  from the card. `Loading()` clears `valid[]` afterwards so the next frame redraws in full.
- The disk driver (`tools/stream_diskio.py`) keeps one cached sector (also in `bounds`) for
  partial reads while `Loading()` runs, so FAT chain walks and directory reads stop costing a card
  command each. Fragmented files still work: checked natively with the generated pff.c/driver on
  a FAT16 image whose file was split into 1,411 scattered pieces (21,036 random reads identical).
- The progress bar divides once per copy instead of once per 128 bytes.
- `tools/pack_fatal_runtime.py` shares identical fatality sectors at 512 bytes instead of 4 KiB
  (`BLOCK`), 2.06 MB smaller. `pose_preservation.compare_pack` now compares throw records and
  every rebuilt fatality bundle instead of raw pack bytes.

Load times in cuzebox (full speed): boot 13.8 -> 3.8 s; match loads 0-6 19.1 -> 6.9 s,
5-5 15.8 -> 5.6 s, 8-3 26.7 -> 9.2 s, endurance 26.9 -> 10.8 s.
Not done: reading by sector number for a file stored in one piece (with FAT fallback) needed
about 310 more bytes than were free; the FAT cache gives nearly the same time. Multi-sector reads
(CMD18) were left for later.

# Engine speed-ups and smaller pause code - 2026-12-18

`build/actors/MORTALK1.UZE`, SHA-256
`391543a1e978b4632dca463dca37603ec4e94e84cee2569bb98579b84285a818`. Flash 61,006 of 61,440
(434 free). Gameplay output is unchanged; only engine code changed:

- `Row()` (main.c): the direct-row bit comes from an 8-byte table and the buffer pointer from a
  compare, instead of shift loops on every row. 2.2k cycles/frame faster, 10 bytes smaller.
- `RowOverlay()` (main.c): projectile/blood bounds go through a new `EffectBounds()` helper only
  when either is active, so the common row has no stack frame. About 1k cycles/frame faster,
  24 bytes larger.
- `PauseDraw()` (pause.inc): selection/cursor tests hoisted out of the pixel loop and the source
  bitmap walked with a moving mask. Same pixels (checked against the old loop on 20,000 random
  rows), 72 bytes smaller.

Tried and dropped: a fast "refill needed?" test in AudioService and an inlined TimeForRow cost
72-110 bytes and gave no measurable frame rate; both only run while the loop waits for the raster.
Profile: 60.06 walk/idle, 57.15 combat draws/s (was 59.81 / 56.48), 0 missed, 0 underflows.

# Flash savings - 2026-12-17

`build/actors/MORTALK1.UZE`, SHA-256
`235b18593c852d625bc0c1af3abb18d39be13ba7f0d1c5cc7df49e02bb9c48ef`. Flash 61,064 of 61,440
(376 free, was 82). Game logic and data are unchanged; only `noinline` / `always_inline` on 19
static functions differ from ab2cfb9d (chosen by measuring each against a rebuild):

- Kept as one shared copy: MechanicsStep, Load, LoadFatalCache, SpearHand, FatalityInput,
  ReadEnding, BossPose, CpuStep, RetainedOffset, AudioStop, WorldSetup, FatalityPrepare, RoundCue.
- Copied inline: RoundStep, CampaignComplete, DamageStep, AirAttack, MovementInput, Expose.

Do not inline BannerBlit, BloodBlit or ProjectileBlit: it saves 182 more bytes but combat drops
from 56.48 to 55.54 draws/s. Functions the checks call by symbol (CombatContacts, SkillPose,
TorpedoCarryStep, AudioAnnouncer) stay out of line. Profile: 59.81 walk/idle, 56.48 combat
draws/s, 0 missed, 0 underflows (identical to ab2cfb9d).

# Genesis timing, single hits and sound - 2026-12-17

`build/actors/MORTALK1.UZE`, SHA-256
`ab2cfb9d675339f04c312d39c98cba13b17888cba2d36628f38e828ffa9e9de9`. This supersedes
e600aaca below.

- **Shots and rushes** follow captures of every fighter at five distances against
  standing, ducking, blocking and jumping opponents (`native-special-matrix.json`).
  Release, speed, reach, victim falls and recoveries come from
  `native-rush-timelines.json`; `install_rush_timelines.py` writes the tables.
  Liu Kang's flying kick has three more native drawings.
- **Simultaneous hits:** native duels never trade. On the same field player 1's
  strike lands and player 2's is dropped (`check_simultaneous_hits.py`, 420 native
  duels). Two projectiles can still hit on the same field.
- **Sound:** combat sounds share one voice and the newest wins, as on the Genesis.
  Its priority table never blocks anything in the captures, because each start is
  preceded by a stop. The announcer and music keep their own protection. All seven
  fighters now scream after an uppercut, at their own pitch
  (`export_uppercut_screams.py`, `native-uppercut-pitch.json`). Cast sounds start
  on the native field. Sub-Zero's slide sound was cut from 5 s to 1.35 s to make
  room in SPI RAM.
- Flash 61,358 / 61,440 (82 free). SRAM 3,759 (337 spare). Rollback 209 unchanged.
- All 66 checks pass, including the new `check_special_matrix.py` and
  `check_simultaneous_hits.py`. Profiles: 59.813 walk/idle and 56.477 combat
  draws/s, no missed frames or audio underflows.
- Expectations changed on purpose: torpedo_miss, torpedo_hit, torpedo_drain,
  torpedo_recoil, torpedo_partial, rush_damage, combat_sound, dynamics, teleport,
  close_special, rounds, ring, presentation_fixes, recovery, recovery_audio and
  audio_cues. `cpu_behaviour` allows Goro one more attack against repeated jabs;
  the count varies 6-9 with the timing of the jabs, before and after this change.
  `audio_menu` reads the game's output register, not the emulator's playback scope.
- Known limits: 12 of 288 cases differ in hit or miss, all against jumping
  opponents. Against a blocking or ducking opponent timing can differ by 8-11
  fields, because the Genesis slows down less there. Liu Kang's blocked kick ends
  about 9 fields early. Scorpion's extra turn after a long teleport (about 8 fields)
  is not modelled. The second native voice during an uppercut fall (ids 26 and 83)
  is not included.
- Rebuilding after changing the rush exporter: first restore MK.DAT and assets.json
  from `build/actors/rush-timelines-baseline`.

# CPU opponents - 2026-12-17 (previous candidate)

`build/actors/MORTALK1.UZE`, SHA-256
`e600aacabad8e669240da3cc2dc6d0387ac48bc828aff7d08b90ece9e48940c8`. This supersedes
b3c8c60d below.

- Goro, Shang Tsung and the ordinary CPU fighters follow decisions, timing and
  damage measured from Genesis captures (`build/goro-timeline`, `build/regular-cpu`,
  `native-regular-cpu.json`). Goro decides after every squeeze whether to let go.
- Flash 60,954 / 61,440 (486 free). SRAM 3,759 (337 spare). Rollback 209 unchanged.
- All 64 checks pass, including the new `check_cpu_behaviour.py`. Profiles: 59.813
  walk/idle and 56.794 combat draws/s, no missed frames or audio underflows.
- Expectations changed on purpose, because the rules did: Goro damage in
  `check_sweeps.py`, Goro grab sounds in `check_combat_sound.py`, the Shang morph
  trigger in `check_reported_issues.py`. The drift assertion in
  `check_boss_moves.py` now allows for camera movement.
- Known limits: pauses during Goro's leap are averaged and a slow leap lands 1-2
  fields early. Goro does not guard punches while walking. Shang's shape change is
  instant. Not measured: how ordinary CPU fighters react to projectiles, and the
  rare native 10e move. Easy and hard settings are the port's own. Near a wall,
  victims land closer than on the Genesis.

# Sonya square wave and leg grab - 2026-12-17 (previous candidate)

`build/actors/MORTALK1.UZE`, SHA-256
`b3c8c60db85d5ff917ba4d6b28911aed13036e77b7ef701f2e8c47ef8f35f5c1`. This supersedes
732b6d9b below.

- Sonya's square wave and leg grab use native art, damage (21 and 30 of 120) and
  measured timelines. The wave misses a standing opponent and hits an airborne one.
- `probe_sonya_leggrab_art.py`, `export_sonya_moves.py` and `install_sonya_moves.py`
  build the art; `check_sonya_moves.py` compares it with the captures. Existing
  drawings are unchanged (`pose_preservation.py`, `allow_sonya_moves`).
- Simulation variables no interrupt touches are no longer `volatile` (-914 bytes).
  Interrupt-shared variables, diagnostics and loader state still are.
- Flash 60,550 / 61,440 (890 free). SRAM 3,756 and rollback 209 unchanged.
- All 63 checks pass. Profiles: 59.813 walk/idle and 56.794 combat draws/s, no
  missed frames or audio underflows.
- Known limits: contact/ready timing is within 2 fields; the wave victim's rise can
  be up to 4 fields early. The wave's minimum reach is an estimate between measured
  9 and 18 source pixels. Raiden's rise after the wave starts mid-way. Bosses still
  take the old leg-grab path.
- Network/rollback checks need `UZENET_FIRMWARE` pointing at `custom-firmware`.
- Work copy with scripts and logs: `../MortalKombat-work`.

# Flash space pass - 2026-12-17 (previous candidate)

`build/actors/MORTALK1.UZE`, SHA-256
`732b6d9b93f9f1e16d23bc0266007e538d311c2705e6be85d486290a0f7d89d3`. This supersedes
the ab799dfc candidate described below; gameplay rules and MK.ALL are unchanged.

- Flash 60,670 / 61,440 (770 free, was 74). SRAM 3,756 and rollback 209 unchanged.
- `SIZE_FLAGS` in `tools/build_actors.py` adds six measured compiler options.
- `loading.inc` reads its fixed transfers from one descriptor table (`load_items`).
- `TableRead` (main.c) uses 16-bit offsets for tables inside one SPI bank. A static
  assertion on each table's extent fails the build if repacking crosses a bank.
- All 62 regression checks pass. Profiles: 59.813 walk/idle and 56.477 combat
  draws/s (was 56.794), with no missed frames or audio underflows.
- Pre-change copy: `../MortalKombat-backup-20261217`.

# Current status - 2026-12-17

Active Linux project: `/home/datastream/dev/uzenet-master/client-programs/MortalKombat`.
Verified local candidate: `build/actors/MORTALK1.UZE`, SHA-256 `ab799dfc086138800acfdb1cdf2cde2dddfea8a2e39c77f342bf565b83494a84`.
All 62 emulator regressions pass and two isolated complete rebuilds are byte-identical.
The published default is unchanged. The broad user goal is still active: finish all
remaining gameplay parity work, not just the next narrow milestone.

The latest change generalizes native pending health into `mk_pending_damage[2]`
(two u16 counts). `ExtendedContacts` is pure contact detection; `CombatContacts`
calls it, drains health once and resolves actual meter KOs. Lethal reaction
selection includes pending damage. Normal blocked strikes now have measured
chip. Native torpedo canonical pause clocks remain separate. SRAM 3756,
headroom 340, rollback 209, flash 61366 (74 free). MK.ALL is byte-identical to
7cd07d2a. Drawing profiles: 59.813 walk/idle and 56.794 combat; no misses or
underflows. Read the new section in GAMEPLAY_PARITY.md for exact scope.

New checks cover 364 + 84 source input trials, 96 AVR queue cases, 276 blocked
strike cases, 120 corrected replays and 150-HP accumulation/reset. The source
observer verifies 450 full save states (only 56 explicit host pointers excluded).
Its complete modified source/dependencies/licenses are archived alongside the
binary. `check_damage_queue_idempotence.py` rebuilds in an isolated tree, so it
is safe while other fixtures use the production candidate. Never rebuild the
live output or edit C while those fixtures run. Preserve CRLF in actor C.

Source-only progress beyond this candidate: Sonya wave accepted with a
continuous Back hold; 120 trials, airborne hits 21 HP, standing-target misses.
Its prepared miss art needs 23988 new bitmap bytes, beyond the currently free
2944 packed bytes; it is not installed. Down + punch + low-kick leg grab has
108 source trials and 30 HP on connected full-health cases. First health loss
is late in the paired animation; do not equate it with grab contact. Both use
Sonya/Sub-Zero source fixtures. Native simultaneous-input data has 420
same-character cases with no two-sided damage, but proximity/geometry and
process timing vary. Do not implement a fixed priority rule without comparing
those contexts. Audio arbitration reproduces 1100 complete source states and
3768040 audio bytes. PCM pitch fits are preliminary and not installed.

Next work needs flash/asset space before substantial Sonya or scheduler code.
A possible direction is lossless single-facing sprite storage with runtime
mirroring and moving small fighter-rule constants into a derived SPI cache;
this is a proposal, not implemented. Preserve every current canvas and verify
rendering/rollback if changing either layout. Continue the 70 wider torpedo
calendar differences, other special contexts, measured boss AI/attack damage,
audio priority/pitch and complete rounds. Hardware verification is assigned
to the user (they explicitly chose to test it); see HARDWARE_CHECKS.md. No
physical units were connected here. Do not ask that question again.

## Previous milestone - independent torpedo ledger (7cd07d2a)

The latest gameplay pass moves pending torpedo HP out of mk_stun/punch_queue
into mk_torpedo_drain[2]. Native pending health (CAB8) drains at 49DA regardless
of victim process state. Six controlled source WRAM suspension/replacement
cases confirm this; the observation core matches 165 complete native states
with only 56 declared host-pointer fields excluded. Both original and patched
core hashes, complete source and license/dependency files are retained.

The ledger packs remaining HP into five bits and canonical pause progress into
three. It survives victim state changes; freeze/spear timers and punch choices
remain independent. CombatReset clears it. SRAM is 3752, headroom 344,
rollback 205 (all eight existing slots), flash 60942 with 498 free. Asset bytes
are identical to 83975bf1. Two full builds reproduce exactly. The new gate
covers 192 replacement cases, 5760 corrected replays and four round resets.
Preserve torpedo-pending-opt/baseline and the pending/scheduler source evidence.
Read the newest parity section for reproduction and remaining scope.

The observed 8882 counter is now identified: controller P2 hold age at
A1+14h, A1=FF886E, written by 139D4/139EC. It is not a global simulation clock.
The prior 70 wider calendar differences remain open. Do not infer a global
freeze or a fixed facing delay from the old sampled counter.

The compact ledger has a five-bit remaining count and is specific to a single
torpedo's 22 pending HP. General queued damage accumulation needs a wider count
or a different representation. The host trace can now observe other contacts'
CAB8 writes and KO decisions directly; verify those before extending the queue.

The preceding work is a source-clock audit; the playable UZE is unchanged. It
captures 216 native trials across seven fighters, two facings, four start
phases, HP 1/12/120 and additional Sub-Zero roots. audit_torpedo_clock.py checks
the saved D5 carry counter (32 updates), 75 paused carry fields, 147 timed and
69 early releases with counter time remaining. All 21 preceding canonical traces reproduce.
The current fixed damage calendars match 146/216 schedules; the remaining 70
are recorded explicitly and are not a passing runtime-parity claim. Repeating
all 216 source trials reproduces every recorded value. This audit is separate
from the 60 existing gameplay regression gates.

Do not treat RAM 8882 as a proven global simulation clock. It resets during
startup, and 62 recovery fields show partial updates before it changes. The
new capture records counter_8882 by address and the actual saved process
D5/D7 separately. Some facing differences are early wall exits: changing
initial roots changes the direction that exhausts room first. Read the new
parity audit section before implementing a scheduler or fixed facing delay.
Preserve native-torpedo-clock-reference/audit/repeat JSONs and all seven
native-torpedo-clock capture manifests. Probe and audit tools reproduce them.

The preceding gameplay pass adds the measured Sub-Zero lethal carry/recovery variant for
initial native HP 9-23. It uses victim step 12, private row 22/mode 10 and
recoil marker 143; ReadRecovery maps mode 11 to that row for both initial
header loading and subsequent poses. Carry/damage guards accept steps 10-12.
All 100 health/slot/facing cases, 1,276 boundary corrected replays and eight
partial-health wall/owner-interruption cases pass.
Four descriptor aliases preserve every old canvas; no new bitmap payload.
The first old recoil table moves intact to extend the pose directory. Final
flash is 60,952 (488 free), SRAM 3,750, snapshot 203, free sprite bytes 2,944.
The full build repeats identically. Preserve torpedo-partial-opt/baseline and
native-torpedo-victim-sub-zero-partial captures. Read the new parity section
for exact scope: canonical mirrored motion is installed, while source facing
and process-scheduler differences remain open.

The preceding audio pass installs Raiden's secondary true-sweep recovery PCM request 71
at contact +17 (runtime 64), preserving the primary impact at +4. Only one sound
nibble in MK.DAT changes. All 64 prior encoded clips and all 1,834 normal / 242
green pose canvases are preserved. Flash, SRAM and rollback remain 61,432,
3,750 and 203 bytes. The full build is byte-identical when repeated.

Keep `recovery-audio-opt/baseline/` (4769034e). Reproduce the cue manifest with
`export_recovery_audio.py`, then the audio bank with
`export_audio.py --preserve-existing`; the flag verifies unchanged source hashes
and trim metadata before retaining encoded clips. Jump-male (45) now lives in
permanent resident audio. The cue bank starts at 2747392 and ends at 2796470,
clear of the four-slot endurance throw cache and PUNCH_EXTRA. Stage music and
world storage move up 1024 bytes; the largest precomposed arena now ends exactly
at scene-cache base 3981312. Recheck this bound before further audio/arena growth.
New checks cover eight slot/facing/morph cases, 488 corrected replays and 12
interruptions; the 58-check suite also verifies audio after all endurance/hidden
fighter loads. Torpedo health-drain cadence and wider source phases remain open.

The latest mechanical pass adds the real damage clock: first native HP at
contact, then the remaining 22 over the captured canonical field schedule.
Partial-health KOs now happen when the meter actually reaches 100 damage.
All 175 canonical source HP cases (seven fighters, HP 1-24 and 120), 217 AVR
configurations, 728 corrected replays and 28 edge/morph/interrupt cases are gated.
Damage continues after owner interruption and wall release; victim replacement
and round reset cancel it. Each victim reuses mk_stun/punch_queue; no new state. Two simultaneous-torpedo
cases guard against overwriting either pending damage process. Four
simultaneous-punch cases preserve high/low-punch blood behavior; airborne and
input-buffer cases protect pause timing from unrelated field changes.
All embedded asset bytes equal the 4642eeae baseline. Existing art/motion tables
stay unchanged, so partial-health movement phases are not claimed exact.

The pause mask must not share launch_dx (airborne fallback physics writes it)
or punch_low (a simultaneous punch still needs its high/low blood subtype).
It uses punch_queue instead: ExtendedInput clears its age during ACT_FALL,
so that choice byte is unused until the reaction finishes. The dedicated
regressions cover airborne fallback, held attacks and simultaneous punches.

Preserve torpedo-drain-opt/baseline and the new source reference/provenance.
`probe_torpedo_drain.py` recaptures real inputs; `check_torpedo_drain.py` checks
source calendars. Source edge/owner-interruption calendars have extra pauses;
current tests establish ongoing damage and totals for those contexts, not exact
field timing. Wider source phases and simultaneous KOs remain open.

GCC -fno-move-loop-invariants saves 788 bytes before new logic; it must remain in
both compile/link flags. Moving AudioAnnouncer out of pre-mixer helpers avoids 512 bytes of padding.
Final flash is 60968 (472 free), SRAM 3750, snapshot 203.
Walking/idle stays 59.813 draws/s; scripted combat improves to 58.064, no misses.
The 59-check suite and repeated full build cover the current UZE above.

The exploratory `probe_sonya_square_wave.py` and its command-reference JSON did
not establish a special action or damage for five input variants. Sonya remains
unverified; do not install rules from those negative observations.

The preceding pass installs 14 landed-hit attacker recoil curves: normal lengths
47/48/47/46/47/46/46 by victim, lethal lengths 44. All 635 source fields and
1,270 facing canvases are checked. Preserve `torpedo-hit-recoil-opt/baseline/`
(25ecd894), `native-torpedo-hit-recoil-art.json` and the existing victim captures.
The exporter reads that immutable 1,817-pose baseline; current count is 1,834.

The carry header's former spare byte now holds marker 129-142. Marker minus
121 selects private recovery rows 8-21; marker 128 selects row 7, an alias of the
unchanged blocked curve. All other live directory entries remain unchanged.
No SRAM/rollback fields were added. Flash is 61,432/61,440 (eight bytes free),
SRAM 3,750, rollback 203 bytes. Reptile is 269,758 plus 23,332 inline bytes;
recorded free storage is 3,316 bytes. Existing 3,634 normal facing canvases and
484 green canvases remain exact. The 57-check suite includes 56 new recoil
configurations and 2,540 corrected field replays. The new installer is idempotent.

Keep `.progmem.gcc.mk_helpers` alignment under scrutiny. Boolean high-bit
normalization can waste AVR instructions; the recoil predicate returns a
nonzero byte mask, and callers use it as a condition. Avoid changing C source
while tests run: source bytes participate in compatibility hashing. Preserve
CRLF. Do not rebuild against a ROM while fixtures have it open or hardlinked.

The preceding pass installs normal/lethal landed-torpedo victim timelines for all
seven regular fighters, captured paired world movement, stage-wall exits and
attacker recoil after release. FINISH waits until Raiden lands. Existing paired
throw globals store the carry header and cursor; rollback stays 203 bytes and
SRAM 3,750. Flash is 61,424/61,440. There are 1,817 poses and 13,998 bytes of
recorded free storage. Reptile is 269,690 bytes plus 23,332 inline image bytes.
Lossless bitmap trimming/dedup preserves all 3,462 preceding normal and 462
green facing canvases. Idle, dizzy and mechanics lookups moved unchanged to
shared SPI; arena phase values are packed into two bits. The 56-check suite
includes 56 hit configurations, 4,744 corrected replays and 28 rendered cases.

Preserve `torpedo-hit-opt/baseline/` (9f7d65f7), `torpedo-hit-opt/packed/`, hit
art/reference JSONs and all `build/native-torpedo-victim-*` captures. Export
against the optimized 1,731-pose inputs, not current 1,817-pose assets. Source
capture accepts `--lethal`; normal and lethal canonical cases are installed.
Do not claim full parity: other source phases, airborne/boss victims, contact
scheduling, health-drain cadence, simultaneous hits and complete source display
cadence remain open. The later attacker-recoil pass above supersedes blocked-curve reuse after hits.
Inspect actual ELF alignment/size before moving helpers: there are only 16
flash bytes free, and a small pre-mixer change can add 512 padding bytes.

The preceding pass installs the selected 44-field Raiden missed torpedo: 33
forward steps, seven stopped upright-return fields, and opponent-facing
recovery. Preserve `torpedo-flight-opt/baseline/` and its raw captures. Its former
64-field regular landed-hit fallback is superseded by this pass.

The preceding pass installs Raiden's selected 44-field blocked-torpedo backflip and
14 native startup fields from 126 legal-position source trials. The first
active field is stationary; the previous contact window is retained. New art uses 38 descriptors
(30 payloads/eight aliases), replacing 17 unused old rush snapshots and reclaiming
an obsolete descriptor directory. Walk lookup bytes moved unchanged to shared
SPI storage. Flash is 61,002/61,440; SRAM remains 3,750 and rollback 203 bytes.
Preserve `torpedo-opt/baseline/`, torpedo reference/art JSONs and
`build/native-torpedo-*` raw captures. At that milestone, hit carry, miss termination and victim
animation were approximate and the generic unblocked action lasted 64 fields.
The new rollback, interruption, wall/morph and render checks are described in
GAMEPLAY_PARITY.md. Do not claim full scheduler or full torpedo parity.

The preceding pass corrects blocked rush chip for five fighters and Liu Kang's
flying-kick hit damage from controlled source observations. Sub-Zero slide chip
is preserved. No graphics/audio payload bytes, SRAM fields or rollback fields
changed. See the rush damage section of GAMEPLAY_PARITY.md for measured amounts,
checks and remaining recovery/health-drain work. Preserve
`rush-timing-opt/baseline/`, rush timing JSONs and new capture provenance.

The earlier pass adds canonical Sub-Zero slide startup/miss motion, normal/lethal victim
flight and artwork, and per-victim attacker recovery (28 timelines). It also
corrects one camera-contaminated Kano diagonal-kick displacement. The preceding
candidate used 61,404/61,440 flash bytes; SRAM stays 3,750; rollback fields are unchanged. Preserve
`special-timing-opt/baseline/`, new slide references/captures, the earlier native
recovery milestones, and vendor tools. The build retains one padded UZE via
packrom dependency support. No separate SD files are required.

Set `UZEBOX_SDK=/home/datastream/dev/uzebox-master` and
`UZENET_FIRMWARE=/home/datastream/dev/uzenet-master/custom-firmware` when running
from any scratch copy. The active project's normal default firmware path works,
but copied scratch roots need these explicit values. Do not rebuild a ROM while
its emulator checks are running; fixture ROMs can be hardlinks.

Linux build, pinned native reference extraction, fixture launchers and relay /
direct socket checks work. The historical portability TODOs below are superseded.
Remaining work covers wider phase/position/context comparisons, other special
scheduling, sound placement, authored boss behavior and physical clients.

The handoff below records the earlier starting point.

# Mortal Kombat development handoff, 2026-11-01

## Start here

The active project is **this Uzenet copy**:
`C:/uzenet-master/client-programs/MortalKombat`.
The chat's old working directory, `C:/uzebox-master/demos/MortalKombat`, is
the older standalone copy. Do not resume development there by accident.

The user is moving to a faster Linux machine. Their continuing goal is scaled
gameplay and SFX parity with the supplied reference, while keeping drawing at
least 30 updates/sec and using as much of SFA2's rendering/rollback approach as
possible. Preserve Uzenet on the title and the current game-speed model.
No hardware is connected; test emulator/local networking. The current work is
**local and unpublished**. The latest request is a handoff, not deployment.

There is no clean git checkpoint to rely on: the enclosing checkout reports
nearly everything untracked. Copy the working files themselves. Crucially,
`.gitignore` excludes `build/`, `assets/*.md`, and emulator/UZE binaries.
A normal git clone or source-only transfer will omit essential inputs.

## What to transfer

- This complete game directory: `actor_video/`, `tools/`, `assets/`, `build/`,
  `default/`, README and this file. Keep generated assets and reference JSONs.
  Rebuilding from the existing generated assets is the quickest restart.
- `build/actors/sweep-recovery-opt/baseline/` is the immutable pre-change
  checkpoint used by the new sweep installer and storage checks. Do not erase it.
- Keep `build/true-sweep-recovery-*`, `build/combat-*-inputs.json`,
  `build/actors/audio-cues-opt/`, and the other existing capture/reference files
  if re-extraction will be needed. Captures can be large.
- The Uzebox SDK/kernel presently at `C:/uzebox-master`.
- The Uzenet firmware at `C:/uzenet-master/custom-firmware` and SFA2 reference at
  `C:/uzebox-master/demos/SFA2` (also inspect the Uzenet `client-programs/SFA2`
  copy when working on networking).
- A native Linux build of the customized Cuzebox emulator, or its source.
  The existing Windows binary is `default/cuzebox-sfa2.exe`; regressions depend
  on its API, SPI RAM, audio/debug support and SFA rendering extensions.

The file matching `assets/*.md` is the **binary Genesis reference ROM**, not
Markdown. Do not edit it as text. Reference: supplied enhanced Genesis v2.6,
SHA-256 `666f6c9e28cc04e5903bdc6b3f4872a3ffe62029edd7f713c3ab56cf245fb3f5`.
This is not a claim of verified arcade-board parity.

## Current build

`build/actors/MORTALK1.UZE`, SHA-256:
`a029cd86ed86c9653390b75bef3ea26a933cfbad46d6af603ae8770a8416f05f`

- Flash: **61,404 / 61,440 bytes**, only 36 bytes free.
- Static SRAM: **3,749 bytes**, nominal stack headroom 347 bytes.
- Attached assets: **38,346,066 bytes**, +1,432 from baseline.
- Uzenet enabled; SFA2 UART v4 rollback, four predicted fields, eight snapshots,
  **203 bytes/snapshot**. No new SRAM or snapshot state in this pass.
- Single-plane SFA-style background is the default. Intro disabled.
- See `build/actors/build.json`, `MK.elf`, `MK.sym`, `MK.map`, `MK.lss`.

Baseline ROM SHA-256:
`5635c475d21b87017c45f8a58b47751b7bb590ffa6965b41ebce98142e03e83f`.
The final current-ROM profile passed: scripted combat drawing **57.433
updates/sec**, walk/idle **59.813**, with no missed deadlines or audio
underflows. These rates match the baseline under this script. See
`build/actors/render-gameplay-profile.json` and the handoff status snapshot.
These are emulated AVR cycle measurements of completed drawing publications,
not hardware measurements or just vsync counts.

The public server is still the previous build 8. Nothing in this sweep pass has
been uploaded. Existing release tooling has many mandatory gates; do not bypass
them or treat this handoff as release approval.

## This pass: true sweep recovery and sound

The preceding pass discovered that the old captures labeled "sweep" at a
40-source-pixel gap were actually **knees**, native action `$10f`. True sweeps
are captured at gap 56 using real P2 Back+Kick, native action `$106` checked.
Keep this distinction when measuring new behavior.

New captures/tools:

- `tools/capture_sweep_recovery.py` ->
  `build/actors/sweep-recovery-reference.json` (all seven selected P1 victims).
- `tools/export_sweep_recovery.py` -> `sweep-recovery-art.json`.
- `tools/install_sweep_recovery.py` -> four-mode SPI recovery directory,
  `recovery_assets.h`, `sweep-recovery-layout.json`, updated MK.DAT/assets.json.
- `tools/preview_sweep_recovery.py` -> comparison PNGs under
  `build/actors/sweep-recovery-opt/`.

Measured durations, in roster order Cage/Kano/Sub-Zero/Sonya/Raiden/Liu/Scorpion:
**53 / 60 / 51 / 51 / 61 / 71 / 51 native fields**.
Primary impact sound delays after contact:
**3 / 11 / 7 / 7 / 4 / 12 / 7 fields**.
Native impact IDs: **106 / 107 / 2 / 48 / 2 / 2 / 106**.
Runtime clip IDs: **62 / 63 / 61 / 58 / 61 / 61 / 62**.
All native relative world X and launch heights are zero. The port's old generic
four-pixel hit shove has been removed for sweeps. Lethal sweep floor boundaries
are `[30,38,41,22,29,39,41]`; sound occurs before those boundaries.

Grounded regular/morphed victims use `mk_skill_step=4`; unmorphed Goro/Tsung
and airborne victims retain their existing separate reactions. Immediate
generic impact audio is suppressed for the new sweep and existing knee
reactions, allowing the measured delayed event to play once. Sound scheduling
also passes through the existing silent rollback event mechanism.

**Artwork is still approximate.** The exact native sweep extraction needs
55 new drawings / 56,622 image bytes. Those pixels were not installed. This
pass reuses resident combat/recovery drawings with 50 descriptor aliases that
adjust sprite root offsets without copying image data. Native timing/root
motion is retained. Sparse-pixel matching initially chose crouches for flat
floor silhouettes; the installer was corrected to require resident floor art
for low horizontal native frames. Preview PNGs show the remaining differences.
Do not claim pixel-exact sweep animation. Raiden's additional native sound 71
at field 17 is also not integrated yet.

New sound recordings are matched against supplied native PCM:
native 2 -> `sfx/male/mk1-00213.mp3` (correlation .9981),
106 -> `mk1-00210.mp3` (.9463), 107 -> `mk1-00198.mp3` (.9501).
Sonya 48 reuses resident clip 58. `tools/export_sweep_audio.py` extends
`tools/audio_cues.json`; `tools/export_audio.py` now expects 19 cue entries,
15 recording matches, four directly sourced native PCM cues, and 64 total
audio records (five music + 59 effects). All 61 previous encoded streams are
byte-identical; three new clips + descriptor records add 3,704 audio bytes.

## Packing and performance details

- Four reaction modes now use a 168-byte SPI descriptor directory, seven
  fighters x four modes x `{u32 address,u8 length,u8 KO boundary}`.
- Uppercut/knee rows remain four bytes each. Diagonal jump-kick rows are now
  lossless three-byte `{pose11 | height5, signed dx}` records, 477 rows.
- Sweep uses a 32-byte pose dictionary plus one byte per field: low nibble
  dictionary index, high nibble sound ID offset from 57 (zero means no event).
- New/relocated reaction tables fit in retired non-image MK.DAT holes;
  845 bytes of that table space remain. Existing image payloads are unchanged.
- `cache_pause.py` omits the now-duplicate 1,908-byte JUMP_REACTION.DAT prefix
  and its padding, shrinking FRONT.DAT by 2,266 bytes.
- Audio cue slot is 2,750,336, size 46,926, end 2,797,262. Punch cache begins
  at 2,797,266: **only four bytes of guard**. Preserve all placement assertions.
- `compact_walk.py` losslessly run-length packs the 868 walk lookup fields to
  604 bytes; `WalkPose` scans runs from PROGMEM. This freed flash and alignment
  padding needed by the new recovery code. Existing helper functions were
  moved into `.progmem.gcc.mk_helpers` alignment space without logic changes.
- `precolor_reptile.py` resolves descriptor aliases to their source precolored
  image addresses. Runtime recoloring was not reintroduced.
- `fighter_load_map.py` skips dead legacy mechanic/combat references when
  `recovery_storage == 'resident-packed'`. New shared tables must always load.
  Normal loading across all 12 test cases passed on the current ROM.
- `tools/sweep_resident_slots.json` lists retired descriptor IDs available to
  the installer. Recheck liveness before changing these references. Alias IDs
  do not imply their old physical sprite payload can be reclaimed: those bytes
  can still be shared with live descriptors.
- Recovery header host arrays are inside `#if 0`; some host parsers split at
  semicolons. Do not put a semicolon in its leading comment.

Runtime files changed include `actor_video/mechanics.inc`, `main.c`,
`combat.inc`, and `audio_stream.h`. Generated headers, manifests, MK.DAT,
FRONT.DAT, AUDIO.DAT, Reptile directory and loader map also changed.
Updated regression/release gates are in `check_recovery.py`,
`check_recovery_render.py`, `check_reptile.py`, `check_sweeps.py`,
`check_rollback_state.py`, `check_audio_cues.py`, `publish_actors.py`, and
`validate_actors.py`. `check_sweep_storage.py` verifies packing/payload integrity.

## Validation status and immediate next steps

Read `build/actors/sweep-recovery-opt/HANDOFF_STATUS.json` for a snapshot of
report hashes, accepted current reports, failed/incomplete runs and pending
work. Logs are in that same directory. Never accept an old passing report
unless its `rom_sha256` matches the current ROM.

The final batch passed sweep boundaries/damage/root stability, rollback state
(including 14 victim/owner sweep-impact corrections), all 12 fighter-loader
cases, live menu/effect audio, combat sound, air-kick hold and host storage
integrity. All fourteen lethal uppercut/sweep finish transitions, the gameplay
profile, 864 mixer paths, and exact audio stream decoding also passed.
All test jobs started by this pass have finished; no test batch needs resuming
on the Windows host. The incomplete checks below still need fresh reruns.

Three tests reached their cleanup code but Windows `proc.terminate();
proc.wait(timeout=10)` raised TimeoutExpired before saving their reports:
`check_recovery`, `check_reptile`, and `check_audio_cues`. Logs show no preceding
assertion exception, but **do not count them as final passes**. Rerun on Linux
(or make cleanup robust and rerun); preserve genuine assertion failures.

`check_recovery_render` failed because its new fixture assumed sweep was index
3 in `assets.recovery_sequences`. That metadata contains uppercut, knee,
sweep (diagonal lives in a separate installed stream). **The fixture is now
fixed to use `sweep-recovery-layout.json`**, but has not been rerun after that
fix. It does not change ROM bytes. Highest-priority remaining work:

1. Get native Linux toolchain/emulator harness working without regenerating
   all captures or overwriting the immutable baseline.
2. Rerun `check_recovery`, `check_recovery_render`, `check_reptile`,
   `check_audio_cues`; all must pass with current hash.
3. Check final finish-transition, mixer/stream and gameplay-profile reports;
   rerun any absent/stale/incomplete checks. Keep at least 30 completed draws/s
   with zero audio underflows/deadline misses.
4. Write a final `sweep-recovery-opt/validation.json` only after required checks
   pass. This pass does not yet have a completed integrated release validation.
5. Continue native-art packing/animation refinement, remaining sound placement
   (including Raiden 71), then broader gameplay parity. Full native sound
   priority/scheduling and male uppercut pitch variants remain open.
6. Before a requested release, run all release gates, including real local
   TLS/UDP rollback tests. No new network socket test was run in this pass.

## Linux setup caveats

Python needs NumPy and Pillow, plus the existing capture/audio dependencies.
Inspect `tools/project_paths.py`; use environment variables:

```sh
export UZEBOX_SDK=/path/to/uzebox-master
export SFA2_SOURCE=/path/to/SFA2
export UZENET_FIRMWARE=/path/to/uzenet-master/custom-firmware
export AVR_BIN=/path/to/avr/bin
export MK_EMULATOR=/path/to/custom-cuzebox
export MK_EMULATOR_WAIT_SECONDS=300
```

**These variables alone do not port every tool.** `build_actors.py` currently
appends `.exe` to AVR tool names and calls `SDK/tools/packrom/packrom.exe`.
Make executable suffix/path selection portable. The working Windows compiler
is Atmel AVR GNU toolchain 3.6.2, **avr-gcc 5.4.0**. Compiler changes may change
flash usage; with 36 bytes free, check size, alignment lookup assertions and
actual assembly carefully before assuming a new compiler fits.

Many regression scripts still copy `default/cuzebox-sfa2.exe` to a fixture's
`cuzebox.exe` and call Windows-only `subprocess.STARTUPINFO`. Port the launcher
to use the Linux emulator and platform-conditional startup info. Ensure copied
native binaries are executable. `MK_EMULATOR` is defined in project_paths but
is not yet consumed by every test. `capture_reference.py` loads
`tools/vendor/genesis_plus_gx_libretro.dll`; use the compatible `.so` if doing
fresh native-reference extraction. Existing saved references can be reused.
`validate_actors.py` invokes WSL for network checks; replace with direct Linux
execution of the same checks. These portability changes are pending.

Normal incremental build after portability fixes:

```sh
python3 tools/build_actors.py
```

Do **not** start with the old `BuildActors.ps1` full recapture chain: it is
Windows-specific, slow, and does not include every later incremental installer.
For sweep regeneration from preserved inputs, order is capture ->
export_sweep_recovery -> install_sweep_recovery; audio is existing base/boss/
reaction/uppercut cue exports -> export_sweep_audio -> export_audio -> build.
The sweep installer deliberately starts from `sweep-recovery-opt/baseline`
and reads JUMP_REACTION.DAT and existing capture art. Back up current generated
assets before running older installers.

Do not rebuild while emulator tests run: `emulator_fixture.py` hardlinks the
large UZE into test directories. Use a fixed artifact/hash per batch. Three
independent emulator workers worked well. Do not terminate other games' jobs.

README.md is a long incremental history and contains legacy non-UTF8 bytes.
Append ASCII bytes/CRLF safely; do not decode and rewrite the whole file.
This handoff is the latest state and supersedes README's preceding paragraph
that still says true sweep audio is generic/not integrated.
