# Gameplay parity handoff — Build50

Start here when continuing gameplay work. Build50 is the current published native
Uzebox/ESP8266 development port at <https://uzenet.us/try/nhl94/>, **not certified
1:1**. It unifies the Build49 feature release (16-byte lossless rink deduplication,
Pause Line Editor, 4-round 16-Team Stanley Cup Bracket, Broadcast Intermissions)
with all `continuity49` gameplay fixes documented in [docs/CONTINUITY49.md](docs/CONTINUITY49.md)
(archived evidence preserved in `tests/results/continuity49/` and `candidates/`).

Its strongest continuous original-game comparisons supply recorded timing
(10,270 Period 1 updates, 14,233 full Period 2 updates / `63,180,287` bytes, and
1,181 Period 3 startup updates / `5,242,459` bytes, including ASan/UBSan).
Deployed play intentionally uses lean steady native cadence (30 Hz `1x2`-field
live updates, 60 Hz `2x1`-field stopped-play and penalty-shot updates,
top-of-frame atomic controller reads) rather than simulating SNES 65816 slowdown
or a SNES VRAM tile cache on the ESP8266.

Separate predictive SNES timing research is preserved untouched in `experiments/`:
- [experiments/timing47](experiments/timing47/README.md): pinned candidate beam-timing
  draft, strict reproduction command, exact sprite-header ablation, and CPU/raster
  measurements (historically tested against Build46; distinct from production Build47–50).
- [experiments/transfer-timing](experiments/transfer-timing/README.md): whole-entry
  queue budgeting, deferred OAM, and phase-local master-cycle/refresh timing matching
  20,406 independently initialized original observations with zero state or clock
  mismatches.
- [experiments/renderer-workload](experiments/renderer-workload/README.md): ordered
  sprite request generation and persistent cache tracking (147,816 requests over 8,343
  updates, zero mismatches across normal and ASan/UBSan checks).

## Identify the Build50 baseline

| Item | Build50 value |
| --- | --- |
| Cartridge | `NHL94.UZE`, 469,688 bytes (Style A default); Style B: 469,656 bytes |
| SHA-256 (Style A) | `de147d49f1a2d8564043927521fbb4b756974d0579264c145dbcf8a261a8d4c3` |
| Native model / compatibility | `0x3439484e` / `1187711077` |
| Room ID / public catalog | `NH94UZ02` / `142` |
| Browser | <https://uzenet.us/try/nhl94/> |
| Isolated browser runtime | `nhl94-build50-4d5c41f2293b.{js,wasm}` |
| Published corresponding source | <https://uzenet.us/try/nhl94/source.zip> |
| Published browser-emulator source | <https://uzenet.us/try/nhl94/emulator-source.tar.gz> |
| AVR flash / SRAM / stack budget | `56,492 / 61,440` B (`4,948` B free; `13,290` B rink flash; NO `-mcall-prologues`) / `3,246 / 3,580` B (`850` B stack budget; `501–534` B live `STACK_PROBE` margin) |
| Xtensa archive `libnhl94_native.a` | `text=102,807`, `data=1,024`, `bss=1,396`, `symbols_prefixed=452`, `1,004` B DRAM lookup constants |
| Isolated ESP-AT link `esp-at.bin` | `898,432 / 917,504` B (`19,072` B free; SDK/TLS/network untouched) |
| Offline reference VM | `155,564` B code / `9,696 / 9,928` B data (`vm_stack_margin_bytes=819`) |

[release.json](release.json) pins the cartridge. [validation.json](validation.json)
contains all 35 fresh Build50 checks (plus 3/3 consecutive `check_four` runs) and
explicitly archived Build46 historical reference items. [source-manifest.json](source-manifest.json)
covers the frozen published Build50 source snapshot.

## Key Build50 changes (unifying Build49 + continuity49 on top of Build48)

1. **Continuity49 gameplay accuracy fixes (`src/native/game.c`):**
   - `ScreenOn()` now calls `FadeIn()` whenever `g.brightness != 15`.
   - `native_contact_a0` passes touch/pickup team offset context explicitly across
     `checkpuckcoll()` -> `FallDown()`, removing the `0x2000..0x2b3f` `missing_read` /
     `missing_write` bypass completely so unmapped WRAM accesses always fault.
   - Removed the out-of-bounds `g.gspotwins[8]` write in `native_reset()` and checked
     `native_series_w[g.tmscore[0] < g.tmscore[1]] == 3` in `clockcont_0()`.
2. **Lossless 16-byte `rink_blocks` deduplication (`tools/build.py`, `src/main.c`):**
   Reduced rink block deduplication width from 32 B (`3` blocks/row, `20,034` B) to 16 B
   (`6` blocks/row, `13,290` B — saving `6,744` B of AVR flash with pixel-exact lossless
   roundtrip across `294,912` presentation pixels) and removed `-mcall-prologues` from all
   AVR C translation units.
3. **Interactive Pause Line Editor (`src/native/game.c`, `src/main.c`):**
   Added Row 5 (`-EDIT LINES`) to the Pause `X` Coaching Menu (`native_pause_state = 5 -> 6`).
   Supports all 7 lines (`SC1..PK2`) via `Y`/`L`/`R`, all 5 skater positions (`LW/C/RW/LD/RD`
   mapped via `native_slot_off[5] = {3, 4, 5, 1, 2}`) via `Up`/`Down`, healthy roster swaps
   without duplicates via `Left`/`Right`/`A`/`B` (immediately calling `setpersonel()`), live
   speed/shot/`0–100%` energy HUD (`(en * 100) >> 12` against `0x1000` -> `Y:LN LR:SWP S4 H2 E100`),
   and `X` exit.
4. **Full 4-Round 16-Team Stanley Cup Playoff Bracket (`src/native/game.c`, `src/native/presentation.h`, `src/coproc/link.c`, `src/main.c`):**
   Added `NHL_FEATURE_CUP` (`host_input[25]` bit 3) and Match Setup `STANLEY CUP 16T`
   (`cfg->mode = 2`, shifting `MODE SHOOTOUT` to `cfg->mode = 3` in a 6-option wrap cycle).
   Deterministically seeds 16 teams (`native_cup_teams[16]`), advances `QF -> SF -> CF -> SCF`
   (`playoffRoundIdx = 0..3`, endless sudden-death OT, original `astanley` Cup clincher on
   Round 4 Finals via `bosgames = 7`), refreshes AVR jersey palettes dynamically via `cur_home`/`cur_away`
   between rounds, and reports `RD%u WIN - NEXT RD%u`, `STANLEY CUP CHAMP %s`, or `ELIMINATED RD%u`.
5. **Broadcast Intermission Summary (`src/native/game.c`, `src/native/presentation.h`, `src/coproc/link.c`, `src/presentation.inc`, `src/main.c`):**
   Added `NHL_FEATURE_INTERMISSION` (`host_input[25]` bit 4, enabled by AVR for Local & Online
   non-shootout play; omitted by automated VM/profile harnesses). Pauses cleanly at period end
   (`snapshot[2] |= 64`, triggering a full 280-byte fetch on `snapshot[2] & 69`), showing
   `END P1..P3`, `SOG`, `HIT`, `FO`, and `START FOR P2/P3/OT` with Start skip (after 15-packet
   debounce) or 180-packet auto-advance.

## What the Build50 tests establish (35/35 gates + 3/3 consecutive `check_four` runs passed)

| Category | Build50 result | Scope / limit |
| --- | --- | --- |
| Full Period 2 & Period 3 start replays (`check_period2_full --sanitize`, `check_period3_start --sanitize`) | **14,233** P2 updates (`63,180,287` B) & **1,181** P3 start updates (`5,242,459` B), 238 fields, 0 mismatches, ASan+UBSan clean | Recorded clocks and raw input sampling supplied; rest of Period 3 & OT still need continuous captures |
| Series clinch & bounds (`check_series_clinch --sanitize`) | **10** controlled series cases (both winners, 0..3 wins, clinch/pad release, rematch reset, OT tie), 0 faults, ASan+UBSan clean | Controlled native series logic |
| Period 1 & Period 2 sample replays (`check_stream_timing`, `check_period2_timing`) | 10,270 P1 updates (`45.6` MB) & 1,747 P2 updates (`7.8` MB), 238 fields, 0 mismatches | Recorded clocks and raw input sampling supplied |
| Period 1-to-2 Intermission transitions (`check_period_transition`) | 5 unmodified-ROM fixtures (`next`, `overtime`, `finished`, `natural`, `carryover`), 0 mismatches | Exited naturally via Start; `UpdateScores()` ticker omitted |
| Active/idle/rules/goalie/RNG/fade/presentation host checks | All 15 host suites pass with 0 mismatches | Recorded clocks or targeted restored phases |
| C/VM & firmware adapter (`check_model`, `check_native_profile`) | 21,000 packets each (icons off & on), 0 mismatches, `vm_stack_margin_bytes=819` | Model/VM/firmware execution equivalence |
| Sanitizers & soak (`check_native_memory`, `check_native_soak`) | ASan+UBSan 50,000 packets; 128 seeds / 3.2M calls; 0 faults | Memory safety and field-accounting invariants |
| Cup, Line Editor, Intermission, Broadcast, Playoff, Shootout, Audio & Emulator (`check_cup_lines_intermission`, `check_broadcast_and_playoff`, `check_shootout_and_polish`, `check_setup_and_audio`, `check_emulator` A/B, `check_presentation_display`) | Exact 1,820 cycles/line, `first_pixel_cycle=315`, 294,912 presentation pixels (0 mismatches), `STACK_PROBE` `floor_hits=0` (`501–534` B margin) | Explicit `CU_NHL94_NATIVE_US=8000` delay assumption |
| Renderer throughput & soak (`check_display`, `check_soak --frames 36000`) | 157 pictures/240 fields (`check_display`, `after_view_flags=1`), 12,675 delta / 12,773 total pictures over 36,000 fields (**71.9 active-play pictures/240 fields** across 285 active windows), 0 black frames/misses/errors | Explicit `CU_NHL94_NATIVE_US=8000`; software emulator |
| Four native AVR peers (`check_four`, 3 consecutive runs) | **3/3 runs passed**, 12/12 peers reached 4 matching checkpoints, icon passing exercised, 402–637 pictures, **0 UART faults / 0 errors** | Private Room TLS + UDP emulator test (historical Build48-base `-mcall-prologues` observation archived in `tests/results/continuity49/`); not 4 browsers or hardware |
| Browser UART C harness & live HTTP checksums | 1,000 browser UART packets + baud guard + 1-byte PA7 cap passed (`0` failures); all 10 live `uzenet.us` endpoints verified by SHA-256 | Headless browser click-through skipped (native CUzeBoxEX suite covers all AVR/UI paths) |

## Remaining scope limits

- Whole-match 1:1 timing certification is not claimed (deployed play uses lean steady native cadence).
- Remainder of Period 3 (past update 1,181) and overtime still need continuous captures.
- `UpdateScores()` playoff-ticker RNG advancement across Intermission is omitted.
- Persistent NVS save/resume across console power cycles for multi-round Stanley Cup tournaments is not yet exposed.
- Physical ESP8266/Uzebox hardware timing, audio/video output, Wi-Fi/TLS margins, and four-browser synchronization remain untested.
