# UzeNet Radio / server pairing

This working copy targets custom Uzenet UART v4 firmware and Radio protocol v5.
UNTool owns provisioning, saved mutual-TLS passthrough, and the 9600-baud default.
Radio uses the firmware's retained raw TCP/TLS path, without entering the binary
gameplay mode. LINK_PING/PONG verifies the saved connection before the ROM probe.
The shared bootstrap helper guards the temporary 115200-baud change and resumes
the same passthrough connection. Radio uses no AT+UZENET command or +IPD parser.

Run `make host-test` in `default`, then:

```sh
python3 tests/test_playback_emulator.py EMULATOR EMULATOR_SOURCE
```

The Bootlib recovery UI loads UNTOOL.UZE and
UZESPY.UZE. Those utility handoffs are separate from the search/playback test.
Physical ESP UART timing and audible console output require hardware validation.

The companion `../../uzenet-radio/uzenet-radio-server.c` change paces individual
audio packets. Deploy that server change with this client: sending a whole
FFmpeg frame as one burst can overflow the AVR receive ring even when the
average bitrate fits. The integration test builds an isolated copy of that
server; it does not deploy or restart the production service.

Production deployment: build 3 and the packet-pacing server were published to
uzenet.us on 2026-10-23 (2026-10-24 UTC). Official ROM download:
https://uzenet.us/api/roms/7/download . The downloaded ROM SHA-256 matched the
tested build, and the restarted Radio service reconnected to Room. Deployment
backups and results are retained in `/home/ubuntu/releases/radio-20261023` on
the server and `C:/uzenet-master/build/radio-release-20261023` locally. The old
service required systemd's 90-second stop timeout; the new service is active.

Build 4 deployment (2026-10-24 UTC): recovery loads `UNTOOL.UZE`, without
writing an unsupported legacy automatic-return record. Browser guests now
receive `radio.use`. The browser identifies Radio and bridges its transparent
protocol over server-owned TLS, so no saved SSL link is needed in the emulator.
The local Edge test passed guest login, station search, and sustained decoded
audio with zero packet drops or underruns. The public ROM download hash is
`2729c15d36ed6741c2aeebabbe7907b93f3007075dcbcc9fca0c3135c314f095`.
Only the browser bridge was restarted; Radio, Room, and API stayed active.
Deployment backups are in `/home/ubuntu/releases/radio-web-build4-20261023`.
Local deployment evidence is in `C:/uzenet-master/build/radio-web-release`.
The live public browser check also passed: official library build 4, temporary
guest TLS, 16 search results, and decoded station playback with the Web Audio
context running. The observed counters remained at zero drops and underruns.
See `build/radio-web-release/live-browser.json` and `live-browser.png`.

Browser profile update (2026-10-24 UTC): Radio uses a separate `/user/radio.cfg`
and defaults to Classic 2X. The general `/user/config.cfg` is restored for other
cartridges. Profile isolation and persistence passed in Edge, including loading
FrogFeast and returning to Radio. No ROM rebuild or service restart was needed.
The deployed emulator and corresponding source are backed up under
`/home/ubuntu/releases/radio-profile-20261024`. Local checks and screenshots are
in `C:/uzenet-master/build/radio-profile`.

Browser startup fix (2026-10-24 UTC): Radio may reach its saved-SSL-link recovery
screen before the listener clicks Connect. A successful browser Radio TLS
connection now restarts the loaded application directly, bypassing the SD
bootloader, then enables the UART bridge. Poker/gameplay paths are unchanged.
The delayed-connect test reproduced the exact recovery screen after 25 seconds,
then reached station search and audio with zero drops or underruns using the
updated browser assets against production services. Deployment backups are in
`/home/ubuntu/releases/radio-startup-20261024`; test evidence is in
`C:/uzenet-master/build/radio-startup`.
