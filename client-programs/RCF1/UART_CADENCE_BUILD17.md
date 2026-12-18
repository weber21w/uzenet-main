# Build 17: UART scheduling and browser update cadence

The renderer was already running at about 60 frames/sec. The AVR's eight-byte
transmit ring held only seven usable bytes and ran dry during visible scanout.
Requests spilled across frame boundaries. Periodic lobby polling also consumed
one in eight racing transactions.

This build gives RCF1 a 32-byte TX ring, immediately pumps up to 32 bytes when
starting a request, and suppresses ordinary lobby polls during racing and pause.
Ready, loading and finishing fences remain urgent; menu/intermission polling
continues. The module maintains its network lease. Human admission remains at
intermission. The UART remains at 57600 baud.

The 24 extra TX bytes are recovered from existing bookkeeping:

| Storage | Bytes recovered |
| --- | ---: |
| Bounded car setup fields | 8 |
| Per-car lap-start/finished-total timestamps share storage | 8 |
| Bounded results flags | 1 |
| Bounded AI steering press duration | 3 |
| Bounded online control fields | 3 |
| Use the series' existing local-driver index | 1 |
| Total | 24 |

Setup snapshots still serialize the same three independent upgrade bytes.
Race snapshots send zero total time until that car finishes; received unfinished
states do not overwrite its lap-start timestamp. The car physics and compositor
layouts remain unchanged.

The linked application uses 60990/61440 flash bytes and 1752 ordinary SRAM bytes,
plus 2048 compositor bytes and 16 palette bytes. The static stack reserve remains
280 bytes. Two native AVR instances retained measured stack gaps of 48 and 43
bytes through pause, analysis and a second GP race, with zero UART overruns.
All 43 release validators and the release identity check passed.

Using two actual AVR ROMs in the browser with the build-16 module candidate and
a controlled local Room fixture, the ten-second measurement was:

| Driver | Previous updates/sec | Build 17 updates/sec |
| --- | ---: | ---: |
| Host (human plus rotating CPU state) | 21.69 | 49.78 |
| Guest (own human state) | 29.90 | 60.00 |

Rates are normalized to 60 emulated fields/sec; the browser also measured about
60 fields/sec in wall time. Both connected setup menus retained their atlas and
display through 180 cursor-movement samples, without blanking or atlas reloads.
The host's larger batch still limits its cadence below 60 updates/sec.

The four-visible-car/camera-motion pressure test measured 59.04/60 FPS. Maximum
update gaps were two/one fields (no consecutive missed fields), with 725 checked
map-cache reads and zero UART overruns. Sprite multiplexing and deadline skips
still occur under pressure; this change does not eliminate that rendering limit.

Artifacts and machine-readable results are in `build/stream-build17/`.
This is a local candidate, not a public deployment. It requires the updated
compact-snapshot module copied into `build/stream-build17/browser/`; the shared module
and relay changes from build 16 retain their separate deployment requirements.
Physical hardware has not been tested.
