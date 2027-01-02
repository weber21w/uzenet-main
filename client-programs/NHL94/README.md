# NHL94 — Uzebox / ESP8266 native development port

Gameplay-first development port with four-console uzenet play and original numeric player ratings and match statistics. The ESP8266 executes the gameplay model as compiled C; the AVR handles controllers and SPI RAM video. No SNES emulator runs in the cartridge.

This build is **not yet certified 1:1**. See [the fidelity record](docs/FIDELITY.md) for tested behavior and remaining gaps. Title and selection work remain secondary.

Adapted native C by [iDNi Studios](https://github.com/abdulahmad/NHL94SNES-C-Port), based on [Abdul Ahmad's NHL94SNES](https://github.com/abdulahmad/NHL94SNES). Original game/artwork: Electronic Arts and its development team. Additional credits include chaos, StaticEck, McMarkis/Mhopkinsinc, Drezz, smozoma and kingraph. The uzenet and SPI split draws on MegaBomber and SuperSmashTV by Lee Weber and contributors. Full notices and licenses: [ATTRIBUTIONS.md](ATTRIBUTIONS.md).

## Deployment

Copy only **NHL94.UZE** to the SD card, keeping that filename. Its padded program and appended asset/data payload are packaged with packrom `dependency=`. No ROM, graphics pack or separate runtime data file belongs on the card.

Requires ATmega644 Uzebox, 128 KiB SPI RAM and an ESP8266 with at least 4 MiB flash, UART-v4/Ready-start support, 8 KiB arena and the matching compiled NHL94 profile. The managed resource cache uses 374520 bytes. The linked firmware application fits its existing slot; physical hardware has not been tested. See [firmware preparation](docs/FIRMWARE.md). The game never flashes firmware or changes stored Wi-Fi credentials.

UZENET4 is the default menu choice. Each console supplies controller1. After everyone joins, release Start and press it again to mark ready. Seat1/3 share the home team, seat2/4 the visitors; other players use AI. Confirmed inputs are synchronized and periodic hashes detect disagreement. Reconnection and mid-match membership changes are not implemented.

Local mode supports one human, or two opposing humans when controller2 holds Start as controller1 enters. ESP8266 is still required. Select **MATCH SETUP** on the title screen (or press Select) to choose any of the 28 teams (with numeric team ratings and authentic 1994 Uzebox DAC jersey colors), regular period length (`5/10/20 MIN`), **PLAYOFF 7-GAME** mode (best-of-7 series with endless sudden-death overtime and original Stanley Cup clincher celebration), **STANLEY CUP 16T** mode (4-round 16-team knockout tournament from Quarterfinals to Stanley Cup Finals with dynamic per-round opponent jerseys and endless sudden-death OT), or standalone **SHOOTOUT** mode (5 rounds + sudden death, 25-second shot clock, rematch), penalties (off/on/no offsides), line changes (off/on/auto), goalie control (auto/manual), icon passing (on/off), and procedural Uzebox SFX audio (on/off). Online rooms continue to use canonical fixed match settings across all four consoles while honoring each player's local audio toggle.

Procedural Uzebox SFX (passes, shots, pokes, saves, checks, boards, goal post ping, shattering glass, whistles, period buzzer, dual-blast goal horn + triumph chord, generic C-major stadium organ arpeggio on openings/power plays, and menu blips) are synthesized on the ATmega644 inside the 66 idle HSYNC cycles via two 16-bit square oscillators and a 16-bit LFSR noise generator writing Timer2 PWM (`OCR2A`). No original ROM music or audio samples are embedded. The live HUD displays real team abbreviations, period/OT clock, live power-play side (`HPP`/`VPP`), and a flashing red goal-light accent on goals. Stoppage banners show Goal/Hat-Trick/PPG/SHG scorer and assists, Injury duration (`OUT PERIOD`/`OUT GAME`), icing/offside, and assessed penalties. When manual line changes (`LINES ON`) are open via `Select`, a compact top bar displays the team's `Y`/`B`/`A` line choices (`SC1`/`SC2`/`CHK`/`PP1`/`PP2`/`PK1`/`PK2`). Between periods, a broadcast **Intermission Summary** shows period score, Shots, Hits, and Faceoffs (skip anytime with `Start`, or auto-advances after ~6 seconds). Finished matches display a `Select`-cycled **FINAL** summary covering Box Score / Playoff Series / Stanley Cup Bracket status, **3 Stars of the Game**, and **Final Team Stats** before rematch.

## Controls and statistics

Local starting randomness now follows Start timing, instead of repeating seed1 each session. Online uses the shared room seed.

D-pad skates; original B/A/Y/X/L/R/Select/Start bits reach the model. B passes/selects, A shoots, Y checks/bursts, and Start pauses. Full control behavior follows the original routines.

Hold **L** while carrying the puck to show **B/A/Y/X** above eligible teammates, then press the recipient's button to pass. Release L for the original controls. The launch, receiver movement and pass statistics use the original routines. Player arrows and pass-button borders pulse between seat color and white. The puck has a compact highlighted outline; its ground shadow pulses while it is airborne.

Faceoffs show the original centers/referee animation in a separate inset, including the referee body from the static background layer, driven by the existing drop state. Called icing and offside stoppages show **ICING** and **OFF SIDES** during the delay. Penalty stoppages list the assessed type, original jersey number, HOME/AWAY side and awarded time. Coincidental penalties appear together; more than three records cycle through pages every two seconds. Presentation does not shorten or extend the stoppage or change penalty clocks.

While paused, Select cycles team stats, anonymous roster stats and raw rating codes. Up/Down changes page, Y switches team and A selects the player shown in the ratings view. Weight class and energy are shown there; the twelve codes are the cartridge's values, not a fabricated100-point scale. Goalie rows show goals/shots against.

X opens/closes synchronized gameplay settings: Up/Down selects, A/B applies, Left/Right also changes the goalie selection. Options cover goalie control, defense control, substitution/pulling, timeout (once per team during a stoppage), and **EDIT LINES** (interactive line editor for all 7 lines `SC1`–`PK2`: Up/Down picks `LW/C/RW/LD/RD`, Left/Right/A/B swaps any healthy roster skater without duplicates, Y/L/R cycles lines, HUD shows speed/shot/energy%, X returns). Start resumes. Pause ownership can transfer after the original idle interval.

## Build

Python3, avr-gcc/avr-libc/binutils and g++ are required. Sources, compiler and kernel subset are included; normal cartridge builds need neither a ROM nor network access.

```sh
python3 tools/build.py --out build
# Optional alternate chunky sprites; also produces one self-contained cartridge:
python3 tools/build.py --out build-b --sprite-style B
```

The deployment artifact is `build/NHL94.UZE`; other build files are intermediate. The build verifies padding, dependency size, CRC and exact appended bytes.

Sprite treatment A is the default; treatment B remains in `assets/allposes-b.4bpp` and can be selected at build time. Both retain the 24×24 cells and original animation/physics anchors. Identical pose crops share payload offsets losslessly. The complete faceoff layer occupies 2686 bytes of AVR flash and does not require extra SPI RAM.

The entire arena is authored directly on its 192×340 grid: coherent spectator rows, stairs, continuous boards and glass, benches, penalty boxes, clean ice, solid markings and a generic crossed-stick center crest. `assets/rink-reference.4bpp` preserves the original sampled layout. Regenerate the background with `python3 tools/redraw_rink.py --assets assets`; `python3 tools/redraw_nets.py` regenerates the red goal frames and white mesh in the original net cells. Geometry, anchors, shared palette and statistics remain unchanged. All graphics are baked; no runtime drawing or separate SD graphics files are required.

The model and firmware-adapter checks need the normal build and a host C compiler:

```sh
python3 tools/check_model.py --build build
python3 tools/check_native_profile.py --build build
python3 tools/check_native_profile.py --build build --icon-passing
python3 tools/check_presentation.py --build build
python3 tools/check_native_soak.py --build build
python3 tools/check_goalie_stoppage.py --build build
python3 tools/check_goalie_live.py --build build
python3 tools/check_idle_timing.py --build build
python3 tools/check_input_timing.py --build build
python3 tools/check_stream_timing.py --build build
python3 tools/check_period2_timing.py --build build
python3 tools/check_period2_full.py --build build/period2-full --sanitize
python3 tools/check_series_clinch.py --build build/series --sanitize
python3 tools/check_period3_start.py --build build/period3-start --sanitize
python3 tools/check_fade_timing.py --build build
python3 tools/check_native_memory.py --build build
python3 tools/check_rules_reference.py --build build
python3 tools/check_shot_continuous.py --build build
python3 tools/check_rng.py --build build
python3 tools/check_crowd_rng.py --build build
python3 tools/check_continuous.py --build build
python3 tools/check_penalty_stats.py --build build
python3 tools/check_penalty_expiration.py --build build
python3 tools/check_period_transition.py --build build
```

Integration checks require CUzeBoxEX with the same compiled profile/dispatcher and explicit native-delay assumption and a compatible private uzenet server checkout:

```sh
CU_NHL94_NATIVE_US=8000 python3 tools/check_emulator.py --build build --emulator /path/to/cuzebox
CU_NHL94_NATIVE_US=8000 python3 tools/check_setup_and_audio.py --build build --emulator /path/to/cuzebox --out setup-audio-check
CU_NHL94_NATIVE_US=8000 python3 tools/check_cup_lines_intermission.py --build build --emulator /path/to/cuzebox --out cup-lines-intermission-check
CU_NHL94_NATIVE_US=8000 python3 tools/check_broadcast_and_playoff.py --build build --emulator /path/to/cuzebox --out broadcast-playoff-check
CU_NHL94_NATIVE_US=8000 python3 tools/check_shootout_and_polish.py --build build --emulator /path/to/cuzebox --out shootout-polish-check
CU_NHL94_NATIVE_US=8000 python3 tools/check_presentation_display.py --build build --emulator /path/to/cuzebox --out presentation-check
CU_NHL94_NATIVE_US=8000 python3 tools/check_display.py --build build --emulator /path/to/cuzebox --out display-check
CU_NHL94_NATIVE_US=8000 python3 tools/check_soak.py --build build --emulator /path/to/cuzebox --out soak-check --frames 36000
CU_NHL94_NATIVE_US=8000 python3 tools/check_four.py --build build --emulator /path/to/cuzebox --server-root /path/to/uzenet-main-quickfixes
```

`validation.json` records the tested artifact and the scope of each check. Physical hardware has not been tested.
