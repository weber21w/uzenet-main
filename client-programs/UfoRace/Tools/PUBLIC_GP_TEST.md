> Historical build 2026121601 (v1.0.0). For the current late-join release, use
> `LATE_JOIN_TEST.md` and `test_public_latejoin.js`. Catalog entry 48 now follows
> the latest release; the old test requires the archived 1.0.0 source/ROM.

# Public two-player Grand Prix test

`test_public_gp.js` opens two isolated browser guests on `https://uzenet.us/try/`.
It loads official catalog entry 48 and checks its bytes against the local ROM
whose ELF supplies the AVR symbol addresses. The test joins both humans before
readying, confirms a three-race GP with three laps, and leaves the other two
slots under the cartridge's AI control.

Both human seats are driven by ordinary controller events. The road-following
controller reads the local racer and waypoint to choose steering/throttle/brake;
it does not write SRAM, move racers, set lap counters, alter clocks, grant input
or forge network responses. All matchmaking, delayed inputs and race progression
use the real public Room and browser endpoint.

A fresh UART EXCHANGE request is observed after the previous granted simulation
step has committed. Checkpoints contain the network frame number and hashes of
all four racer structures and shared series state. Local UI/pending-input fields
are excluded. Equal committed frames must match; independent browsers may be a
few frames apart when sampled at the same wall-clock time.

Each race must finish all four drivers normally. The consoles must agree on
finish times, places and cumulative points, ready/countdown/next-race transitions,
final standings and return to host setup without restarting the network timeline.
The test also saves scanout images and a machine-readable result.

Keep observation lightweight during a live match. The comparison transfers
compact hashes as JSON strings and reads the actual scanout framebuffer. Exporting the
full raw checkpoint history through Playwright's recursive value serializer can
pause an endpoint long enough to cause a network timeout; raw histories are saved
only after the test. Browser scheduling gaps are recorded for diagnosis.

Requires Node.js, Playwright and Chromium. Set `UFO_CHROMIUM` to an installed
browser when Playwright's bundled version is unavailable. `UFO_PUBLIC_LIBRARY=0`
loads a local candidate cartridge against the same public service. Output defaults
to `release/public-gp/`; `UFO_PUBLIC_OUTPUT` selects another directory.

This qualifies the tested public browser GP, not physical ESP timing or hardware.
