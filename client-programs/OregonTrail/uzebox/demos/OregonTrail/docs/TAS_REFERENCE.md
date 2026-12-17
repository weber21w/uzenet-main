# Original-game TAS reference (Pass 58)

The supplied `reference/adelikat-oregontrail.bk2` has now been replayed to the
original WIN score screen using **the unmodified Virtu.dll from BizHawk 1.10.0**
and the exact firmware specified in its header. It contains 30,278 movie frames;
a 180-frame released-input tail leaves the score page visible. The original
arrives July 9, 1848, with five survivors and 1,798 points. This verifies an
original-game reference run; it does not establish whole-port equivalence.

## Identity and adapter

BizHawk 1.10's [XmlGame loader](https://github.com/TASEmulators/BizHawk/blob/1.10.0/BizHawk.Client.Common/XmlGame.cs)
hashes the concatenated **binary SHA-1 hashes** of the loaded disks. Applying
that algorithm to our two reference disks gives
`E6CF6B2B4B299C366C899407C6D939FAEB4A5637`, exactly the movie header. The earlier
individual-disk mismatch is resolved; these are the matching disk images.

Both required firmware hashes were found in the existing local
`BASICappleii/data/APPLE+II+ROMS.zip` archive and verified before replay:

| Slot | SHA-1 |
| --- | --- |
| AppleIIe | `B8EA90ABE135A0031065E01697C4A3A20D51198B` |
| DiskII | `D4181C9F046AAFC3FB326B381BAAC809D9E38D16` |

The [official 1.10.0 release](https://github.com/TASEmulators/BizHawk/releases/tag/1.10.0)
provides the original core. Its Virtu DLL SHA-256 is
`3dfa7bbaf3e610d23dcd24be5f7fa2876c2e1d2bd9cd8a46cf13057622073288`.
No assembly code, PE flags, CPU timing or game RAM was patched. A .NET 8 console
adapter calls the binary's existing Machine API; initialization, key filtering,
frame advances and disk-button edges mirror the release's
[AppleII wrapper](https://github.com/TASEmulators/BizHawk/blob/1.10.0/BizHawk.Emulation.Cores/Computers/AppleII/AppleII.cs).
The EmuHawk desktop frontend is not used. Original CPU execution is integer
6502 emulation, including Applesoft's own floating-point routines.

Two complete captures produce identical frame logs, all 30,458 low-RAM records,
and all 648 RAM/video snapshot entries. Container timestamps are excluded from
that comparison; emulated bytes are compared exactly. The capture manifest
retains movie/core/dependency/firmware/disk hashes and output-file hashes.

The movie's Next Disk input is at zero-based input frame 12,773. Capture files
use completed, one-based frames, so the changed disk is visible at 12,774.
Trailing inactive controller fields in early movie records are accepted;
unknown active fields are rejected. No frame offsets, delays or extra inputs
are inserted into the movie. The only extra inputs are the documented released
180-frame observation tail.

The replay confirms the Barlow route, agreeing with the
[author's submission notes](https://tasvideos.org/4727S). It does not exercise
FLOAT, so it still supplies no raft steering/cadence verification.

## Reproduction

Extract `BizHawk-1.10.0.zip` from the official release into
`tests/build/tas-replay/BizHawk-1.10.0`. Existing generated captures are replaced
by these commands; no firmware or disks are modified:

```sh
python3 tools/replay_reference_tas.py
python3 tools/replay_reference_tas.py --output tests/build/tas-replay/repeat
python3 tools/analyze_reference_tas.py
python3 tools/compare_tas_gameplay.py --emulator /path/to/cuzebox
python3 tools/verify_reference_replay.py
```

The runner needs the .NET 8 SDK and the analyzer uses the project's existing
Pillow dependency. The .NET project restores offline without NuGet packages.
`--bizhawk-directory` and `--firmware-archive` support other local paths. Firmware
is selected by hash from a local archive; it is not downloaded by the tool.
The pinned DLL hashes reject an accidentally selected newer core.

`tools/index_reference_tas.py` separately regenerates the input timeline in
`tests/results/reference_tas_index.json`. It is an index, not the replay runner.

Full development captures live under `tests/build/tas-replay/`: low 4 KiB RAM
every frame, full main-RAM snapshots on input changes/every 120 frames, video
every 300 frames and at the end, plus frame/disk/PC/video-mode logs. The analyzer
uses original Applesoft variable/array tables, rejects transient loader pointers,
and decodes five-byte floats without modifying the game. It extracts sixteen
observed landmark milestones and original state fixtures for comparison.

Retained evidence under `tests/results/tas_accuracy/` includes provenance,
determinism, original checkpoints, original and port screenshots, and the
port comparison report. See `TAS_ACCURACY.md` for the actual matches and failures.

All these files are **development references only**. Deployment remains the
single padded `OREGON85.UZE`, including its appended asset and executable payload.

## Daily observations (Pass 59)

`--daily-trace` mirrors the original CPU/event loop and observes line boundaries
3200/3207/3260, yielding 99 daily triplets. All original frame/low-RAM records
and 648 RAM/video snapshots remain identical. `build_daily_vectors.py` verifies
provenance and produces committed native regression inputs; no local emulator
or firmware is needed to run those native checks. See `DAILY_SIMULATION.md`.

## Random observations (Pass 60)

`--rng-trace` observes RND arguments and before/after seeds without altering the
game. All 2,362 transitions are retained in `tests/fixtures/random_original.json`
and matched by production C. The original menu's seed call is RND(-7); default
names and exact post-setup state now match in the live port. Recorded weather
checks match 99 days. See `APPLESOFT_RANDOM.md` for provenance, range/seed limits
and the distinction between a matching generator and unfinished event ordering.

## River trace coverage (Pass 62)

`tools/build_river_vectors.py` reads the existing hash-verified original RNG and
daily captures, without modifying or rerunning the core. It extracts all four
float resolutions, cached river geometry and all CROSS.LIB bank-stroke random
assignments. `tools/verify_river_game.py` compares production C against the
resulting `tests/fixtures/river_original.json`; normal preflight requires no
firmware. The live comparison now continues the same party from the original
departure through both early crossings and the Big Blue camp choice. See
`RIVER_GAMEPLAY.md` for commands, measured results and limitations.

## Trade trace coverage (Pass 63)

`tools/build_trade_vectors.py` reads the existing, hash-verified original RNG
and ordinary snapshots to retain the no-offer trade, four draws, rest day and
Fort Kearney arrival. `tools/verify_trade_game.py` runs in normal preflight.
The live comparison now continues the original departure party through those
illness/trade interactions without reseeding. See `TRADE_GAMEPLAY.md`.

## Landmark and later-route checks (Pass 64)

The native and live comparisons now continue through Chimney Rock and Fort
Laramie. Original frame 13200 brackets Fort Laramie after disk change and talk
selection. The live check additionally opens three landmark scenes, compares
their art bytes, tests music/start-stop and uses keyboard plus joypad without
an input-mode switch. See `LANDMARK_SCENES.md` for controls and scope.
