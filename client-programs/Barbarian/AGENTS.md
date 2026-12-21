# Barbarian development handoff

Read [HANDOFF.md](HANDOFF.md) before continuing. It records the exact current
ROM, unpublished changes, Linux migration work, test evidence and remaining goals.
[HANDOFF_STATE.json](HANDOFF_STATE.json) is the original baseline file/hash snapshot.
Applied ordinary guard ranges: [docs/amiga-ordinary-guard.md](docs/amiga-ordinary-guard.md).
The preceding applied decapitation-distance correction: [docs/amiga-decap-distance-port.md](docs/amiga-decap-distance-port.md).
The original probe is [docs/amiga-decap-distance.md](docs/amiga-decap-distance.md).
State-zero reactions return after sound, BEFORE health/score; do not apply
profile5 far-row points100/healthmode1. Far selectors75/63/64/65 are sound-only.
The seven-pose port correction is applied. The preceding assembly release sweep: [docs/release-assembly-sweep.md](docs/release-assembly-sweep.md).
The preceding audio cadence fix: [docs/continuous-vsync-audio.md](docs/continuous-vsync-audio.md).
The preceding SID verification: [docs/sid-duration-read.md](docs/sid-duration-read.md).
The preceding game verification is [docs/amiga-overhead-boundary.md](docs/amiga-overhead-boundary.md).
The preceding overhead correction is [docs/amiga-guard-overhead.md](docs/amiga-guard-overhead.md).
The preceding guard correction is [docs/amiga-guard-contacts.md](docs/amiga-guard-contacts.md).
The preceding ducking correction is [docs/amiga-duck-contacts.md](docs/amiga-duck-contacts.md).
The preceding standing reach correction is [docs/amiga-standing-strikes.md](docs/amiga-standing-strikes.md).
The original broader audit is historical: [docs/amiga-gameplay-audit.md](docs/amiga-gameplay-audit.md).
The preceding attack-phase roll rules and neutral-weapon correction are [docs/amiga-attack-roll.md](docs/amiga-attack-roll.md).
The preceding crouch/guard roll correction and player-B publication fix are [docs/amiga-guard-roll.md](docs/amiga-guard-roll.md).
The preceding standing-roll fix and shared contact routing are [docs/amiga-standing-roll.md](docs/amiga-standing-roll.md).
The preceding landing fix and roll-reach audit are [docs/amiga-landing-hitboxes.md](docs/amiga-landing-hitboxes.md).
The preceding roll/jump collision correction is [docs/amiga-roll-air.md](docs/amiga-roll-air.md).
The preceding roll corrections are [docs/amiga-roll-timing.md](docs/amiga-roll-timing.md).
The preceding gameplay corrections are [docs/amiga-rom-gameplay.md](docs/amiga-rom-gameplay.md).
The preceding production continuation is [docs/amiga-rom-timelines.md](docs/amiga-rom-timelines.md).
The round clock is [docs/amiga-round-clock.md](docs/amiga-round-clock.md).
UART ownership is documented in [docs/uart-flow-ownership.md](docs/uart-flow-ownership.md).
The preceding audio change is [docs/sid-prepare.md](docs/sid-prepare.md).
The synth packing change is [docs/sid-packing.md](docs/sid-packing.md).
The preceding graphics change is [docs/span-tail.md](docs/span-tail.md).
Pitch arithmetic is in [docs/pitch-conversion.md](docs/pitch-conversion.md).
Envelope spans are in [docs/music-spans.md](docs/music-spans.md).
Envelope arithmetic is in [docs/envelope-optimization.md](docs/envelope-optimization.md).
Idle music buffering is in [docs/music-ahead.md](docs/music-ahead.md).
Retained display scheduling is in [docs/retained-audio-slot.md](docs/retained-audio-slot.md).
HUD details are in [docs/hud-budget.md](docs/hud-budget.md).
Resident music implementation is in [docs/resident-music-native.md](docs/resident-music-native.md).
Earlier resident-score/native-player notes are historical prototypes, superseded by it.

- The user's current editable PNGs are authoritative. Preserve their pixel edits.
  Normal `make` packs them; `make media` reimports original resources.
- Preserve `reference/` and the source-derived gameplay. Prefer targeted changes
  checked against independent references over rewriting the original rules.
- The current backend is `platform/` SFA2-style SPI video/audio with the private
  `platform/kernel/`. Historical Mode 748 files support references/old tests.
- Keep the working SPI cadence: at least 18 CPU clocks between SPDR writes and
  17 before read sampling at CPU/2. Audit final linked instructions and all paths.
- The round timer uses the original disk's 450 internal units: chronometre*10
  + chronoPart, starting at45+0 and stepping every7 nominal PAL simulation ticks.
  Do not drop the final fraction or change global animation speed to mimic OS
  stalls. The extra canonical byte is included in the133-byte network CRC and
  139-byte snapshot. Preserve reset/packed-zero-tail and full-round AVR checks.
- Attack and walking phase cadence follows data/amiga-rom-attack-timing.json,
  applied by tools/amiga_rom_attacks.py. Preserve phase-entry hit pulses, the
  two web checks, decap six-cell displacement, and strike-aligned sound cues.
  Keep the frozen remake unchanged; its deadlines are explicitly overridden.
- Gameplay phase/scoring corrections are applied by tools/amiga_rom_gameplay.py
  and recorded in data/amiga-rom-gameplay.json. Preserve first/repeated jump
  release behavior, the35-tick roll phases/pulses in data/amiga-rom-rolls.json,
  canonical jump latch5 and middle-exit flag2, hurt/fall
  collision exclusion, and the fourteen-tick return to standing during hitstun.
- Contact routing is shared in barbarian_contacts.inc; preserve front/throat/
  middle/leg priority, counter writes, standing/crouch/guard roll equality/ranges and roll-only middle prep/exit
  immunity. Preserve the B outgoing roll check before separation and the
  expanded frozen-C oracle. Other target rules remain intentionally unchanged.
  Contact argument bit1 restricts outgoing checks to corrected roll classes.
  All38 attack phases use the original roll reaction table. Preserve the
  previous/current publication age distinction and neutral ordinary weapon
  gate; headbutt active offset4/0 must remain valid.
  First-high6/held-middle18 also exclude overhead60/61 equality; their
  relative reach versus headbutt matches all8 original comparisons.
  Six ordinary standing/idle strike bounds exclude equality; headbutt/decap
  remain inclusive. Compare reach relative to headbutt; do not substitute raw
  original actor gaps without normalizing the port's normal separation.
  Preserve adjacent-pose offset assertion/late reload and unsigned local IDs.
  Keep ADIW/SBIW N/S flag updates in the linked test model.
  Held crouch/knee pictures10/24/25 reject upper heights before blood/counters.
  Crouch entry/rise picture9 makes decapitation ordinary125-point damage;
  preserve the four fatal-predicate overrides and leave middle-exit17 distinct.
  Picture17 rejects headbutts before blood/counters (verified original selectors
  75/81/63/64/65); first high-guard6 and held middle18 remain vulnerable.
  Held middle guard ignores leg kicks without writes/clash and takes immediate
  ordinary knee damage. Its middle-strike block remains. Preserve shared
  reaction/counter handling and equality-only late enemy reload: retaining extra
  locals can cause an AVR frame. Picture17 now evades overhead unless it is
  late/held high guard. Those block at local port gaps5..7; preparation returns
  its own state below64 so incoming callers sound the clash without replacing
  its phase or deadline14. Other contact entries are above63. Preserve the
  independent oracle and age8/13/14 native checks. Other guard/decap ranges are not certified by that seven-pose correction;
  do not copy raw original actor distances globally.
  Ordinary guard ranges use a packed trim table with six bytes (five entries
  plus padding). Keep all code word aligned; build_sfa checks every FUNC symbol.
  Distinguish web phases by the published attacker picture27/29, not elapsed
  time from the opposite actor. Calculate roll-only pictures/exit flags inside
  the roll branch to preserve Contact's zero-byte frame and explicit PUSH/POP.
  Roll-target classification uses a single byte flag to avoid register spills.
  Keep the guarded zero-frame Contact PUSH/POP/RET check in tools/outline_logic.py.
- The private game kernel has no EEPROM API or startup formatting. Keep both
  game ROMs free of EEPROM access.
- During active UART service video alone owns PA7 and READY. Foreground posts
  barbUartPause, clears it for cancel replies, and disables service before abort.
  Keep both compare deadlines, the nonwaiting cutoff, the nested exit's I bit,
  the fixed scanout SPI slots, and the SDK fault ownership check.
- Keep foreground HSYNC/VSYNC timing interrupt-enabled; preserve SPI ownership
  and the real 258-clock HSYNC wrapper. See the handoff for the qualifications.
- Preserve the current B/Y action controls, removed testing shortcuts, 30-second
  attract delay and bell-pause fix unless the user requests a change.
- Two editions: original (370 flash bytes free), public display (2,988 free).
  `make editions` builds both; default `make` retains original blood/decapitation.
  Deploy `default/BARBARIN.UZE` for full blood/decapitation or
  `default/BARBCENS.UZE` for censored play; both may coexist on the SD root.
  Each is a single padded UZE with its appended payload and opens its own filename.
- Laugh plays immediately on defeat per the user, not at goblin arrival.
  Keep both laugh and neck-swing samples; their proposed SPI reclamation was withdrawn.
- All three music scores now run natively from a 5,074-byte SPI archive.
  No music SD streaming remains; scene-transition LoadBG reads still exist.
  F4 extended duration reuses its second operand; keep original P() timing
  checks and exact state/PCM. Do not widen envelope spanLimit: the tested16-bit
  candidate slowed an event-heavy path542→551 cycles.
  Preserve complete score control-flow closure and all 193 pitch entries;
  a single captured song loop misses reads reached hours later.
- Lossless pose compression and verified straight-line logic outlining are now
  production. Keep both raw world-wide framebuffers and raw backgrounds.
- 1,675 SPI RAM bytes remain in production; static SRAM is 3,654 bytes. Check budgets,
  mixer alignment, relevant linked/model checks and native behavior after changes.
- HUD updates follow composition/presentation, defer on a pending video field
  for at most two retries, and write only the changed gauge segment to both
  buffers. Keep initialization and zero-health updates exempt from deferral.
- Offline no-tick display iterations retain the completed picture, service HUD
  and audio, and skip blood/sprite/compositor work. Invalidation, pause/HUD
  repair, changed ticks and online play force the full renderer. This is not
  an exclusive sixth-field music scheduler; heavy-frame catch-up can absorb
  the no-simulation field. Keep the 50 Hz clock and input retention intact.
- Do not assume a 100 ms music batch fits one reserved field: isolated native
  measurements already reach 30.90 ms with PCM / 27.30 ms without it. Larger
  buffering alone is insufficient. Production retains distributed refill.
- Idle music preparation now queues up to 127 usable PCM bytes in the 128-byte
  SPI gap at 65408. Keep the ISR FIFO at 192 bytes: the 224-byte trial left
  only 67 observed stack bytes. Total prepared coverage is ~42 ms, while the
  ISR FIFO alone still covers ~25 ms and needs foreground copies.
- Call SidPrepare only from the shallow main-loop VSYNC wait; it borrows the
  graphics line buffer. Normal AudioRefillMusic must never borrow that scratch.
  Drain queued PCM first, retain fallback when empty, and flush both queues on
  song changes. Preserve producer reentry and head-last publication guards.
- Envelope advancement retains the clock locally until the voice is finished;
  rate updates must not depend on intermediate stored clocks. Exact amplitude
  division uses the bounded 0..3952 numerator identity. Keep the frozen-envelope
  randomized-state/timed-write check and independent full-song PCM comparison.
- Clock-only spans now accumulate until the earliest envelope event, capped at
  255 SID clocks for a conservative early check. Logical clock includes pending
  spanClocks. Flush before real gate/AD/SR changes, invalidate spanLimit after
  them, and flush every music-frame tail. Preserve same-timestamp overdue rates
  and sustain's overshoot reset at the original boundary. No /32 approximation.
- Pitch conversion uses a high-half multiply and exact small-residual correction,
  preserving nearest-even output. Keep tests/check_sid_pitch.py's full 65536-input
  host/linked-AVR check. ScoreInit writes volume first; at/wrote are private scratch
  reset at each music-frame entry. The shared change barrier must precede writes.
- ComposeSpan skips unused phase reconstruction for paired rows with even right
  edges. Leading single pixels leave lo even; the zero-pair path uses LSR carry
  through BREQ to select its final single. No later consumer may rely on phase/lo
  advancing when no tail exists. Keep exact span memory/transactions and the
  per-case no-slowdown comparison in tests/check_asm_compositor.py.
- SidRender holds voice 1's pulse threshold in ZL and waveform/MUL scratch in r0;
  keep r14 untouched and preserve the threshold across all three waveform paths.
  Its signed sum -45..45 plus 64 is nonnegative: bits 3..6 are the sample.
  Low packing shifts down; high packing shifts left/masks directly. Preserve
  sidLow/half for odd batches and the per-case no-slowdown kernel comparison.
  Envelope __uint24 trials exceeded flash and were rejected; counters stay 32-bit.
- AVR SidPrepare is now assembly in audio_refill.s, with gate/space exits before
  stack saves and only r16 preserved on the work path. Host C remains the oracle.
  Keep SidGenerate noinline/used for its assembly alias, caller-save clobbers,
  busy-before-helper and head-after-SPI order, zero-byte busy release, generated
  SPI queue layout constants, and tests/check_sid_prepare.py's no-slowdown check.
  Native profiling resolves generator calls by address, since objdump uses aliases.
- Historical reports describe their recorded ROM hashes. The last publication
  from this session is build 21; the latest local ROM includes later changes.

Current user instructions take precedence over historical notes in these files.
