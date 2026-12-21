# Marble Madness emulation preview, 2026-12-20

Download: https://uzenet.us/downloads/marble-madness-emulation-preview-20261220/MarbleMadness.uze

Copy only `MarbleMadness.uze` to the SD-card root. The single padded UZE embeds
all six applications and their assets through packrom `dependency=`. Requires
Bootloader 5.0.06+, 128 KiB SPI RAM; online requires compatible UART-v4 firmware.
Aerial uses 224x140 with 51 RAM tiles; other courses 224x160 (Intermediate 46 tiles,
others 39). Seven HUD lines and full-size Aerial artwork remain.

This build retries module-not-ready START responses within the existing 30-second
deadline. Exiting online resets module entry state before the manager replaces
application RAM, allowing a fresh GPIO/UART handshake on the next match.

The actual AVR ROM completes a consecutive solo six-course campaign: 10,086
controller updates, all five real SD handoffs carrying clocks/scores/deaths/RNG,
and ending music. A separate complete Ultimate controller replay checks the
correct results-to-player-menu path and a fresh Practice start. Every update checks
the 352-byte native state, deadline/capacity/error flags and a 64-byte stack guard.
Composite and actual raster pictures are sampled every 120 updates. Finishes,
continues and restart use controllers; no terminal or canonical state is injected.

Fresh dense Aerial2P also passes 1,683 updates with both players finishing, exact
state/composite pixels, sampled raster, no missed fields or tile overflow.
Prior independent match reports remain in the older release folders; their
different ROM hashes are historical evidence, not new exact-ROM qualifications.

Two emulated consoles use the actual ESP/GPIO/UART path, private real Room and
Identity services, temporary accounts, TLS and authenticated UDP. They match,
run 256 synchronized gameplay updates, cancel to the SD manager, then rejoin
and run 128 more in the successful diagnostic test. No UART replies, GPIO, game or terminal states are injected.
The private server changes only loopback binding and metadata logging. This
does not establish production-service or physical-module interoperability.
The passing network run includes metadata-only module/socket stderr diagnostics
and private-server control-opcode logging. The clean build and an emulator-only diagnostic run timed out on rejoin.
The run with additional server-opcode metadata logging passed,
so cancellation/rejoin remains intermittent rather than fully accepted.
That transport discrepancy remains unresolved. Its failure report
is retained beside the instrumented pass, rather than treating it as a clean
network acceptance result.

Actual AVR PWM passes 117,566 output events covering get-ready, live music,
both controllers' pause/resume (sequencer freeze and silent midpoint 128), and
voice mute before menu/SD loading. `verification/marble-emulator-audio.wav` is
digital emulator output. It does not establish analog hardware audio quality.

The original campaign harness assumed final results automatically loaded
Practice. It instead reached the real player menu and timed out waiting for
the wrong label, after all six races and the ending had passed. That raw
failure is preserved. The independent Ultimate/ending/restart controller test
verifies the actual menu-selection path; no failed report is relabeled passed.

The source archive and isolated Git source rebuild this exact ROM; all seven
documented HEX/dependency-bearing UZE images equal the tested freeze. Reports,
controller inputs and verifier source are under `verification/`. Test scripts
reference the original development reference assets; those are not runtime SD
dependencies. Private test credentials are excluded.

Still unqualified: physical Uzebox/SPI RAM/analog audio, two physical consoles
on production Uzenet, and a controller route where both players finish Ultimate.
The previous Ultimate two-player match has blue finishing and red timing out.
Full-game completion remains false. See `HARDWARE_TEST.md` for acceptance checks.

SHA-256: `9c132d18efe8670c21b00ff5fa69635a7cb98ec1c2be949246cba3d4e96b8864`
