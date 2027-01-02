# Gameplay parity handoff — published Build48 / candidate Build49

Start here when continuing gameplay work. The current source includes candidate
Build49 corrections, described in [docs/CONTINUITY49.md](docs/CONTINUITY49.md),
with machine-readable evidence in `tests/results/continuity49/`. They fix the
missing `ScreenOn` fade reset, successive puck-contact context/RNG, and the
native series table overrun/clinch lookup. The complete Period 2 replay now
matches 14,233 returning updates / 63,180,287 bytes, including ASan/UBSan; all
17 host gates and the 21,000-packet C/VM and firmware-adapter comparisons pass.
The third-period startup replay also matches 1,181 updates under ASan/UBSan;
the rest of Period 3 and overtime still need continuous captures. Production
cadence is unchanged.

Candidate49 also passes the 36,000-field AVR soak (18,000 input packets,
0 model/UART/video errors or stack-floor hits; 504-byte STACK_PROBE margin)
and display sampling (95 pictures/240 fields, no sampled black fields),
using the explicit 8,000 us native-delay assumption. This does not resolve
the separate four-player fault below.

**Candidate49 is not live.** The published cartridge/release metadata below
remain Build48. A first private four-AVR test encountered UART error24 with
17 receive faults at one peer; its traced retry passed four state checkpoints.
The transport root cause is still open, so do not claim all integration runs
were clean or promote the live release from this evidence alone. The candidate
uses compatibility `220474701`; a matching rebuilt ESP profile/emulator is
required. Its single padded UZE is pinned by `candidates/build49.json`.

Build48 is the current published native
Uzebox/ESP8266 development port at <https://uzenet.us/try/nhl94/>, **not certified
1:1**. Its strongest continuous original-game comparisons supply recorded timing
(10,270 Period 1 updates and 1,747 Period 2 updates). Deployed play intentionally
uses lean steady native cadence (30 Hz `1x2`-field live updates, 60 Hz `2x1`-field
stopped-play and penalty-shot updates, top-of-frame atomic controller reads)
rather than simulating SNES 65816 slowdown or a SNES VRAM tile cache on the ESP8266.

Separate predictive SNES timing research is preserved untouched in `experiments/`:
- [experiments/timing47](experiments/timing47/README.md): pinned candidate beam-timing
  draft, strict reproduction command, exact sprite-header ablation, and CPU/raster
  measurements (historically tested against Build46; distinct from production Build47/48).
- [experiments/transfer-timing](experiments/transfer-timing/README.md): whole-entry
  queue budgeting, deferred OAM, and phase-local master-cycle/refresh timing matching
  20,406 independently initialized original observations with zero state or clock
  mismatches.
- [experiments/renderer-workload](experiments/renderer-workload/README.md): ordered
  sprite request generation and persistent cache tracking (147,816 requests over 8,343
  updates, zero mismatches across normal and ASan/UBSan checks).

## Identify the Build48 baseline

| Item | Build48 value |
| --- | --- |
| Cartridge | `NHL94.UZE`, 469,688 bytes (Style A default); Style B: 469,656 bytes |
| SHA-256 (Style A) | `a410e5c7a95960f8c822f751b14b15ca7e80074b6f667ff7697db7ffb1cadfee` |
| Native model / compatibility | `0x3439484e` / `3260511604` |
| Room ID / public catalog | `NH94UZ02` / `142` |
| Browser | <https://uzenet.us/try/nhl94/> |
| Isolated browser runtime | `nhl94-build48-88cd6397abc4.{js,wasm}` |
| Published corresponding source | <https://uzenet.us/try/nhl94/source.zip> |
| Published browser-emulator source | <https://uzenet.us/try/nhl94/emulator-source.tar.gz> |
| AVR flash / SRAM / stack budget | `61,308 / 61,440` B (`132` B free) / `3,246 / 3,580` B (`850` B stack budget; `506–512` B live `STACK_PROBE` margin) |
| Xtensa archive `libnhl94_native.a` | `text=100,511`, `data=1,019`, `bss=1,368`, `999` B DRAM lookup constants |
| Isolated ESP-AT link `esp-at.bin` | `896,400 / 917,504` B (`21,104` B free; SDK/TLS/network untouched) |
| Offline reference VM | `152,366` B code / `9,660 / 9,928` B data (`vm_stack_margin_bytes=827`) |

[release.json](release.json) pins the cartridge. [validation.json](validation.json)
contains all fresh Build48 checks plus explicitly archived Build46 historical
reference items. [source-manifest.json](source-manifest.json) covers the frozen
published Build48 source snapshot. Current-source hashes for candidate49 are recorded separately in
`candidates/source-manifest49.json`; the root manifest remains the published
Build48 snapshot.

## Key Build48 additions (on top of Build47)

1. **AVR `.data` -> `PROGMEM` SRAM reclamation (`src/main.c`, `tools/build.py`):**
   Reclaimed `250` B of AVR static SRAM (`3,496` -> `3,246` B, raising `avr_stack_budget`
   from `600` to `850` B and measured `STACK_PROBE` margin from `265–270` B to `506–512` B)
   and applied `-mcall-prologues` to non-renderer AVR C units while keeping `main.c` at full speed.
2. **Authentic 28-team live HUD & flashing red goal light (`src/main.c`):**
   Live HUD displays actual team abbreviations (`LA 0 MTL 0 P1 5:00`, `OT`, `HPP`/`VPP`,
   `HFD 0 BOS 0 R1 0:25`) and flashes the HUD bar red (`0x44`) on goal stoppages.
3. **Goal/Hat-Trick/PPG/SHG box, Injury box & live on-ice Line Change HUD (`src/native/game.c`, `src/native/presentation.h`, `src/presentation.inc`):**
   - `ShowGoalBox()` latches scorer and assist jersey numbers from `TeamList`/`ScoreSum`,
     PPG/SHG strength, and Hat Trick flags into presentation-only BSS (zero `struct G` or RNG
     mutation), rendered in `VIEW_STOP_DETAIL` without enlarging the 120-byte live packet.
   - `ShowInjuryBox()` latches injured player jersey, side, and `OUT PERIOD`/`OUT GAME`.
   - Active manual line-change boxes (`LINES ON`, `Select`) expose `getlchoice(t*2, 0..2)`
     via `VIEW_LINE_CHANGE` and render a compact top bar (`MTL Y:SC1 B:SC2 A:CHK` / `PP`/`PK`).
4. **Playoff 7-Game Series & 3-page `FINAL` summary (`src/native/game.c`, `src/coproc/link.{c,h}`, `src/main.c`):**
   - Match Setup `PLAYOFF 7-GAME` mode (`NHL_FEATURE_PLAYOFF` -> `g.OptPlayMode = 1`) enables
     endless sudden-death overtime, persistent `native_series_w[2]` series wins across Start
     rematches, authentic `playoffRoundIdx = 3` / `gspotwins` clincher triggering the original
     `astanley` Stanley Cup celebration on win 4, and clean 0–0 reset for the next series.
   - `step_packet()` now fetches the full 280-byte snapshot on `FINAL` (`snapshot[2] & 5`),
     powering a `Select`-cycled 3-page `FINAL` screen: Box Score / Playoff Series, deterministic
     **3 Stars of the Game**, and **Final Team Stats**.

## What the Build48 tests establish

| Category | Build48 result | Scope / limit |
| --- | --- | --- |
| Period 1 & 2 recorded-schedule replays (`check_stream_timing`, `check_period2_timing`) | 10,270 P1 updates (45.6 MB) & 1,747 P2 updates (7.8 MB), 238 fields, 0 mismatches | Recorded clocks and raw input sampling supplied |
| Period 1-to-2 Intermission transitions (`check_period_transition`) | 5 unmodified-ROM fixtures (`next`, `overtime`, `finished`, `natural`, `carryover`), 0 mismatches | Exited naturally via Start; `UpdateScores()` ticker omitted |
| Active/idle/rules/goalie/RNG/fade/presentation host checks | All 15 host suites pass with 0 mismatches | Recorded clocks or targeted restored phases |
| C/VM & firmware adapter (`check_model`, `check_native_profile`) | 21,000 packets each (icons off & on), 0 mismatches, `vm_stack_margin_bytes=827` | Model/VM/firmware execution equivalence |
| Sanitizers & soak (`check_native_memory`, `check_native_soak`) | ASan+UBSan 50,000 packets; 128 seeds / 3.2M calls; 0 faults | Memory safety and field-accounting invariants |
| Broadcast, Playoff, Shootout, Audio & Emulator (`check_broadcast_and_playoff`, `check_shootout_and_polish`, `check_setup_and_audio`, `check_emulator` A/B, `check_presentation_display`) | Exact 1,820 cycles/line, `first_pixel_cycle=315`, 294,912 presentation pixels (0 mismatches), `STACK_PROBE` `floor_hits=0` (`506–512` B margin) | Explicit `CU_NHL94_NATIVE_US=8000` delay assumption |
| Renderer throughput & soak (`check_display`, `check_soak --frames 36000`) | **95 pictures/240 fields (`23.75` fps pure live play)**, 18,024 delta pictures/36,000 fields (81.3 active-play pictures/240 fields), 0 black frames/misses/errors | Explicit `CU_NHL94_NATIVE_US=8000`; software emulator |
| Four native AVR peers (`check_four`) | 4 matching checkpoints, icon passing exercised, 356–361 pictures | Private Room TLS + UDP emulator test, not 4 browsers or hardware |
| Browser UART C harness & live HTTP checksums | 1,000 browser UART packets + baud guard + 1-byte PA7 cap passed (`0` failures); all live `uzenet.us` endpoints verified by SHA-256 | Headless browser click-through skipped for Build48 (native CUzeBoxEX suite covers all AVR/UI paths) |

## Remaining scope limits

- Whole-match 1:1 timing certification is not claimed (deployed play uses lean steady native cadence).
- `UpdateScores()` playoff-ticker RNG advancement across Intermission is omitted in exhibition mode.
- Full 16-team multi-round playoff bracket and pregame line editing remain unexposed.
- Physical ESP8266/Uzebox hardware timing, audio/video output, Wi-Fi/TLS margins, and four-browser synchronization remain untested.
