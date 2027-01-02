# Gameplay parity handoff — Build47

Start here when continuing gameplay work. Build47 is the current published native
Uzebox/ESP8266 development port at <https://uzenet.us/try/nhl94/>, **not certified
1:1**. Its strongest continuous original-game comparisons supply recorded timing
(10,270 Period 1 updates and 1,747 Period 2 updates). Deployed play intentionally
uses lean steady native cadence (30 Hz `1x2`-field live updates, 60 Hz `2x1`-field
stopped-play and penalty-shot updates, top-of-frame atomic controller reads)
rather than simulating SNES 65816 slowdown or a SNES VRAM tile cache on the ESP8266.

Separate predictive SNES timing research is preserved untouched in `experiments/`:
- [experiments/timing47](experiments/timing47/README.md): pinned candidate beam-timing
  draft, strict reproduction command, exact sprite-header ablation, and CPU/raster
  measurements (historically tested against Build46; distinct from production Build47).
- [experiments/transfer-timing](experiments/transfer-timing/README.md): whole-entry
  queue budgeting, deferred OAM, and phase-local master-cycle/refresh timing matching
  20,406 independently initialized original observations with zero state or clock
  mismatches.
- [experiments/renderer-workload](experiments/renderer-workload/README.md): ordered
  sprite request generation and persistent cache tracking (147,816 requests over 8,343
  updates, zero mismatches across normal and ASan/UBSan checks).

## Identify the Build47 baseline

| Item | Build47 value |
| --- | --- |
| Cartridge | `NHL94.UZE`, 469,688 bytes (Style A default); Style B: 469,656 bytes |
| SHA-256 (Style A) | `badbad4bba488959fc4f69b971fc21dc05a3bdc326cda9559d19eb02f56c5757` |
| Native model / compatibility | `0x3439484e` / `230742304` |
| Room ID / public catalog | `NH94UZ02` / `142` |
| Browser | <https://uzenet.us/try/nhl94/> |
| Isolated browser runtime | `nhl94-build47-fe74e96a0a04.{js,wasm}` |
| Published corresponding source | <https://uzenet.us/try/nhl94/source.zip> |
| Published browser-emulator source | <https://uzenet.us/try/nhl94/emulator-source.tar.gz> |
| AVR flash / SRAM / stack budget | `59,902 / 61,440` B (`1,538` B free) / `3,496 / 3,580` B (`600` B stack budget) |
| Xtensa archive `libnhl94_native.a` | `text=98,794`, `data=1,019`, `bss=1,360`, `999` B DRAM lookup constants |
| Isolated ESP-AT link `esp-at.bin` | `894,880 / 917,504` B (`22,624` B free; SDK/TLS/network untouched) |
| Offline reference VM | `149,814` B code / `9,652 / 9,928` B data (`vm_stack_margin_bytes=827`) |

[release.json](release.json) pins the cartridge. [validation.json](validation.json)
contains all fresh Build47 checks plus explicitly archived Build46 historical
reference items. [source-manifest.json](source-manifest.json) covers the frozen
published Build47 source snapshot.

## Key Build47 changes

1. **Period 1-to-2 & horizontal-mode parity (`src/native/game.c`):** Restored
   `scoreboard_setup_team()` + `SetupTeamForIntermission()`, `SetHor()`/`ClrHor()`
   `SprSort()` and fade handling, `native_start_period()` resets (`brightness=0`,
   `fadein=0`, `Oldrow=0x03e7`, clearing `sfrpl`), and deliberate zero-read/ignore-write
   recovery on omitted SNES display/OAM/tile-cache WRAM `[0x2000, 0x2b40)` for the
   original-ROM `puckstick` double-contact path. Verified against 5 unmodified-ROM
   Intermission transitions (`next`, `overtime`, `finished`, `natural`, `carryover`)
   and 1,747 consecutive Period 2 updates (`7,754,933` bytes, 0 mismatches).
2. **AVR scrolling-BG + sprite renderer optimization (`src/main.c`):** 2-row strip
   batching (`strip[2][64]`), 128-byte SPI writes, solid 8-row HUD skip + compact
   10-byte 32-bit-hashed HUD cache, 8-slot pose crop cache, precomputed tight bands
   and markers, and stack-local clipped `sprite_row[13]`. Active-play rendering
   throughput rose from 54 pictures/240 fields (13.5 fps) in Build46 to **80.7
   pictures/240 fields (~20.2 fps average)** across the 269 active-skating windows
   in the 36,000-field soak (17,981 total delta pictures / ~30.0 fps overall; 0
   black frames, 0 video misses, 0 compositor mismatches).
3. **28-team Match Setup, authentic 1994 jerseys, standalone Shootout & FINAL box
   score (`src/main.c`, `src/coproc/link.c`, `src/native/game.c`, `src/presentation.inc`,
   `tools/build.py`):** 2-page Match Setup menu (`MATCH SETUP` / `Select`) exposes
   all 28 teams with authentic ROM ratings and Uzebox DAC jersey palettes (`pal 3`/`4`
   on rink-unused palette indices 10 & 12; default `MTL` vs `LA` remains pixel-identical
   on `pal 0`/`1`), `PERIOD 5/10/20 MIN` or standalone `MODE SHOOTOUT` (`NHL_FEATURE_SHOOTOUT`,
   5 rounds + sudden death, 25s shot clock, starter lists from `TeamList+0x0C`, rematch),
   penalties, line changes, goalie control, icon passing, and audio SFX toggle. Online
   rooms keep canonical fixed settings while honoring local audio toggles.
4. **Zero-cost constant-cycle procedural Uzebox SFX, live PP HUD & synthetic stadium
   organ (`src/audio.s`, `src/sfx.c`, `src/sfx.h`, `src/native/game.c`):** Exact
   66-cycle branchless 3-channel synthesizer (2 square waves + 16-bit Galois LFSR
   noise writing `OCR2A` at ~15.7 kHz) replaces the 66 idle HSYNC NOP cycles. Driven
   by presentation-only `VIEW_SFX` (`snapshot[58]`): 15 procedural hockey SFX + menu
   blips, live power-play HUD (`HPP`/`VPP`), generic C-major stadium organ arpeggio,
   and goal triumph chord. Zero original ROM samples or copyrighted music embedded;
   zero mutation of `struct G` (`sizeof(g)==5964`) or RNG.

## What the Build47 tests establish

| Category | Build47 result | Scope / limit |
| --- | --- | --- |
| Period 1 recorded-schedule replay (`check_stream_timing`) | 10,270 updates, 238 fields, 45,588,530 B, 0 mismatches | Recorded clocks and raw input sampling supplied |
| Period 2 recorded-schedule replay (`check_period2_timing`) | 1,747 updates, 238 fields, 7,754,933 B, 0 mismatches | Recorded clocks supplied after Period 2 start |
| Period 1-to-2 Intermission transitions (`check_period_transition`) | 5 unmodified-ROM fixtures (`next`, `overtime`, `finished`, `natural`, `carryover`), 0 mismatches | Exited naturally via Start; `UpdateScores()` ticker omitted |
| Active/idle/rules/goalie/RNG/fade/presentation host checks | All 15 host suites pass with 0 mismatches | Recorded clocks or targeted restored phases |
| C/VM & firmware adapter (`check_model`, `check_native_profile`) | 21,000 packets each (icons off & on), 0 mismatches, `vm_stack_margin_bytes=827` | Model/VM/firmware execution equivalence |
| Sanitizers & soak (`check_native_memory`, `check_native_soak`) | ASan+UBSan 50,000 packets; 128 seeds / 3.2M calls; 0 faults | Memory safety and field-accounting invariants |
| AVR emulator, Match Setup/audio & Shootout (`check_emulator` A/B, `check_setup_and_audio`, `check_shootout_and_polish`, `check_presentation_display`) | Exact 1,820 cycles/scanline, `first_pixel_cycle=315`, 0 compositor mismatches, `STACK_PROBE` `floor_hits=0` (`265–270` B margin), custom BOS/HFD pixels verified | Explicit `CU_NHL94_NATIVE_US=8000` delay assumption |
| Renderer throughput & soak (`check_display`, `check_soak --frames 36000`) | 262 pictures/240 fields (`after_view_flags=1`), 17,981 delta pictures/36,000 fields (80.7 active-play pictures/240 fields), 0 black frames/misses/errors | Explicit `CU_NHL94_NATIVE_US=8000`; software emulator |
| Four native AVR peers (`check_four`) | 4 matching checkpoints, icon passing exercised, 416–486 pictures | Private Room TLS + UDP emulator test, not 4 browsers or hardware |
| Live web emulator (`https://uzenet.us/try/nhl94/`) | Build47 WASM load, visible audio toggle, Match Setup (`NJ` vs `LA`) + Shootout + pause/resume, Local skating + pause, guest relay connect, 0 console errors | In-browser guest match start cut short on wrap-up; 4-browser sync untested |

## Reproduce the useful checks

From `client-programs/NHL94`, host reference and sanitizer gates need only Python3 and a host C compiler:

```sh
python3 tools/check_stream_timing.py --build build/parity
python3 tools/check_period2_timing.py --build build/parity
python3 tools/check_period_transition.py --build build/parity
python3 tools/check_input_timing.py --build build/parity
python3 tools/check_idle_timing.py --build build/parity
python3 tools/check_shot_continuous.py --build build/parity
python3 tools/check_rules_reference.py --build build/parity
python3 tools/check_goalie_live.py --build build/parity
python3 tools/check_goalie_stoppage.py --build build/parity
python3 tools/check_fade_timing.py --build build/parity
python3 tools/check_rng.py --build build/parity
python3 tools/check_crowd_rng.py --build build/parity
python3 tools/check_native_memory.py --build build/parity
python3 tools/check_native_soak.py --build build/parity
```

Full cartridge, VM, and CUzeBoxEX integration commands are documented in [README.md](README.md).
Always pass `CU_NHL94_NATIVE_US=8000` explicitly and report that assumption.

## Remaining scope limits

- Whole-match 1:1 timing certification is not claimed (deployed play uses lean steady native cadence).
- `UpdateScores()` playoff-ticker RNG advancement across Intermission is omitted in exhibition mode.
- Playoff progression and line editing remain unexposed.
- Physical ESP8266/Uzebox hardware timing, audio/video output, Wi-Fi/TLS margins, and four-browser synchronization remain untested.
