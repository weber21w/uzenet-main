# Development handoff — 2026-11-01, after Pass 112

Start here when continuing on Linux. This file records the last completed
state; no physics change is in progress and no command is pending.

## Objective and working preferences

Continue improving accuracy against Lix without raising the 96x64 gameplay
resolution or exceeding the existing 128 KiB SPI RAM layout. Continue assembly
optimization where worthwhile, but measure behavior against the reference.
The user explicitly requested full game checks only every few iterations:
use focused checks between substantial checkpoints. Pass 112 just completed
a full host checkpoint and a complete solo replay on actual emulated AVR.

Do not retime original replays to conceal physics differences. Use the fixed
source-to-port offset of -60 ticks. Keep all levels playable even if a WATCH
proof stops working. Do not publish merely because development continues.

## Current deliverable and limits

* Current implementation: **Pass 112**, built and validated, **not published**.
* Current ROM: `default/MEGALEMM.uze`, 8,036,622 bytes, SHA256
  `fae5078bc360256f98b2e57f6c0b40e6c55eab139383f14aeb766ecd6c78c8ee`.
* DAT: `default/MEGALEMM.DAT`, 7,974,670 bytes, SHA256
  `43b52fd084a588c09d488b2c03da2eeb80cf5f1ab9afc86d268ab8a9048df2af`.
* Flash 61,268 / 61,440 bytes: **172 bytes free**. Static SRAM 3,887 / 4,096;
  this is not a fresh stack-margin measurement. SPI RAM is fully allocated,
  two 64 KiB banks. Actor records remain 10 bytes, up to 60 actors.
* Gameplay 96x64, HUD 224x16. Physics 15 Hz (also Lix's rate), video 60 Hz;
  foreground overruns repeat the clean SRAM frame.
* 591 solo levels plus Invertislands link world = 592 world decodes.
* 33 embedded WATCH proofs. Proof payload is 984 bytes, max 108 commands / 808
  ticks. The source-provenance JSON covers 32 entries; Donkey is a custom proof.
* Last published version remains **Pass 108 / development build 2** at
  https://uzenet.us/api/roms/30/download ; Room ID `MEGALEM1`.
  Passes 109–112 have not been published.

## Next measured issue: Batter, tick 174

The original Minimalism * replay (level index 36) agrees in the observed
normalized trace through port tick 173. The first difference is now port tick
174 / source phyu 234, during Batter startup/strike/recovery or flight:
source actor 0 is still Batter while the port has returned to Walker; source
actor 1 is still Blocker while the port has already flung it. Inspect this
before adding speculative fixes. First later scoring difference is tick 188.

Relevant source: `game.c` (`tickBatter`, skill assignment, fling handling), and
pinned Lix `src/physics/job/batter.d` plus related BallisticFlyer logic.
Trace animation frames are diagnostic raw values; the two engines do not use
identical frame encodings. Do not compare raw frame numbers as equivalent.

The original replay is preserved locally as
`default/lix-accuracy-validation/minimalism2-replay.txt`, including its level.
Original actions: BLOCKER actor 1 at source phyu 117; right-facing WALKER actor
0 at 173; left-facing BATTER actor 0 at 232. Offset is always -60.
Source first hatch tick 60 maps to port tick 0; rows describe AFTER each tick.
Both currently save 10/10. Port completes after 256 ticks (last row tick 255),
source after phyu 323 (normalized tick 263).

Use the cached reference trace at
`default/exit-accuracy-validation/lix.jsonl.gz` to continue this replay without
rebuilding Lix. Current host trace is adjacent as `mega.jsonl.gz` and the
comparison is `comparison.json`. These record a restricted normalization,
not a claim of full Lix equivalence: source coordinates floor-divided by two,
mapped job states, and 2x2 OR projected solid terrain. Odd-coordinate phases,
steel/triggers, folded states and terminal actor lifetimes need interpretation.

## Recent fixes to preserve

Pass 109: ordinary Faller frame saturates at 3 instead of wrapping its packed
two bits; long falls no longer masquerade as short falls. Landing lasts two
ticks. First Minimalism divergence moved 9 -> 62. Refreshed old 41 WATCH proofs
to 33: retained 31 byte-for-byte, replaced two from original source replays at
-60, withdrew eight failing proofs (levels remain). Old streams are archived
in `default/lix-accuracy-validation/watch-audit.json`.

Pass 110: Blockers sample the current foot, turn before the Walker job and
move in the new direction that same tick. Runner captures direction after
blocker force. Rebuild blocker occupancy after replay assignments so new
Blockers act immediately. First difference 62 -> 113.

Pass 111: Walker/Runner turning assignments hold one phyu using existing
packed hold state. Lander assignment preserves landing, turns immediately,
and restarts at frame -1 via work=255 and defined unsigned increment wrap.
Worker/Blocker cancellation and Climber/Ascender are not fully equivalent yet.
First scoring difference 113 -> 125; actor difference first 174.

Pass 112: centered source goals are 12x12, so C and linked assembly now test
resident bounds [-3,3) x [-3,3), replacing the oversized 8x13 box. All 22
bundled source-backed goal types were audited. The existing trigger plane is
only a broad prefilter. Valid GR34 v1 headers now require an exit-center match,
as v2/v3 do; legacy invalid-header fallback remains. Odd-center rounding is
still a limitation. First difference 125 -> 174; first save now tick 127 in
both engines. No terrain/gadget visual pack rewrite.

Narrower exits made custom Donkey Maneuver finish later, exposing an old third
Cuber command at tick 808 that had previously never executed. It cancelled
WATCH before a later manual victory. Removed only that unused command; kept
Digger actor 0 @375 and Cuber actor 2 @565 unchanged. Still saves 24/26 against
23 required. Original source Donkey at -60 still fails; this is a custom proof.
Audit: `default/exit-accuracy-validation/watch-update.json`.
`--watch` now requires both victory AND Game_SolutionRequested; a cancelled
WATCH followed by a manual win must fail validation and must not unlock progress.

## Linux migration and build

**Copy the entire uzebox-master tree**, not only this game directory: the
Makefile depends on `../../../kernel` and `../../../bin/packrom`. There is no
Git repository in this checkout/its parents; preserve the working tree as the
source of truth. Review any destination AGENTS.md before starting there.

Previous Linux environment was WSL with AVR GCC 7.3 at
`/home/datastream/toolchains/avr-gcc-7.3/bin`. Use a compatible toolchain and
verify actual size/timing after a compiler change; 172 bytes free is tight.
The toolchain and external references are outside the game directory and
must be transferred separately or recreated. Ensure packrom is a Linux
executable (or rebuild it from the parent tree's source).

From the game directory, with the AVR tools on PATH:

```sh
make -B -C default -j2 > build.log 2>&1
avr-nm -n default/MEGALEMM.elf > default/network-validation/MEGALEMM.sym
sh host/build_replay_probe.sh
(cd host && ./replay_probe 36 -60 ../default/lix-accuracy-validation/minimalism2-replay.txt 400 --trace ../default/next-mega.jsonl)
gzip -dc default/exit-accuracy-validation/lix.jsonl.gz > /tmp/megalemmings-reference.jsonl
python3 tools/compare_replay_traces.py default/next-mega.jsonl /tmp/megalemmings-reference.jsonl
```

The host probe must run from `host/` because its DAT path is relative.
The comparison tool requires plain JSONL (unlike the CUEX WATCH tool, which
also accepts gzip). Exit status 2 is expected while measured differences
remain; inspect the report instead of treating that as a tool crash. The
temporary decompressed trace above is disposable; keep the compressed original.
Root game *.c/*.h/*.s plus network/video/DAT affect compatibility checksum;
even root source comments can change the build's compatibility bytes.
Host/tool-only edits do not. Do not regenerate the whole DAT from a source-only
solution list: that drops the retained custom proof/older byte-exact streams.

Reference pins:

* https://github.com/SimonN/LixD at
  `f1e805048fe439a4a0e9cc650c613713ababac8b` (Lix 0.10.36).
* https://github.com/SimonN/lemforum-replays at
  `6c1773851cf711441c8cafaf99dbf82856d18c82`.
* Replay: `geoo/flowy/minimalism2-geoo-2024-02-03-172624.txt`.

Old WSL persistent clones are under
`/home/datastream/megalemmings-accuracy/{LixD,replays}`. Earlier `/tmp` compiler
and reference executable were lost between sessions; **do not assume they
exist**. Use a persistent home-directory work area on the new machine.
`tools/LIX_ACCURACY.md` describes the pinned reference rebuild with portable
LDC 1.43.0, Ubuntu/Allegro dependencies and observing instrumentation. Its
historical /tmp examples should be replaced with your persistent work path.
`default/lix-accuracy-validation/reference-build.json` preserves provenance.

## Verification and emulator caveats

Pass 112 passed: full host 33 WATCH victories without cancellation/progress
unlock and 592 decodes; 73,740 source-rectangle host contacts; 14,330 linked
assembly exit cases; 57 linked SPI cadence cases; full 256-tick actual AVR
WATCH with every active actor field/count matching the host. See
`PASS112_VALIDATION.txt` and `default/exit-accuracy-validation/` for evidence.

For a focused next pass, rebuild host probe, compare the original replay and
add meaningful Batter cases; test affected WATCH proofs. Repeat the full suite
after several substantial passes or when results justify it. Full host build:

```sh
cc -std=c99 -Wall -Wextra -Werror -DMEGALEMMINGS_HOST -I. world.c game.c link.c input.c framebuffer.c font.c datafile.c levels.c hud.c progress.c audio.c host/test.c -o host/test
(cd host && ./test)
python3 tools/verify_spiram_cadence.py
```

SPI cadence is currently compliant: OUT -> OUT at least 18 clocks, OUT -> IN
at least 17 instruction-start clocks (including the OUT clock gives the
18-clock wait discussed with the user). Verify fresh linked assembly after
changes; do not infer timing from C alone.

The latest emulator actually used here was the **local October 30 Windows
CUEX build**, not a verified latest-upstream version:
`C:\cuzebox-dev-green-led\cuzebox-ex-main\cuzebox.exe`, SHA256
`7304377a9afd10a7c0b5d685d809ddbb77977e9ee4372b61b6df05baef81ae37`.
Bootloader.hex is next to it. These are external and Windows-specific;
build/select a Linux CUEX with the public debugging API and record provenance.
Do not claim that changing machines automatically supplies the latest build.

`tools/verify_current_cuex.py --emulator EXE --bootloader HEX` supports focused
`--blockers`, `--walker-assignments`, or complete `--watch-level 36
--watch-trace HOST_TRACE` (JSONL or gzip); use `--output DIR`. It checks the
entire 61,440-byte application flash against the ROM. Headless launch uses
`--headless --paused --unthrottled --api-port PORT`. Use isolated ROM/EEPROM
folders: a saved MENU preference legitimately stops in the bootloader.
**Mask READ_REGS PC with 0x7fff** before comparing AVR word addresses: raw PC
may have high bits. This previously caused misleading diagnosis.

The older paired networking harness `tools/verify_network_game.py` still
defaults to an October 24 private SFA2 Linux NET_PROBE/STACK_PROBE build and
an obsolete bootloader path. It has NOT been migrated to the newer public
API. Last full paired actual-AVR network checkpoint was Pass 108 (347 ticks).
No paired network or physical hardware checkpoint was done for 109–112.

## Cleanup and recovery

Cleanup is already done: old backups, obsolete host binaries and disposable
validation ROM copies were compressed with verified SHA256 into
`default/archive/objects/`. `default/archive/files.json` maps original paths;
keep these objects when transferring if historical recovery is needed.
About 190 MiB was reclaimed. Current builds, publication artifacts, evidence,
screenshots, saves and EEPROM were preserved. No further broad cleanup needed.

Restore a historical loose baseline only when needed:

```sh
python3 tools/archive_obsolete_artifacts.py --restore RELATIVE_PATH
```

The helper refuses overwrite. Running without arguments inventories; --apply
archives and hash-verifies. Some report paths now refer to archived ROM copies;
the main current ROM remains loose. Native harnesses recreate disposable copies.
Do not delete recovery archives, saves or EEPROM to free space.

Read `OPTIMIZATION_PROGRESS.md`, `PASS109_VALIDATION.txt` through
`PASS112_VALIDATION.txt`, and `tools/LIX_ACCURACY.md` for deeper history. The
next useful action is the focused Batter investigation, not another blanket
optimization or replay retiming pass.
