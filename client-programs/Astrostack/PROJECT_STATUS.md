# Astrostack project status after the audio hardware-test pass

## Practical completion estimate

- Offline single-player/local-versus release: approximately 85-90% complete.
- Full project including production Uzenet transport: approximately 65-70% complete.

These are engineering estimates, not measured test coverage.

## Subsystem status

- Core puzzle gameplay and round/match flow: implemented; needs complete device playthrough and edge-case testing.
- Local versus: implemented; needs two-controller hardware testing.
- CPU opponent: implemented with selectable difficulty and two-ply scoring; needs balance/play testing.
- HUD, pause, result flow, particles, and title flow: implemented; final presentation polish remains optional.
- MIDI music and channel-5 SFX policy: implementation is near complete; real Uzebox/Cuzebox listening and timing verification remains mandatory.
- Build/RAM/timing readiness: host syntax checks have passed, but a real AVR build, `avr-size`, map inspection, and frame-timing test are still required.
- Experimental netplay simulation/session layer: substantial implementation exists.
- Production Uzenet transport/lobby/tunnel integration: not complete; current code assumes an attached UART byte stream.

## Release blockers for an offline/local build

1. Build with the real Uzebox AVR toolchain.
2. Check flash and SRAM usage with `avr-size` and the linker map.
3. Test boot, title, all CPU levels, local versus, pause/quit, repeated rounds, match completion, bombs, large chains, garbage, and loss animation on hardware or Cuzebox.
4. Run the new sound test and tune patches 32-46 where necessary.
5. Confirm no red screen, missed frames, sprite corruption, or audio-induced timing regression during worst-case cascades.

## Additional blockers for a Uzenet release

1. Connect the packet layer to the actual Uzenet room/tunnel protocol.
2. Validate role/session startup against two real endpoints.
3. Test disconnect, reconnect, stale packets, poor links, and long sessions.
4. Confirm UART budgets and automatic prelag on hardware.

## Sequence/pause/frame pass

The falling-piece sequence now uses identical per-well eight-block shuffle bags,
bottom-rise rows use persisted procedural PRNG streams rather than a fixed table,
pause globally freezes gameplay/animation, and the outer well-frame corners are
no longer overwritten by obsolete HUD fields.

## Rising-row, attack-meter, and local-2P pass

Bottom-rise rows now advance through the observed weighted stream until the new
row is score-safe, including matches separated by stars or other non-color
blocks. The extended center channel displays queued incoming rise lines. Local
VERSUS explicitly binds the left and right wells to physical controller ports
P1 and P2 without relying on controller auto-detection. Garbage attacks retain
the original chain-based rule of `chain - 1` lines, with incoming cancellation
applied before outgoing pressure.

## EX sampled-audio gameplay music
- EX uses `data/pcm/title.raw` for title music.
- EX uses `resources/play1.raw` for looping gameplay music.
- EX keeps `data/pcm/score.raw` resident as the scoring sample.
- Title/game music share one SPI-RAM slot; only transitions touch SD.
