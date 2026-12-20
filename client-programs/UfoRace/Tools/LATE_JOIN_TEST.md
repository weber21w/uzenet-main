# UfoRace profile-8 verification

`test_public_profile8.js` uses independent browser contexts, actual AVR
cartridges and the public authenticated Room relay on uzenet.us. It starts
Orbit Cup with normal AI and tests three races (`UFO_TEST_LAPS=1/3/5`).

- Race one: one human and three CPUs; P2 connects and waits during racing.
- Race two: two humans and two CPUs; P3/P4 connect and wait during racing.
- Race three: four humans; every car must finish normally.
- Between rounds: current humans continue, waiting consoles are admitted, and
  next-round configuration gives each newcomer its CPU slot's cumulative points.
- All current humans agree on finalized times, places and points after each
  race. All four return to new-event setup, then receive zero scores when a
  fresh event is selected.

Human-owned cars are driven by ordinary keyboard/controller events using a
read-only road-following diagnostic. The test never writes AVR SRAM, teleports
cars, changes timers/laps or fabricates network replies. Recorded outgoing UART
motion records are matched to remote display observations. Independent owner
physics means whole-world racing states are intentionally asynchronous.

The report records the ROM SHA-256, profile, snapshot size, exact lap count,
admissions with inherited scores, finalized race results and matching remote
snapshots. `public_latejoin_result.json` is the current release's compact report.
Set `UFO_PUBLIC_LIBRARY=0` to load a candidate ROM, `UFO_PUBLIC_URL` for a test
page and `UFO_CHROMIUM` for an installed Chromium executable.

`test_network.py` exercises 280,000 bounded UART snapshots, four local slots,
immutable retries, corrupt/lost replies, tag/time wrap, cancellation and warm
rejoin. Native physics tests cover every cup with three laps, independently
owned cars, seven-tick delivery gaps, CPU takeover and idempotent results.
`test_round_endpoint.py` runs the existing firmware's generic profile-8 commands
against a real local TLS/UDP Room with no new firmware code or game registration.

Distribution remains one padded UFORACE.UZE with embedded data. Browser tests
do not qualify physical ESP electrical behavior or whole-ROM hardware timing.
Historical profile-9 test scripts and patches describe the superseded 1.1
release; no admission-gate command is used or required by 1.2.

For the three-lap 2->4-human scenario, set `UFO_TEST_LAPS=3`,
`UFO_INITIAL_PLAYERS=2`, and `UFO_JOIN_BETWEEN=1`. Race one starts with two
humans and two CPUs. Both newcomers connect at the results screen; the harness
waits for their authenticated pending connections before current humans
continue. They inherit their CPU points for race two, and all four race the
remaining GP rounds. A client still connecting when setup starts correctly
waits for a later boundary, so a button press alone is not treated as admission.
The harness also handles the resident Game Loader, verifies the actual game
menu, and checks that every human owner finishes all three laps.
