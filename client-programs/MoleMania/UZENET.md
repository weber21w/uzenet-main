# Mole Mania VS over UzeNet

Select **VS Mode** on both Uzeboxes. The first seat chooses one of the sixteen
original arenas; each player selects their own skill and presses A. Both press
A at the round prompt. Player 1 attacks as Muddy first; the second round swaps
roles. Most cabbages wins, then remaining time breaks a tie. A drawn score and
time produces a draw. Both players can confirm another match at the result.

## Hardware and setup

Each console needs 128 KiB SPI RAM, an SD card with `MOLEMANI.UZE` in its root,
and the existing UzeNet v4 controlled-client firmware on its ESP module. Use the
same game build on both consoles. Wi-Fi, identity credentials and the Room
connection must already be provisioned; the game does not install firmware or
write credentials. PA7 connects to ESP GPIO0; PD3 is the module reset fallback.
SPI RAM uses PA4, so its chip select remains independent of PA7.

The USART starts at the module's saved 9600 baud, enters the PA7 protocol and
switches the session to 57600 baud with one binary request. No AT commands are
sent. RX/TX rings are 64/8 bytes. An exit barrier waits for both consoles at the
same completed step, preserving delayed input for a slower peer; END then
acknowledges session termination. A successful cancel preserves the controlled session for rejoining; a failed cancel resets the module and
returns to its saved baud. B returns from the waiting/error screen.

Matching uses game ID `MOLENET1`, a generated compatibility fingerprint, room
zero (automatic matching), one controller per console, two seats, two bytes per
controller, three frames of input delay, and zero speculative simulation steps. A load
barrier precedes play. Simulation advances only on RUN and uses **both returned
controller samples**, including the delayed local sample. CHECK records every
120 completed steps compare canonical gameplay state. A lost reply retries the
same tag; an explicit WAIT uses a new tag without changing the retained request
arguments. Malformed replies, desync, and a five-second gameplay request timeout
stop simulation and return a link-error screen. Matching waits until canceled.

## Local display prediction (build 14)

The local character is drawn from a temporary `VsActor` copy. Up to two oldest
queued inputs and one current input preview movement; every draw starts again
from the latest confirmed actor. The local walk animation uses the video clock.
The remote actor and all gameplay outcomes remain confirmed. No predicted state
is copied into `MoleVs`, hashed, saved, or used to trigger sounds.

A four-sample FIFO records successful initial EXCHANGE submissions. Retries,
WAIT replies and CHECK transactions do not append inputs. WAIT reuses the same
latched controller sample. Three initial neutral grants drain the configured
delay prefix; later grants retire the oldest sample. Fault tests compare each
returned local input against this queue, including loss and retry scenarios.

Preview is limited to three movement steps and disabled after eight video
fields without a confirmed step. Menus, action/exit inputs, stun, cooldown and
Muddy's held-object/hurt states also suppress it. It respects board geometry and
cabbages, stops before a surface-hole entry or boot collection, and cannot
modify terrain, hit actors, score, advance clocks, or produce sound. Short
corrections can remain visible: this pass rebases directly without smoothing.
It improves local response while preserving lockstep verification; it does not
remove network waits. Both consoles must use the matching new ROM.

CHECK still covers every canonical state byte. Build 14 uses KittyBros's two
order-sensitive sums modulo 65536 instead of a 32-bit multiply per byte, so
periodic verification fits the AVR video deadline. This is a desync checksum,
not authentication. Tests cover every single-bit change, changed byte order,
and rejection of divergent gameplay by the actual CHECK service.

## Controls

| Player | Controls |
| --- | --- |
| Both | D-pad moves; A confirms menus; Start + Select exits a match |
| Stage selection | Player 1 uses the D-pad and A |
| Skill selection | Each player uses Left/Right and A; seven positions, 90 to 30 seconds |
| Muddy | A dives/emerges; walking pushes a cabbage; B grabs the facing cabbage |
| Muddy holding B | Push/pull, or stand to charge and press the desired throw direction |
| Jinbe | A swings the hoe to dig/fill a hole and hit; B throws the hoe; walk to the dropped hoe to retrieve it |

VS has no pause or peeking. A hoe hit costs Muddy five seconds. Hits temporarily
remove an unheld cabbage and permanently remove a held cabbage. A flying hoe
passes over underground Muddy; the close digging swing can hit him there.
Jinbe sees him through open holes. A moving cabbage can stun Jinbe. Underground
boots speed Muddy; surface boots speed Jinbe
and disappear if a hole is dug there. Maggie periodically adds a hole.
Jinbe cannot walk across open holes. Unheld cabbages regrow at the hit
location in three 256-frame stages; a cabbage hit does not dig a hole under
it. Match wins persist through rematches, up to 99 per player.

The rules reference is the [original Nintendo manual, pages 20-23](https://www.gamesdatabase.org/Media/SYSTEM/Nintendo_Game_Boy//Manual/formated/Mole_Mania_-_1996_-_Nintendo.pdf).
The seven skill limits were checked in linked original gameplay (90/60/30 at
the low/middle/high settings). Arenas, rocks, tunnel paths, holes, cabbage and
boot placements, and actor graphics come from linked DX v1.3 runtime captures.
The port uses its own HUD and simulation. Linked original observations verify
the 52-frame swing with impact after 44 frames, 12-frame throw windup,
36-frame recovery, one-pixel-per-frame hoe flight, persistent dropped tool,
and 768-frame cabbage regrowth. Collision tolerances, boot duration and
Maggie's path/animation still need finer original-game comparisons and
physical playtesting.

The original-derived gameplay theme and three dedicated hoe effects now use
native flash audio. Other actions reuse Quest patches; the turn/result screens
use the frontend theme. Original transition cues and hardware sound tuning
remain fidelity work.

## Validation and reproducibility

The test suite distinguishes native rules, graphics, real AVR code and hardware:

- `python tools/test_vs.py`: two complete rounds on all sixteen arenas,
  115,232 paired simulation steps, skill boundaries, cabbage persistence,
  scoring, hoe penalties, boots, role swapping and result ties.
- `python tools/test_vs_audio.py`: the converted three-voice song, loop/rest
  handling, actual C event dispatcher, patch indices and effect priority.
- `python tools/test_spi_backend.py`: actual native game/compositor code with
  checked SPI/FAT stubs, both VS views on every arena and an independent
  RGB332 pixel oracle, including every sprite in four orientations.
- `python tools/test_spi_instructions.py`: linked AVR compositor/SPI instructions
  and scanline budgets. `tools/test_spi_emulator.py` checks actual scanout and
  Quest frame deadlines with UART enabled.
- `python3 tools/test_vs_network.py` under Linux/WSL: the actual game adapter,
  minimal v4 client and ESP endpoint/services, with lost, corrupt and malformed
  events, a stalled player, a silent module and checksum divergence.
- `python3 tools/test_vs_network_avr.py` under Linux/WSL: two actual ROMs, timed
  USART delivery, the PA7 login and baud change answered by the firmware's own
  session code, real endpoint/services, paired gameplay state comparisons,
  audible mixer output with VS music selected on both seats, a lost event,
  damaged uploads, both rounds, leaving and rejoining, a silent module, missed
  video deadlines and stack measurement.
  Only round timer expiration is accelerated by the fixture;
  the native rules test runs complete rounds without acceleration.

Development build 10 passes 1,140 graphics snapshots (26,265,600 checked
pixels), 34,560 room-routing comparisons and 230,400 AVR scanout pixels.
The paired AVR run matched 995 states across both rounds, recovered a lost
reply, handled CHECK WAIT and cancel/rejoin, and recorded no UART overruns
or missed play frames. Minimum measured network stack headroom is 204 bytes.
Its tested ROM SHA-256 is
`853aa54528e9e7719c6ee9579359c363d6235bbb3b87496f927744f1f461beff`.
Both consoles must use build 10. Quest now reaches room 1-15 with the optional
bonus branch; Kangaroon, level completion and saving remain unfinished.
See GAMEPLAY_CHECKLIST.md for remaining Quest and VS fidelity work.

`make test-network` in `default/` builds the ROM and runs both network tests. They
require Linux/WSL, a C compiler, OpenSSL and this repository's `custom-firmware`.
The AVR test also requires AVR GCC, and SDL2 for its emulator. It
builds that emulator in `build/vs-network/` on first use, from the source in
`../Amoebax/default/network-test/emulator`. Run alone, it accepts `--emulator`
for one that is already built, `--firmware` for another firmware tree and `--out`
for another scratch folder. `UZEBOX_ROOT` selects the kernel, as for the ROM.
`--seed N --ticks T` plays a longer random match on arena N mod 16, with much
more digging and throwing. Any video field that misses its deadline, and so is
shown black, fails the test. That includes Muddy's console while he digs in or
comes up: both layers of the arena are loaded before the round starts.
These fixtures use deterministic in-process peer delivery. They do not test
Wi-Fi, live Room/TLS/relay traffic, or physical hardware. Live two-console
testing remains outstanding. The release is identified as `MOLENET1`, development build 10; its catalog
publication receipt is recorded separately.

To regenerate graphics from the user supplied DX cartridge and the official
[TGB Dual libretro core](https://github.com/libretro/tgbdual-libretro):

```sh
python tools/capture_vs_reference.py --core PATH_TO_CORE --rom PATH_TO_DX_ROM
python tools/extract_vs.py build/vs-reference
python tools/build_spi.py
```

This runs two linked Game Boys and captures all sixteen stages and actor poses.
ROMs, the downloaded emulator core and complete save states stay under ignored
`build/`; the game contains decoded art and native AVR code. VS assets are
external in `MOLE.DAT`; normal builds need neither the original cartridge nor
the reference emulator. Compatibility is regenerated from native rules,
transport, and the packed graphics during each build.

`tools/capture_vs_audio.py` captures the gameplay theme and differential hoe
observations using the private linked role-intro and stage-one states. Run
`python tools/build_vs_audio.py --captures build/vs-audio` to convert them.
Normal builds regenerate native audio from the checked-in MIDI and compact
effect observations, without a cartridge, emulator core or save state.

Build 13 adds `tools/test_vs_browser_full.js`, which loads two ROM copies into
separate browser-local emulator filesystems, connects guest sessions to the
public relay and plays both rounds without changing game timers or SRAM.
It then checks rematch, synchronized cancellation and rejoin. ROM selection
uses the emulator's local filesystem/IndexedDB; it does not publish a ROM.
The test records the exact ROM hash, state samples, network failure diagnostics
and screenshots under `build/vs-fidelity-validation/browser-full/`.
Only a report with `passed: true` establishes a completed run. This still
does not replace two physical Uzebox consoles and their Wi-Fi modules.

`tools/test_spi_emulator.py --vs-only --emulator PATH` separately checks AVR
scanout and frame timing through the shared bonus/VS driver with isolated
state setup. It exercises all four directions and Maggie's full visit.
Original-art/rule research for this pass is reproducible with
`tools/audit_vs_reference.py`, `tools/probe_vs_rules.py` and
`tools/probe_vs_motion.py`, followed by `tools/extract_vs.py build/vs-reference`.
These research tools need the private ROM and linked reference capture files.

For the current CUEX headless API, use the newer emulator executable explicitly
(or set `CUEX_EMULATOR`), for example on this workstation:

```powershell
python tools/test_spi_emulator.py --vs-only --headless --emulator C:/cuzebox-dev-green-led/cuzebox-ex-main/cuzebox.exe --out build/vs-cuex-validation
```

The harness batches bounded memory/screenshot reads and records the emulator's
path, SHA-256 and headless setting alongside the ROM hash. Headless screenshots
use the full raster to avoid game-only cropping, with double-scan rows sampled
at their original pixel positions. AVR structure offsets are still compiled
from the actual headers; Windows uses the installed WSL AVR toolchain. Stack
measurements are retained even when the minimum-headroom assertion fails.

`tools/trace_vs_stack.py EMULATOR` uses an SRAM write watchpoint just below the
96-byte headroom boundary, after guard initialization. Its captured call stack
identified the build 14 VS draw-frame problem; separate non-inlined terrain
helpers now pass the CUEX action and Maggie fixtures with 138 bytes untouched.
`--vs-unaligned` on the SPI emulator fixture additionally exercises sixteen
separated, sub-tile actor/action cases. These are isolated rendering fixtures,
not full online gameplay validation.

The browser full-match fixture retains a bounded renderer history and freezes
it at the first observed video miss. If the relay disconnects first, the report
records that outcome without treating it as either a rendering pass or a
reproduced rendering failure.
