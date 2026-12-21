# Local Room integration test

`test_room_emulator.py` runs two copies of the packaged `default/SFA2.uze`
against a temporary, real Uzenet Room server. Run it under Ubuntu WSL:

```sh
cd /mnt/c/uzebox-master/demos/SFA2
PYTHONDONTWRITEBYTECODE=1 python3 -u tools/test_room_emulator.py \
  /mnt/c/cuzebox-dev-green-led/cuzebox-ex-main/_obj_/uzenet/linux-release/cuzebox \
  /mnt/c/cuzebox-dev-green-led/cuzebox-ex-main
```

The emulator must be a Linux build with `FLAG_OPENSSL=1`. The test also needs
Python 3, a C compiler, OpenSSL development libraries and the local Room source
at `/mnt/c/uzenet-master`. The ROM must match the symbols and flash image in
`build/audio-fifo`; the script verifies that before starting.

Each run creates `build/network-room/<timestamp>/` with private copies of the
ROM, separate emulator configurations, temporary certificates, a Room binary,
logs and screenshots. The normal `default/config.cfg` is not changed.

The test starts the real Identity service with a private accounts database and
checks that client certificates authenticate as distinct accounts 1001 and 1002.
Each emulator uses an explicit `--config` path. Actual mutual TLS,
UART v4 at 115200 baud, PA7 flow control, matchmaking and authenticated UDP
remain active. It does not use the game's UART fixture or modify game memory.

Normal controller input skips the opening movie, selects Uzenet, chooses
fighters, performs combat actions and exits through the pause menu. At each
`network_step_done` marker, the test compares both instances' canonical game
state. Success requires at least 1,100 matching updates, name exchange,
character selection, the versus screen, combat, agreed exit to the title
screen, and no reported music or sound-effect underruns.

`result.json` is written only on success and includes the ROM and emulator
hashes. A failed run records `failure.txt` and available screenshots/status.
The harness stops its server and emulator processes when it finishes, while
retaining the evidence folder. This is a Linux/WSL integration test; it does
not establish hardware or Internet interoperability.

## Validated run

On 2026-10-20, `build/network-room/20261020-111250/result.json` recorded
1,109 matching updates and successful coordinated exit on both instances.
Combat included movement, attacks and damage (Ken: 144 to 130 HP in the saved
observation). Audio underrun checks passed. This was a play-and-quit test,
not a complete match through a knockout.

The follow-up run `build/network-room/20261020-115151/result.json` also passed
1,109 matching updates and coordinated exit, this time using the real Identity
service and independently authenticated accounts 1001 and 1002. Both audio
underrun checks passed. The previous run's combat screenshots and damage
observation remain in its original evidence folder.
