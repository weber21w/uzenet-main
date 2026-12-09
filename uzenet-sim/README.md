# uzenet-sim

`uzenet-sim` is a server used to simulate the behavior of remote Uzebox devices for purposes such as game logic validation, debugging, and headless replay. It allows a developer to test how their Uzebox program will behave under networked multiplayer conditions, including lockstep synchronization and input queuing without needing physical devices or real players.

## Features

- Headless simulation of Uzebox behavior for connected games
- Can simulate:
  - Lockstep-style gameplay (every device receives inputs for the same frame before advancing)
  - Delayed or queued input streams to simulate lag
  - Input echoing for debugging and diagnostics
- Future expansion to support prediction and rollback simulation testing
- Console logging for detailed frame, input, and desync analysis

## Usage

The server listens for incoming simulation control connections, which may be initiated by test scripts, developer tools, or Uzebox development environments. Input data and simulation commands are exchanged via a simple IPC or TCP format (to be documented).

Expected usage pattern:

1. A test harness connects to `uzenet-sim` to register a simulation session.
2. It provides fake or pre-recorded input streams for each simulated player.
3. The server processes simulated game frames, sending frame-level sync updates to each simulated Uzebox session.
4. Logging or statistics are reported to the console or files.

## Intended Clients

- Developer-side simulation runners
- Automated test harnesses for multiplayer logic
- Possible future integration with visual frontend emulators

## Future Enhancements

- Support for rollback-style emulation
- Runtime input injection via command socket
- WebSocket control interface for browser-based orchestration
- Integration with `uzenet-room` to serve as a "ghost client" or replay agent

## Source Location

This service lives in `uzenet-sim/` and currently includes:
- `uzenet-sim-server.c`: Main server logic (to be developed or stubbed initially)
- `Makefile`: Build instructions

## Build Instructions

```bash
cd uzenet-sim
make
```

## License

Same as Uzenet core – MIT-style license.

## ESP/client-certificate simulator

`uzenet-cert-client.py` is a host-side stand-in for the ESP8266 TLS path. It can
perform the one-time certificate + device-code association and then a normal
certificate-only ROM probe. This lets server/authentication work continue
without Uzebox or ESP8266 hardware.

```sh
./uzenet-cert-client.py uzenet.example.net --cert client.crt --key client.key --code 12345678
./uzenet-cert-client.py uzenet.example.net --cert client.crt --key client.key
```

Use `--ca server-ca.pem` when testing a future `CIPSSLCCONF=3`-style configuration.
Without `--ca` it intentionally mirrors the current client-certificate-only
`CIPSSLCCONF=1` setup.

## UzeSpy official-ROM integration tests

Two software-only tests exercise the production Room/updater/Radio path without
an ESP8266 or Uzebox:

- `test_uzespy_official_update_e2e.py` starts the actual Identity, Room,
  `uzenet-roms`, and Radio-v5 daemons with a temporary database and TLS client
  certificate. It binds the certificate once, logs in certificate-only, streams
  the official ROM through tunnel 5, rejects a deliberately corrupted staged
  image while preserving the old ROM, commits a good image atomically, and then
  verifies Radio v5 `Ping`/`PONG` before and after a fresh TLS reconnect.
- `test_fake_esp_uzespy_flow.py` adds `fake_esp_at.py` between the client and Room.
  The fake AT bridge boots at persistent 9600 baud, can deliberately lose the
  boot `CONNECT` text, fragments TLS receive data into small `+IPD` records,
  implements `CIPSEND`, permits only nonpersistent `UART_CUR`, and models
  ESP-AT 2.3 firmware-owned saved-TLS reconnect. The test proves updater and Radio traffic survive that
  serial framing and that reconnect returns the live UART to the 9600 boot
  default without any `UART_DEF` operation from the client.

Run both with:

```sh
cd uzenet-sim
./run-uzespy-integration-tests.sh
```

The updater daemon is intentionally left at its production 10 ms ROM-chunk
pacing in these tests. A 1 ms stress experiment can overflow Room's
message-preserving sidecar queue and drop whole updater frames; that is a useful
stress condition, not a safe production pacing value.


## Forum-invite first-run integration test

`test_invite_first_run_e2e.py` exercises the supported production onboarding
path without hardware. It starts a fresh account database, creates/redeems a
forum invitation over the real enrollment TLS service, starts Identity + Room +
Radio, uses the returned client keypair for the first certificate-only Room
probe, verifies atomic activation, negotiates Radio v5 (`03FF`), receives the
factory Favorites, tunes favorite 0 (ZZAP) using Radio's deterministic test
stream, and finally proves a clean certificate-only reconnect.

```sh
make test-first-run
```

`make test` runs this first-run path followed by the existing UzeSpy updater and
fake-ESP integration flows.
