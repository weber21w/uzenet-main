# NES compatibility ledger

This is the register of **known** ROM bugs and unusual rules modeled by the
port. It is not a claim that the whole ROM, TAS, ending, or multiplayer mode has
been verified. New discoveries must be added here before they are treated as
exceptions during optimization.

## Build modes

The 2026-10-30 dead-player targeting correction is normal-build-only. It
prevents primary-player fallback from pursuing a death sack and centers
co-op actor admission on the survivor. TAS builds retain the preceding
behavior; this has not been established as an original ROM bug. See
`ACTOR_DISPATCH_ASM.md` for the component checks and scope.

`make -C default TAS_COMPAT=1` defines `GAUNTLET_TAS_COMPAT=1`. It reproduces
the confirmed bugs listed below for NES/TAS comparisons. The default is
`TAS_COMPAT=0`: ordinary gameplay uses the corrected behavior in those entries.
Switching the value rebuilds affected objects through `.tas-config`; no clean
is required. Invalid values are rejected. Toolchain/Python overrides are the
same as for the normal build.

The ELF/symbol file contains the absolute symbol `gauntlet_tas_compat` (0 or 1),
which costs no RAM or flash storage. `tools/check_tas.py` rejects a normal build
before launching the emulator. Use `--firmware-dir` to replay an archived TAS
build while leaving the default folder on normal gameplay. Archive its matching
`Gauntlet.*` files and SD `.DAT` files together; do not copy CUzeBox executables.

This flag does **not** enable per-update patches, lower actor limits, set test
health, suppress timing failures, or normalize room-entry state. The existing
`GAUNTLET_TEST_PRESET`, stress options, frame-overrun option, and captured timing
inputs are independent. The normal BL5 build uses 61,432 of its 61,440-byte
application budget. The loose-file/password/diagnostic TAS build uses 65,170
of 65,536 physical bytes. It is an emulator reference, not a BL5 application.

Run `python tools/build_tas.py` to build that reference under
`build/tas-firmware` without replacing the normal firmware. It uses the actual
Makefile commands and `default/tas-layout.ld`, sharing loose assets where
possible and reusing the existing `default/cuzebox.exe`. Replay it with
`python tools/check_tas.py --firmware-dir build/tas-firmware --ticks 300
--allow-frame-overruns --output-dir build/tas-recovery/replay`.

`GAUNTLET_C_REFERENCE` defaults to zero and selects retained C implementations
for component comparisons only. Both normal and TAS builds now share equivalent
dragon, slime, pursuit, object-construction and projectile-update assembly. TAS still
retains its required full actor writes, cache behavior and diagnostics. Selecting
C references is independent of the confirmed ROM-bug switches and may exceed
firmware flash capacity.

Optimization policy: retain `TAS_COMPAT=1` and its replay/checkpoint tools as
the reference path. Prefer equivalent assembly and redundant-work removal in
both modes. Default-only shortcuts may differ from original implementation
details, but substantial changes to actor limits, collision, combat, input
timing or multiplayer rules require discussion before enabling them. Record
each accepted difference here with evidence and its build guard. Passing a
partial TAS replay is not proof of all gameplay or of frame-budget compliance.

The foreground optimization pass also shares assembly ClearDirection,
DiagonalClearance, and HealthLimit across both build modes. Camera tracking
computes the original three-step result directly. AVR fixtures cover every
direction/probe combination, clearance deltas -512..512, all character/rank-byte
health limits, and the existing wrap/clamp camera cases. These introduce no new
compatibility exception; full TAS replay and frame-budget validation remain
separate checks. See `network/JOIN_UI.md` for measured sizes and test coverage.

NearTarget also uses shared assembly with unchanged signed-byte gameplay
distances and non-wrapping fallback distances. HUD raw-value caching and
per-draw enemy-art caching are rendering-only; displayed digits, projectile
order, and sprite limits are unchanged. Targeted AVR comparisons and before/after
pixel checks cover this optimization without adding a TAS exception.

Uzenet work under `network/` currently consists of a confirmed-input policy
and an AVR UART adapter. It is not yet connected to the game loop; the default
cartridge still uses the original link code. The policy consumes delayed local
and remote inputs from the same grant, never immediate local input. Component
tests cover both seat assignments, delays 0..8, retries and held grants; they
do not establish late-join, full-game synchronization or physical networking.

The lossless snapshot codec in `network/snapshot.c` uses the exact selected SD
level variant as its baseline, with zero for the final 256 runtime bytes. It
omits unchanged 128-byte blocks and compresses XOR differences. It retains all
30,592 bytes of the previous snapshot semantically, including temporary map
differences and pending redraw state. Do not replace those with freshly
derived maps without proving equivalence at every permitted join boundary.
This codec is component-tested on AVR and captured worlds, but is not yet
wired into a cartridge join. A receiver must validate the asset/build identity,
block ordering and final checksum before exposing the restored world. Deltas
can exceed the ESP's 1,536-byte join buffer, so that limit must not truncate
state or impose gameplay limits. The user approved pausing for joining, with
a visible message and progress; end-to-end pause duration is still unmeasured.

The normal-screen join row and equivalent foreground assembly helpers are
documented in `network/JOIN_UI.md`. The overlay is component-tested in CUzeBox;
it is not yet connected to the Uzenet transfer. These changes add no gameplay
exceptions and do not replace the outstanding TAS continuation checks.
The joined-player name timer is cosmetic and excluded from saved world state.
The assembly camera replacement is shared by both build modes; AVR fixtures
compare wrap ties, clamps, load placement and three-step movement against the
previous C implementation. It introduces no default-only approximation.

## Confirmed bugs behind the flag

### NES-BUG-001 — melee reads projectile data as hero stats

- **Evidence:** NES `$8167..$8174` loads the index from `$73`. A solo center
  probe leaves `$73=$80`; zero-page indexed reads of `$ac/$a6` therefore read
  `$2c/$26`. Those bytes contain projectile directions. Earlier captures had
  `$26=0`, producing apparent warrior damage for every hero. At update 16556,
  `$26=17` selects row 1 and leaves demon 11 with 1 HP after a two-damage hit.
  The previous constant-row shortcut killed it with three damage.
- **TAS mode:** reproduce the wrapped selector from live SPI-backed NES state,
  including all eight damage rows and generator frame-parity rules. Demon
  launches retain their NES direction bytes as well as the native shot record.
- **Normal mode:** select damage from the active hero and melee-strength
  equipment. Lobber direction has no effect on melee damage.
- **Code:** `BumpMonster`, `DemonFire` in `monsters.c`; tables in `characters.h`.
- **Validation:** `tools/check_melee16556.py` covers every hero, eight selector
  values, both frame parities, ordinary enemies and generators. In normal mode
  the ROM oracle is deliberately given the intended player index; that is a
  correction test, not a claim of unmodified-ROM equivalence. Capture and replay
  evidence is under `build/demon16556`.
- **Coverage limit:** the wrapped-selector reproduction is established for solo
  play. Full two-player shared-scratch behavior is not yet verified.

### NES-BUG-002 — movement overwrites a suspended actor-scan cursor

- **Evidence:** NES `$8723` uses `$75` for the current player while checking
  movement clearance. The actor scheduler also uses `$75` to resume a scan
  interrupted by drawing-queue capacity. A movement probe can replace that
  actor with player 0 or 1. Original/counterfactual captures around update 593
  explain the later missed demon hit at 891. Exits bypass this movement probe.
- **TAS mode:** preserve the overwrite, including its effects on linked-list
  traversal, generation, later projectile timing, and the drawing queue.
- **Normal mode:** keep the suspended actor cursor while processing movement.
  The queue admission threshold, actor population limits, and cooldown rules
  remain unchanged. Normal mode may therefore diverge from the TAS schedule.
- **Code:** the guarded `$75` write in `PlayerTick`, `monsters.c`.
- **Evidence files:** README's “TAS update891 demon hit correction”,
  `build/tas891-fixed`, and the from-start TAS regression reports.

## Other unusual behavior retained in both modes

These are recorded so an optimizer does not accidentally remove them. An odd
result alone is not proof of a programming error.

| ID | Behavior and evidence | Current policy |
|---|---|---|
| NES-RULE-001 | Nonlethal melee generator downgrade/redraw depends on the explicit `$81d2` class table: warrior/wizard rows redraw; valkyrie/elf rows do not. Damage still applies. `check_melee16556.py` verifies HP, kind and drawing queue. | Retain the table in both modes. This differs from assuming every damaging hit downgrades a generator. |
| NES-QUIRK-001 | Leaving the status screen clears stun, reflecting the original reload/timer reset. See `MonstersTick`, `tools/check_menu_gameplay.py`, and README's menu tests. | Retained in both modes because the user explicitly requested the original pause/stun trick. Intentionality of the NES behavior is unknown. |
| NES-QUIRK-002 | Treasure-results completion tests the high byte of 16-bit health-minus-cap, including wraparound, rather than a simple less-than comparison. See `PlayerResults`, ROM `$86d0..$86fc`, and the 1152-case results validation recorded at update 6573. | Retained in both modes for now. Intentionality and a desired normal-mode replacement have not been established; do not silently simplify it. |
| NES-RULE-002 | Exit-variant selection uses zero-page indexed addressing (`$83c3`, `LDA $a8,X`). Wrapped addresses may select the retained menu countdown or effect timers (`$14/$18` for rooms 54/56). | Retain in both modes. Timer seeds read the departing NES RAM mirror; fresh games use zero. `check_selector17547.py` compares native selection with original 6502 instructions for multiple phases and timer values. This validates selection, not complete multiplayer effect-timer evolution. Address wrapping itself is a CPU rule, not evidence of a bug. Later seed sources still need verification. |
| NES-RULE-003 | Signed-byte pursuit distances, room-dependent world wrapping, reserving the last free actor record, firing protection against ghosts, and the repellent pickup's carry/byte arithmetic. | Retain in both modes as observed mechanics. Do not classify these as bugs merely to save cycles. |
| NES-RULE-004 | Treasure rank checks at `$c61a` open `$8773` after the actor scan. The rank screen borrows `$05/$06` for its 1800-tick countdown, changes the maximum-health display without healing, and reloads the world before resuming. | Implement in both modes. This is normal screen behavior, not a TAS exception. See `build/rank17489` for capture and validation; the native view currently reuses stats artwork. |
| NES-RULE-005 | Treasure results wait for Start release at `$86bb` before health count-up. The initial poll precedes the first countdown NMI; the 32-frame exit tail remains clocked. `$c353` accepts only matching controller samples. | Both builds implement the initial release wait. The replay injects captured accepted inputs, as it does for gameplay, rather than bypassing the NES reader with raw movie buttons. No timer/health state is injected. See `check_results17577.py` and `build/tas/results-inputs`. |

### NES-RULE-006 — switch groups follow their stored chain

Switch activation at `$85b6` selects the head from `$5c + kind`; `$ae61`
removes one member and follows its `$0580` link. It does not scan matching
group IDs in actor-slot order. Removing a wall before its switch can enqueue
extra adjacent-wall redraws and postpone actor updates (observed at18799).
Both builds retain chain order and the unsigned drawing-queue threshold.
`tools/check_switch18799.py` compares activation and removal with the ROM
for all three switch colors, permuted chains, and queue boundary conditions.
This is ordinary game behavior, not an intentional ROM-bug exception.

### NES-RULE-007 — passive health loss follows room arrival

The transition completes its results/refill and reloads the room before the
NES `$9835` health routine runs. At19279 the trace shows940 health after
`$c826`'s refill, then939 at `$9863`, with `$09` zero until the routine resets
it to60. The next NMI decrements it to59. Applying this loss before results
would let the refill erase it; exit protection has also ended by arrival.
Both builds carry a due boundary drain through loading and apply it once
after the refill. The pending byte is serialized for UART snapshots.
`check_arrival19279.py` covers all heroes, multiple ranks, ordinary/results
exits, due/non-due clocks, and one/two players against the ROM health routine.
This is normal ordering, not a TAS-only bug emulation or per-level adjustment.

## Optimization and discrepancy policy

1. Record each newly identified bug with a stable ID, ROM addresses, triggering
   state, evidence, and an explicit normal-mode policy. Link the guard in code
   to that ID. Classify uncertain behavior as unresolved, not as a confirmed bug.
2. Validate the TAS build against the untouched ROM and movie. Validate normal
   mode separately against its documented corrections. Do not weaken replay
   assertions to make a normal build appear TAS-compatible.
3. Record binary hash, build mode, matched range, first remaining discrepancy,
   resource usage, and test limitations. Retain the same inputs before/after an
   optimization; preserve behavior independently in each mode.
4. Passing a TAS prefix does not certify unseen states or the ending. The current
   remaining discrepancy belongs in the latest validation report, not in this
   ledger as an accepted exception. Multiplayer parity, unsupported actor paths,
   visuals, and frame-budget work remain separate coverage gaps.

## NES-RULE-008: permanent-wall adjacency room flag

NES $adc9-$ade3 skips the $0300 terrain bitmap when $c6 bit 7 is set,
while still inspecting removable wall objects. Both builds now apply this
rule to wall joins and neighbor redraws. Extra redraws previously delayed
slime slot 16 at update 19468. This is normal ROM behavior, not a TAS bug
exception. tools/check_wall19468.py passes eight flag/terrain/object cases
against the original $adac routine in both builds. The resumed replay has
574 matching supported actor samples through 19974; player state matches
through 19973. Cross-build checkpoint results remain provisional pending
a from-start milestone replay. See build/actor19468/summary.json.

### NES-RULE-002 extension: resource-reader code as exit seed (19974)

The NES loader calls $c000 at $8199 to copy ten bytes from $c00b into
zero page $25..$2e. Before the selected exit is installed, $2c still holds
$e6, the INC $27 opcode. The wrapped selector for room 66 reads that byte.
The old extraction metadata recorded zero. export_exit_variants.py now
derives fixed resource-reader instruction bytes from the ROM instead.
Only directory byte 506 of LVL066.DAT changed; runtime firmware and level
payloads are unchanged. This applies in both modes, not a TAS exception.
check_selector19974.py executes the original initializer and checks all
256 phases, plus nine native fresh/continued/CRC loads in each build.
Checkpoint replay matches player state and 721 supported actor samples
through 20353; 20354 has unresolved actor-scan/NMI ordering. See
build/move19974/summary.json. Full prefix and timing are not certified.

## Optional password support

`PASSWORDS=0` is the default for normal builds. `PASSWORDS=1` explicitly
enables it; `TAS_COMPAT=1` enables it automatically. A TAS build with
`PASSWORDS=0` is rejected because password symbols affect NES exit selection.
The C flag is GAUNTLET_PASSWORDS. Changing either option rebuilds affected
objects without cleaning. The absolute gauntlet_passwords ELF symbol records
the mode without consuming flash or RAM.

Disabled builds omit the encoder, menu key capture, key SRAM/serialization,
password initialization, and password-derived exit seed reads. Existing
exported seeds select those exits instead (currently zero in both affected
rooms). This intentional normal-build difference is not an emulated NES bug.
Results health/refill still runs. UART HELLO versions distinguish the two
state layouts: disabled has 104 serialized bytes, enabled 106.

No replacement save mechanism is implemented yet. The old SPI password
region remains reserved so assets/snapshot offsets do not move in this change.
Validation: 288 encoder/no-write cases per mode, 18 exit-selection loads per
mode, 64 results/arrival health cases, snapshot roundtrip/guard checks.
Password-enabled normal and TAS binaries are identical to their prior
validated builds. Default saves 368 flash bytes and 2 SRAM bytes: 64778 flash,
3879 static SRAM (217 stack bytes). The 61440-byte flash target remains exceeded.
See build/password-option/summary.json.


## Objects outside the supplied TAS (2026-10-28)

See `OBJECT_COVERAGE.md` for dragon, special sprite, temporary equipment,
poison, orb and ending coverage. Dragon AI is compared directly with original
6502 execution. The native dragon retains the requested six-shot capacity;
comparison fixtures reserve NES slots six and seven rather than claiming the
ROM has six. The last two dragon aim-table entries intentionally use the
following instruction bytes ($a6, $76), preserving the ROM edge behavior.
The ending presentation is a static castle scene, not the full NES sequence.

The new foreground assembly has retained C comparison sources. No per-update
TAS patches were added. Default pause recovery rebuilds video from world state;
the historical TAS backup path remains. Diagnostic counters default to
`DIAGNOSTICS=$(TAS_COMPAT)`; frame miss/yield counters remain in normal builds.
Tests depending on optional counters must use DIAGNOSTICS=1.

The follow-up flash recovery also fixes a misplaced teleporter compile guard
that excluded relocation and later phases from normal builds. Both modes now
run those phases, with 69 original-ROM cases passing per mode. The ray uses the
existing shot-property table instead of a duplicate flash bitmap. Projectile
updates pass 2,048 reference cases per mode, including hit-counter/voice order.
The short TAS replay through update 300 and its first route transition match;
timing misses remain recorded, and this does not certify the full replay or
two-player performance. See `TAS_FLASH_RECOVERY.md` for build/test artifacts.

The next conversion moves the kind-25 slime state machine into shared assembly,
with its C source retained and no new compatibility exception. All 256 state
bytes are compared in both modes, including ordered helper calls and diagnostic
side effects. See `SLIME_ASM.md`; this pass uses focused comparisons rather
than another full TAS replay.

`ShotsTick` now also uses shared assembly, retaining its C reference in
`shots-tick.inc`. It preserves hero-specific collision gates, temporary
equipment, shot lifetimes, reflection and interaction ordering. Both modes
pass 32,768 component comparisons and 44 real-helper comparisons, including
full SPI RAM hashes. No compatibility exception is added. See
`PLAYER_SHOTS_ASM.md` for memory/cycle measurements and validation limits.


## Local display prediction (2026-10-28)

Normal builds enable `LOCAL_PREVIEW=1`; TAS builds default to zero and reject
an explicit enabled override. The completed TAS UZE is byte-identical to the
preceding build (SHA-256 d8c939423085f21f255163f35203e26600460f3940f5d8f126627ed3b506601a).
A temporary hero view replays at most one pending local input plus live input.
Terrain probes bypass the borrowed NES actor cache, and never dispatch world
interactions. Confirmed state, camera, combat and scheduling are unchanged.
During an input wait only presentation runs; native loop checks for both local
player identities compare all SPI bytes and shared player/tick/camera fields.
See `LOCAL_PREVIEW.md` for conservative collision and correction limitations.

The normal image also sets the kernel's existing `NO_EEPROM_FORMAT=1`: no
Gauntlet code uses EEPROM, so automatic formatting and its unreachable helpers
are removed. No EEPROM save feature is removed and BL5 is unchanged. Normal-only
C compiler size options were adjusted; the timed renderer and mixer retain
identical instructions. This is not a new NES gameplay compatibility exception.
