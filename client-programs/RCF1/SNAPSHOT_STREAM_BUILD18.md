# RCF1 build 18: opt-in UART snapshot streaming

The shared module now provides SNAPSHOT_STREAM (opcode 38). RCF1 enables it
after race readiness, sends current local/CPU states independently of replies,
and receives remote states independently of uploads. Control transactions
(configuration, purchases, readiness, finish and intermission) keep their tags,
retries and cached replies. RCF1 disables streaming before intermission.

Each simulation tick marks one capture pending. Foreground UART pumping sends
that capture once after the game updates; repeatedly servicing an idle UART
does not send duplicate snapshots. Fresh pending captures replace older ones.
The host always includes its human driver and rotates a CPU through slot two.
UART remains 57600 baud. The existing 32-byte TX ring, 32-byte RX ring,
26-byte request scratch and 42-byte transport state are unchanged.

The physical bridge accepts uploads while a previous output frame is paused
by PA7. A complete control packet waits in one bounded slot and is dispatched
before another asynchronous output. The browser module uses the same endpoint
and waits for its outgoing UART frame to drain before staging another event.
All other games retain the existing behavior unless they explicitly enable
the extension. The current compact codec is restricted to RCF1SNP2/profile 8.
See `custom-firmware/PROTOCOL_V4.md` for packet formats and negotiation.

Build 18 requires the matching new module. Older firmware reports an error
instead of entering streaming mode. Existing released ROMs continue to use
their original command/reply paths with the new firmware. No Room/server
protocol change is required for this UART extension; the earlier build-16
UDP/rate-limit work retains its own deployment requirements.

## Verification

- Controlled two-tab browser test, actual AVR ROM and local Room fixture:
  59.90 host / 60.00 guest UDP updates per 60 emulated fields. Previously the
  build-17 host managed about 50. Both connected setup menus had zero blank
  samples or atlas reloads during 180 cursor-movement samples per client.
- AVR transport: 910407 assembly/reference comparisons and 18688 ring/flow
  comparisons, including escaping, CRC, tag wrap and asynchronous events
  arriving during reliable transactions. Transport state remains 42 bytes.
- Shared firmware tests and address/undefined sanitizers: existing profiles,
  opt-in rejection, ownership, atomic batches, stale epochs, paused output,
  independent uploads, heartbeat/error delivery, disable and reset.
- Actual AVR GP plus four-visible-car/camera pressure: pause/analysis safety,
  a second race in the same session, 699 checked map reads, zero UART overruns,
  exact HSync timing and stack gaps of 48/43 bytes.
- Pressure rendering still measured 57.68 FPS on the host and 60 on the guest;
  snapshot streaming removes a network bottleneck but does not eliminate
  compositor limits. Sprite multiplexing/deadline skips remain under pressure.

The ROM uses 61384/61440 flash bytes, 1752 ordinary SRAM bytes plus 2048 compositor
and 16 palette bytes, preserving the 280-byte static stack reserve.

The ESP8266 application links at 855440 bytes with 62064 bytes remaining in
its application slot. The packaged application is for the recorded 2 MiB
ESP-AT layout. It is not a 1 MiB or ESP32-C3 image. Physical hardware has not
been flashed or tested. Builds and reports are in `build/stream-build18/`.
Public services and downloads have not been changed.
