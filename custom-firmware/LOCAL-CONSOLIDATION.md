# Combined local ESP8266 firmware, 2026-11-25

## Current installation, 2026-11-29

The installed full-feature firmware is now `79af0ae8`, with universal volatile
16-bit `AT+F` controls (default `0000`) and reset-retained numeric Wi-Fi,
TCP/TLS I/O and TLS handshake failure evidence. Its application is 891,968
bytes, leaving 25,536 bytes in the OTA slot. The source and pinned SDK hooks
passed native and ASan/UBSan tests, including nonblocking retry exclusions,
unchanged return values/errno and diagnostic-page compatibility.

OTA install419 passed independent wire, partition, image MD5, HTTP SHA256 and
running-build checks. The exact original Radio48 flash, EEPROM and fuses were
restored and verified. A user power cycle cleared the recurring post-ISP
no-UART startup state. The old qualified rollback remains in slot0.

Capture420 verified a Wi-Fi authentication failure before association survived
an ESP reset, and all11 forwarded diagnostic pages exactly matched the ESP
wire output, including all four retained pages. Capture421 then received
native47 audio for180.216 seconds with no new underruns, reconnects, packet
drops or UART fault reports. This does not establish long-duration stability
or an established-AP disconnect as the cause of earlier playback stalls.

Current installation evidence: `../build/radio-retained-failures-20261129/HARDWARE-TEST.json`.
`build/LATEST-LOCAL.json` identifies the new candidate and records the remaining
qualification limits. The historical installation records below are retained.

The canonical source is `custom-firmware/`. Radio, BL6 and game conversations
have already contributed to this same tree. The local source audit found 37
historical firmware roots and no source files unique to those snapshots. The
current CUzeBox portable core matches all 32 shared files. No older snapshot
needed to replace newer canonical code.

The previous hardware-qualified package was behind by nine source files. The
complete current source has now been built together against the existing local
ESP-AT 2.3.0.0 checkout and pinned ESP8266 RTOS SDK:

- ESP-AT: `795c42d8f3ddb90544ade142433cec788711270c`
- SDK: `c965e03d2b7418b085c394dc98c6a0d3371c2abd`
- Source build ID: `03f3c94c`
- Application: 886,416 bytes, with 31,088 bytes free in its 917,504-byte OTA slot
- Application SHA-256: `67b2efefcf809888c5d5d341fc2b81864167023ded93eb8cbe2e89eccfc7310e`

Use [the combined application](build/dist/combined-local/esp-at-un.bin) and its
[package report](build/dist/combined-local/package-report.json).
`build/LATEST-LOCAL.json` points to this candidate and records its configuration;
`build/dist/combined-local/SOURCE-AUDIT.json` records the source comparison.

The combined application retains the stock AT command families, provisioning
and OTA layout, UART v4 game endpoint, relay/direct four-player networking,
streaming recovery, heap-free MAC and BL6 boot service. It includes Radio's
verified-peer-chain release, global TCP_NODELAY, fresh TCP source-port selection,
WIFI_PS_NONE/awake policy, retained Wi-Fi/TLS diagnostics, and the newer UART
writer/worker coordination. TLS verification stays enabled.

This build uses the normal six-second beacon timeout and startup tracing. The
15-second beacon comparison, RTC runtime trace, reduced-service Radio baseline,
O2 crypto experiment, fault injection and MAC benchmark remain separate options;
they have not become normal defaults. The deferred beacon-configuration fix is
retained in source for comparison profiles. The separate NONOS AT 1.7 overlay
and ESP32-C3 target remain separate architectures.

The application passed a clean ESP8266 build and packaging/slot checks, host
protocol/bridge tests, ASan/UBSan tests, network-awake/deferred-beacon tests, and
retained-diagnostics checks. Endpoint/minimal-client verification is recorded
alongside those results. Subsequent bench installation and playback results
are recorded below. The older qualified `build/dist/uzebox-pa7` package remains
unchanged. Its qualification record still applies only to that exact image.

The build used an isolated SDK copy. The original SDK's source mirrors,
15-second comparison configuration and build products remain intact. The audit
and original source backup are in
`../build/firmware-consolidation-20261125/`.

To rebuild this exact normal feature profile from the repository root:

```sh
python3 custom-firmware/tools/build_firmware.py \
  --checkout build/firmware-consolidation-20261125/esp-at \
  --output custom-firmware/build/dist/combined-local
```

The build recipe applies the complete canonical overlay and validates source
hashes against its installed SDK copies before packaging. Changes should go
into `custom-firmware/firmware`, `include`, `src`, `client`, and `tools`, rather
than into generated SDK mirrors or old game snapshots.

## Bench installation, 2026-11-25

The combined image `03f3c94c` is now installed in application slot 1. Read-only
preflight312 and install313 passed their independent wire audits. The updater
verified the candidate MD5 (`360d4a1c4522b7a5f4b35f664147b341`), retained rollback
MD5 (`2349d171f2b8bb988a72ae90341c2ae9`), unchanged partition table, slot selection,
and the running build identity. The original Radio33 AVR flash, EEPROM, d3 fuse
and other settings were restored and verified again after boot. No temporary
updater remains installed. The prior experimental ESP image is archived.

Before power cycling, capture314 saw ESP receive-pin activity and video sync,
but no AVR UART commands or SPI clocks. After the user power-cycled the board,
capture315 confirmed four-bit native47 audio at 47,203 Hz over 298,295-baud UART:
20,710 CRC-valid audio packets in 180.216 seconds. Playback was unstable, with
six buffer underruns and five completed reset/reconnect cycles. The client
reported no packet drops or sticky AVR UART faults. Audio timing reports had
zero missed banks and one overlapped refill. A short 0.28 ms scope record showed
regular 63.556–63.558 microsecond sync periods; this does not qualify whole-frame
timing or audible output.

The diagnostics collected after Radio resets the ESP do not establish what
caused the preceding stall. Router behavior, TLS, server pacing and memory
pressure cannot be distinguished by this capture alone. This is a failed
uninterrupted-playback trial, not a hardware performance qualification. The
combined image and Radio33 remain installed. The bench is idle with no active
session marker; the next unused service is 316. Evidence and exact restoration
hashes are in `build/dist/combined-local/HARDWARE-TEST.json`, with the passive
capture under `../build/firmware-consolidation-20261125/capture315/`.

## Hotspot comparison, 2026-11-25

With the same ESP image and Radio33, the hotspot test (capture318) received
native47 audio for600.269 seconds but had10 new underruns and8 completed
reconnections. Its first180.216 seconds had6 underruns, matching the Lumen
trial's initial interval. Signal was strong (-47 to -26dBm), channel6, power
saving off. The network switch did not establish a stable-playback pass.
Feedback-derived consumption was close to the intended47.2kHz rate. The stall
cause remains undetermined; post-reset diagnostics cannot identify the prior
failure. See `../build/firmware-consolidation-20261125/HOTSPOT-COMPARISON.md`
for measurements, limitations and the next investigation. The board remains
on TRENDS-8898DB, bench idle, next service319. No new ROM or ESP flash occurred.
