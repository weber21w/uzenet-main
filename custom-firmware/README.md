# Uzenet custom firmware

The ESP8266 source includes a universal, opt-in feature bitmap. `AT+F=1F`
sets a bare hexadecimal bitmap, `AT+F?` reads it, and `AT+FD?` reads traffic
counters. Independent high bits suspend optional IPv6, mDNS, gratuitous ARP,
SoftAP, provisioning and explicit scans. The mask defaults to zero after reboot;
only the client selects its policy. See [RX_FILTER.md](RX_FILTER.md) for
bits, protected protocols, the pinned parser adapter, and measurement limits.


Development-only networking comparisons are documented in [NETWORK_BENCH.md](NETWORK_BENCH.md). The automatic trial controller is disabled in normal builds and its packages use a separate output directory.

Local multiplayer without the central server—covering **same-router STA LAN discovery** and **completely offline SoftAP direct play** (no Wi-Fi router needed)—is documented in [LAN_ROOM.md](LAN_ROOM.md).

The AT 1.7 `_CUR`/`_DEF` command names are accepted alongside the 2.3 ones; see
[AT17_COMPAT.md](AT17_COMPAT.md).

### Combined local baseline (2026-11-25)

Build `03f3c94c` combines the current Radio, BL6 and game firmware work into one
application. The source was already consolidated; the last qualified package
lagged nine source files. The new local package is
`build/dist/combined-local`, with its source/configuration record in
`build/PREVIOUS-COMBINED-03f3c94c.json`. It links at 886,416 bytes with 31,088 bytes free in
its OTA slot. This image was flashed and played native47 on both tested access
points, but uninterrupted playback failed on both. The older qualified package
remains archived. See [the source audit and build
instructions](LOCAL-CONSOLIDATION.md).

### Bidirectional TCP recovery candidate (2026-11-25)

Candidate `32806c88` preserves the duplicate-ACK count when reverse-direction
data carries the same ACK with an unchanged window and an active retransmission
timer. Data-bearing ACKs are not counted as additional duplicates; new ACKs,
window changes and connection-control flags keep their existing reset behavior.
This policy is gated by `CONFIG_UN_LOW_LATENCY`; the legacy branch is unchanged.

A hotspot capture showed one missing upstream feedback segment holding later
reports for over two seconds despite repeated duplicate ACKs. The pinned lwIP
code clears that counter between pure duplicate ACKs as audio arrives. A real
host build of that stack reproduces the failure and verifies recovery with the
patch, including data-only, window-update and advancing-ACK controls. See
[RFC5681 section3.2](https://www.rfc-editor.org/rfc/rfc5681.html#section-3.2).
Packet capture alone does not locate the original packet loss.

The ESP8266 builder runs `tools/check_tcp_recovery.py CHECKOUT` after applying
the overlay. Add `--sanitize` to run that check with ASan and UBSan. Both policy
branches passed. The separate candidate fits its OTA slot at888096 bytes.
Update326 verified its flash digest, build ID and slot1 selection, preserved
the recovery image, and restored Radio34 with full image/settings verification.
The subsequent startup produced video sync but no AVR UART commands or SPI
clocks, a state previously cleared by a full board power cycle. Playback
qualification awaits that cold start; see
`build/dist/tcp-recovery-32806c88/HARDWARE-TEST.json`.

### Latest startup qualification (2026-11-23)

The standard2MiB package now contains exact hardware-tested build `357de5c4`.
It applies the awake policy before STA_START and retains bounded numeric
Wi-Fi/DHCP/TLS phase tracing. Six reset trials connected first try; normal
Radio13 SSL/115200 startup and video sync passed in run184. Original AVR,
EEPROM, fuses/lock and scope settings were restored. Earlier normal181 failed
before any valid AVR transmission; the cause remains unproven despite successful
repeats after a user power cycle. Failed evidence is retained.

Median TCP40ms and TLS3.444s include2.434s signing. Wi-Fi address acquisition
still varied1.04..14.555s. The separate O2 experiment was slower and is rejected.
See [the startup investigation](../build/radio-startup-phases-20261123/results.json).


### Fewer Wi-Fi tries during a match (2027-01-01)

The closed Wi-Fi library sends an unanswered frame up to 32 times, or for about
one second, and holds back everything behind it. Game packets repeat recent
history, so a fresh packet is worth more than a late one. From `UE_START` until
the match ends, fails or is cancelled, the limit is now 8
(`CONFIG_UN_MATCH_RETRY_LIMIT`). Then it returns to 32. BL6, the coprocessor and
ordinary AT traffic keep 32 throughout.

- **Turn it off:** `build_firmware.py --match-retry-limit 0`. Other values are
  5 to 32. Keep it above 6, because the library only lowers the link rate after
  frames that needed six or more retries.
- **Two counters:** the library counts tries with and without RTS separately, so
  one frame can get more than 8 tries in total.
- **Side effect:** TCP sent during a match also gets fewer tries, and then
  relies on TCP's own retransmission.
- **Not measured yet:** compare lag spikes on a weak signal with the setting on
  and off. Host tests cover only when the limit changes.

### ESP8266 global network defaults (2026-11-23)

The ESP8266 builder now selects `CONFIG_UN_LOW_LATENCY`: new outgoing and
accepted TCP sockets start with `TCP_NODELAY`, and the bridge holds a CPU sleep
lock and selects `WIFI_PS_NONE` at startup, station lifecycle events and TLS
connect entry. Driver calls run outside interrupt critical sections. Existing
explicit socket-option callers remain supported; no saved settings are written.

Automatic TCP source ports draw fresh randomness at allocation time, retaining
lwIP's local collision checks. Packet capture found resets reusing a tuple and
sequence number while the peer retained older TCP state, causing ACK-only
responses to new SYNs and approximately nine-second failed connection attempts.
This change reduces that reuse without changing TCP validation at the server.

Use `--network-policy legacy` for a separate comparison package, or `--output`
to keep a candidate apart from the qualified distribution. `AT+UNSSL?` appends
`+UNNET:enabled,awake_lock,applications,failures,ps_error,ps`; `ps_error=0,ps=0`
confirms actual Wi-Fi power saving is off. Early driver errors remain visible
and the next lifecycle event retries the policy.

Build `652d82e3` passed six reset trials with six first-attempt TLS connects,
actual power saving off and no retained failures. Compared with run156, median
TCP connect time fell from484ms to39ms and median IP-to-TLS-ready time from
15.8s to4.0s. Normal Radio's real SSL/115200 startup and scope SYNC passed;
original AVR/EEPROM/fuses/scope settings were restored. The exact tested image
remains archived, with the original ESP image retained in slot0.
This qualifies startup and stock AT Radio, without a new UDP/BL6 throughput or
physical audio qualification. Wi-Fi association still varies1.0..5.5seconds.
See [the latency investigation](../build/radio-tls-latency-20261123/FINDINGS.txt).

### ESP8266 TLS startup fix (2026-11-23)

The captured startup failures were RAM allocation failures during TLS client
signing (`-0x4310`, RSA private operation plus MPI allocation failure). Standard
2MiB builds now release the parsed server certificate chain after verification,
retaining its digest/public key. Certificate verification remains enabled.

In the six-boot hardware comparison, first-attempt connections improved from
1/6 to6/6, with no retained TLS failures in the fixed run. TLS became ready
6.3–20.0seconds after boot, including Wi-Fi startup. Normal Radio also completed
its real SSL login and115200 startup. Fixed build `d685577e` was verified in slot1 during that trial;
the original was retained in slot0. Original AVR/EEPROM/fuses and scope
settings were restored. This qualifies TLS startup and stock AT Radio, with
no new UDP/BL6 performance claim.

`python3 tools/build_firmware.py` selects the fix for normal2MiB builds.
`--keep-peer-cert` produces a separate compatibility/debug package that keeps
raw peer certificates available through the SDK API. `--release-peer-cert`
produces a separate comparison package with the standard behavior. Special
1MiB and MAC benchmark profiles retain their previous defaults.

See [the investigation](../build/radio-tls-investigation-20261123/FINDINGS.txt),
[measurements](../build/radio-tls-investigation-20261123/results.json), and the
[exact promoted image record](build/dist/uzebox-pa7/HARDWARE-VALIDATION.json).
The application-only OTA path preserves provisioning; do not substitute the
factory erase/install path for an application update.


ESP8266 and ESP32-C3 use separate builds. See [ESP32-C3](ESP32-C3.md) for the C3 profile and its pending hardware validation; the ESP8266 instructions below remain unchanged.

The current prototype adds a PA7/GPIO0-triggered binary game endpoint to Espressif ESP-AT. Existing AT commands, saved TCP/TLS connections, provisioning, certificates, partitions and command families remain intact. There is no AT+UN entry command. SFA2 is the first integration target; up to four player seats can share one to four consoles.

The standard ESP8266 development build now also includes the BL6 bootloader
service: local discovery, cached page update hints, explicit Update & Play,
and bounded fast transfers for complete-file SD installation. It shares the
existing provisioned tunnel and retains the game endpoint and stock AT interface.
The separate 1 MiB profile keeps its existing feature set; BL6 remains opt-in
there because its application slot needs further size work. See the BL6 section
below for the matched loader/server and hardware-validation limits.

**UART v4 is the sole installed game API.** Its contract is [PROTOCOL_V4.md](PROTOCOL_V4.md), and the AVR transport is [client/MINIMAL.md](client/MINIMAL.md). The earlier v3 client is retained only in `tests/reference/v3` for baseline comparisons. The stock AT/TCP interface remains supported outside custom mode.

### Asynchronous high scores (2026-10-27)

Opcode 42 queues submissions and caches eight leaderboard rows on the ESP.
ROM binding, compact 24-bit submissions, mapped names and row reads keep AVR
request storage small. Room and the score sidecar correlate replies per
connection. Existing score/Elo formats remain supported. See [SCORES.md](SCORES.md).
This addition is locally tested; hardware validation and rollout are separate.

### Shared ready-record bursts (2026-10-26)

UART operations 36/37 add bounded bursts within the existing 24-byte payload.
The caller supplies record and data-byte budgets; replies return immediately
with whatever ordered data is ready. Replay requires an explicit acknowledgement
after resimulation and snapshot saves. No AVR transport state or UART ring grows.
See [the burst contract](PROTOCOL_V4.md#bounded-ready-record-bursts-36-37).

| Clients | Current use of the shared endpoint |
| --- | --- |
| FrogFeast | Migrated: four replay frames in one reply, then one completion ACK. |
| ColumnsUzenet | Migrated: up to eight remote input records, bounded by free game queue slots. |
| Zombienator | Migrated: up to two owner records alongside the existing roster. |
| Amoebax, BlockAttack, Megatris | Existing single-record input operations retained; host regressions passed against the new core. |
| SFA2, Outlaw2600, Warlords2600 | Existing gameplay/replay operations remain available; these ROMs have not been migrated or individually rerun for this change. |
| MortalKombat, DoomNew, WolfenduinoEX, Catacombs, MegaBomber | Existing lockstep grants retained; receipt of a burst must not authorize additional simulation ticks. |
| Joust | Existing admission/state-transfer and gameplay operations retained. |
| RCF1 | Compact owner state batches carry one or two lossless 11-byte car records per UART request/reply. Racing UDP batches are replaceable, unacknowledged state; setup/readiness remain reliable. |
| JumpnBump | Existing 14-byte snapshot requests/replies and reliable transport remain supported. The compact racing format is selected only for RCF1's room identity. |
| Radio, FujiNet and other stock AT/TCP clients | AT interface unchanged; no burst migration required. |

The endpoint's legacy/new operation suites pass with address/undefined-behavior
sanitizers. FrogFeast, Columns and Zombienator also pass actual AVR/timed-UART fixtures.
That earlier endpoint build linked at 851,984 bytes with 65,520 bytes free in its slot;
current combined-build measurements are recorded in `build/package-report.json`.
These checks do not establish physical hardware timing or individual regression
coverage of every game. Rebuild the native/browser emulator with the same core
before publishing a migrated ROM; `tools/sync_emulator.py <CUzeBox-root>` updates
the vendored sources, their hash manifest and the adapter dependency timestamp.
No firmware was flashed and no public emulator was deployed by this change.

MegaBomber build 3 adds an opt-in [ready-lockstep lobby (profile 10)](READY_LOCKSTEP.md):
one through four humans ready up, then the game fills remaining seats with CPUs.
It requires matching Room and endpoint support; the CUzeboxEX browser release
embeds the updated endpoint. It does not enable mid-match or round-boundary joins.

Fixed UART commands for [ASCII display names and compact polled status](DISPLAY_STATUS.md)
provide uppercase/custom font mapping without changing stored names.

The ESP now owns:

- START/POLL matchmaking and automatic play initialization through the already provisioned Room TLS connection.
- Ordered UART transaction tags and cached replies. Lost-response retries cannot advance inputs, consume chat or spend push credit twice.
- Input latching, full frame counters, optional 0–8 frame input delay and RUN/WAIT pacing.
- Optional deferred replies: keep waiting inside the ESP and send only useful results, without requiring the AVR to poll WAIT repeatedly.
- Optional repeat-last-input prediction, up to eight frames of rollback exposure, earliest-correction detection, and immutable replay-input cursors.
- Reliable chat/message upload and read cursors, IDs, fragmentation, delivery, backpressure and acknowledgments, separate from game input.
- Authenticated direct UDP hole punching, per-peer relay fallback, retained recovery history, retransmissions and optional newest-plus-three input redundancy.
- Optional automatic initial delay agreement, connection/per-player status,
  and comparison of game-supplied state hashes with a stop on mismatch.
- Saved local-controller profiles plus session player names: set any locally owned seat, query a specific seat,
  and read/write bounded UTF-8 chunks. Metadata has its own reliable queue,
  so unread chat does not block these services.
- Generation-tagged ready/load barriers and whole-session termination, using
  the same metadata lane and UART transaction machinery.

ENTERED includes the baud-derived PA7 pause tail, removing an extra startup transaction. Ordinary EXCHANGE carries local pads and a transaction tag; the reply contains status and all pads to simulate, including latched/delayed local input. The AVR still owns receive-space signaling, CRC/response validation, game state snapshots, game logic and replay side-effect suppression. No snapshots cross UART.

**SFA2 now integrates two-console lockstep through its UZENET title entry.**
The three-byte `UnPad` policy wrapper uses the same transport as the controlled
`um_*` API. Games needing chat interleaving, explicit WAIT, prediction or replay
can use that API directly. SFA2 uses a three-byte game-specific policy, two
bytes per local pad, automatic initial delay capped at four frames,
and redundant UDP inputs. UART reception/transmission runs in the
scanline kernel, with a 32-byte RX ring and the negotiated PA7 pause bound.

The firmware's prediction/correction service is implemented and host-tested;
SFA2 snapshots and rollback remain unimplemented. Physical timing/Wi-Fi
validation and offline/serverless LAN discovery also remain outstanding.
Nothing has been flashed or deployed.

The new optional services are documented in
[PROTOCOL_V4.md](PROTOCOL_V4.md#optional-session-services).
Names are up to 24 UTF-8 bytes per player. Setup software uses PROFILE_SET/GET
before START to persist four local-controller profiles in NVS; they map to
assigned seats automatically. NAME_SET overrides a name for just the session.
SFA2 shows both names before character select using its existing input scratch
and font (uppercase ASCII letters/digits; unsupported glyphs display blank).
No name bytes are added to EXCHANGE. SFA2 submits a CRC-32 of 300 simulation
bytes every 64 agreed steps and exits with a DESYNC message on mismatch.
SFA2 waits for both consoles after scene loads and uses END on pause-menu quit.
The ESP detects mismatched load boundaries and bounds missing-peer waits.
Continuing with fewer players/CPU replacements and trace capture remain future work.

## Measurements

The integrated SFA2 build uses **61,240 flash / 3,834 static SRAM bytes**,
leaving **200 application flash bytes** and **262 bytes for stack**.
Ready/load barriers and session termination add **178 flash bytes and zero
static SRAM bytes** over the preceding name/delay/checksum build. A pixel
loop rewrite saved 2,464 flash bytes while preserving every pixel's timing;
the final game is 1,202 bytes larger than its previous offline build. That net
increase is not the standalone client size. SFA2 networking reserves **102
bytes**: the existing 98-byte transport/rings, three-byte policy wrapper and
one byte for shared audio-hold flags. START temporarily borrows the inactive
input queue.

Two actual AVR emulator instances matched 1,200 game steps from selection
through combat with the real ESP endpoint and an in-process peer link. Tests
include a lost reply, 13 trailing bytes after PA7 pause, a fully escaped
notification, a 90-field slower loader, and disconnect. Observed peak stack was **204 bytes**, leaving
**58 bytes free**, with no UART or audio overruns/underruns. This is an observed
margin in exercised paths, not an all-path bound or a hardware measurement.
SFA2's `build/network-client/results.json` collects the integration evidence.

The matching ESP application is **847,408 bytes**, leaving **70,096 bytes**
in its existing OTA application slot. Barriers and termination add
**1,568 flash bytes** and **48 static ESP RAM bytes** over the saved-profile/
checksum build; the extension's static symbols total 5,380 bytes. This excludes dynamic heap and
task stack.
`build/package-report.json` records source hashes, unchanged AT configuration
and packaged binary. `build/services-validation.json` records this milestone.

### Historical retention-only and standalone probes

The measurements below predate actual SFA2 networking integration and use
different scopes. They remain useful for comparing transport implementations.

The compact adapter keeps the **32-byte RX ring** and uses **98 bytes of
static SRAM** (42 state + 32 RX + 8 TX + 4 indices + 12 request). START borrows
25 exclusive setup bytes through reply/retry completion. Its 23,370 AVR
request/ring checks pass; see `build/compact-avr-validation.json`.

SFA2's offline stack optimization reduces its observed combat peak from
**322 to 191 bytes** (217 before the latest pass), with static SRAM unchanged
at 3,732 bytes. Retaining all compact client paths adds **1,038 flash / 98 SRAM
bytes**: the combined link is **61,076 flash / 3,830 static SRAM**, leaving
**364 flash bytes** and **75 bytes free at the observed stack peak**.
Both game and reserved-client
links passed all 15 enabled fighters / 36 combat scenario groups with music
and two SFX lanes. The former 294-byte overflow was the pre-optimization trial.

In that retention-only build, UART service, networking callbacks and rollback were absent.
The 75-byte margin is before their costs; the emulator observations are not
an all-path proof or physical validation. See SFA2's
`build/stack-headroom/results.json` and [client/MINIMAL.md](client/MINIMAL.md).

The following 125-byte measurements describe the preceding larger-buffer probe:

The AVR assembly backend reduces the complete probe from **1,480 to 1,166 bytes** with identical compiler flags, or **1,138 bytes** with SFA2's flags. Retaining that whole probe in an otherwise unchanged SFA2 link adds **1,002 bytes**, because the game already provides startup/vector code. That leaves **74 bytes** of application flash. This includes PA7 entry/flow, CRC/framing, incremental TX, tag matching, 32-byte RX and 16-byte TX rings, a 26-byte request buffer and the synthetic all-opcode caller. The assembly transport object itself is 692 bytes; state is 42 bytes and the whole probe uses 125 bytes of static SRAM. These are different measurement scopes, not interchangeable client-size claims.

`build/minimal-client-size.json` records the standalone probe. `build/minimal-avr-validation.json` records equivalent C/assembly builds, actual AVR instruction tests and the SFA2 retention-only link trial. The latter reproduces the current game binary before comparison and does not enable UART service or connect networking to gameplay. Real UART/game glue and rollback still need implementation and room; the measured combined static stack headroom is 239 bytes. See [client/MINIMAL.md](client/MINIMAL.md) for build and integration details.

`build/package-report.json` is the most recent ESP-build snapshot: linked application, OTA-slot headroom, extension static storage, source hashes and unchanged AT-family/partition settings. The later AVR-only optimization does not rebuild that firmware; its source/test audit is separate. `build/minimal-baseline-package.json` preserves the preceding 839,792-byte / 3,880-byte-static image for comparison. `build/minimal-validation.json` records the ESP endpoint milestone's checks.

## Build and validation

Run from this directory in the existing WSL/Linux toolchain:

```sh
python3 tools/check.py
python3 tools/check_sanitizers.py
python3 tools/check_minimal.py
python3 tools/check_minimal_avr.py --sfa2 /mnt/c/uzebox-master/demos/SFA2
python3 tests/test_endpoint_e2e.py
python3 tools/apply_overlay.py upstream/esp-at
python3 tools/compile_target.py
python3 tools/build_firmware.py --jobs 8
```

The older `tools/check_serial_client.py` command now invokes the current v4 checks. Portable UG backend tests still exercise prior explicit-frame primitives as an internal seam; the installed adapter accepts only the v4 endpoint for game operations. Existing `test_relay_e2e.py`, `test_direct_e2e.py`, `test_pacing_e2e.py` and `test_oob_e2e.py` remain backend/Room regressions, not alternative AVR APIs.

The checks include 5,888 incremental encoding/retry cases, tiny TX-ring integration with the actual ESP session handler, PA7 pause limits across baud rates, 1,800 frame exchanges across two/four-seat and multi-local layouts, tag/history wrap, cached WAIT/RUN, chat consumption retries and credit idempotence. Prediction tests deliberately delay actual inputs, restore and replay a deterministic model, and compare its final state with an all-actual reference. They also cover four-seat replay, gaps at the rollback limit and actuals arriving during an immutable replay snapshot. The endpoint socket test runs 600 frames per console in six scenarios against live local Room TLS/UDP with exact pad checks; two scenarios also negotiate delay, exchange player names and submit state hashes. Service tests exercise loss, duplicates, reordering, relay fallback, multi-local ownership, UTF-8 rejection, atomic writes/snapshot reads, unread-chat independence and deliberate desync stops. These are host correctness tests, not Wi-Fi latency or 60-Hz hardware claims.

Per-peer ping uses the existing progress probes and `PEER_STATUS` query; it
adds no bytes to input exchanges. Tests query every seat on four consoles and
three consoles with four seats, over direct and relayed links, and check stale
results, retry snapshots and that queries do not advance gameplay. The pacing
tests also check RTT filtering and exclusion of ambiguous retransmitted probes.

The ESP tests compile the actual portable firmware C on the host, with mocks
for hardware/RTOS interfaces where needed. They do **not** emulate an ESP8266
CPU or Wi-Fi radio. The live socket tests run a local Room TLS/UDP server.
Separately, CUzeBox emulates AVR instructions for SFA2; its two-console fixture
uses an in-process peer link and synthetic RTT, so it is not a Wi-Fi latency
benchmark. The ESP target firmware has been built but not flashed or tested
on a physical module. Electrical PA7/UART timing, radio/NAT behavior and
worst-case heap/task-stack use still need physical validation.

## Upstream and artifacts

`upstream.lock.json` pins ESP-AT `v2.3.0.0_esp8266` at `795c42d8f3ddb90544ade142433cec788711270c` and ESP8266_RTOS_SDK `c965e03d2b7418b085c394dc98c6a0d3371c2abd`. The existing WSL compiler is `~/esp/xtensa-lx106-elf/bin`; the SDK Python dependencies are available in `build/python-deps`. The development configuration uses WROOM-02, 2 MB dual OTA, size optimization, all inherited AT command families and SmartConfig. The overlay installer verifies pinned revisions and refuses unrelated modifications.

The application-only bundle is `build/dist/uzebox-pa7/esp-at-un.bin`, with manifest, SHA-256 and image information. It does not contain provisioned factory/NVS/credential partitions. Do not replace those with upstream example provisioning. The matching Room profiles 6/7 are unchanged; no server deployment is performed by these scripts.

The standard ESP8266 build already inherits `AT+USEROTA` from the pinned
`components/at/src/at_user_cmd.c`. This is enabled in the physically installed
`7a9af5b9` archive and the pending `e377be12` build. Send
`AT+USEROTA=<URL byte length>`, wait for the input prompt, then send exactly the
URL bytes without a trailing newline. The ESP fetches the application over
Wi-Fi, writes the inactive OTA slot, validates the image, selects it and restarts
on success. No SD card or external SPI RAM is involved in that transfer. The
archived configuration allows HTTP and uses a 256-byte OTA data buffer, in
addition to HTTP/task overhead. The web-server upload interface is disabled;
that does not disable this URL-driven command.

As of November 22, 2026 this path is confirmed in source, configuration and
archived application bytes, but has not been exercised on the current bench.
The existing SD/ROM bench updater accepts only blank OTA selectors and writes
`ota_0`; selection-aware recovery must be prepared before switching slots.
An intact previous slot alone does not provide automatic rollback from a
crashing application. Use the custom application image; `AT+CIUPDATE` remains
configured for Espressif's service and is not our local-build update command.

`HARDWARE_TEST.md` describes the remaining physical acceptance work. `PROTOCOL.md` retains the UDP/Room/authentication specification and historical UART descriptions; `PROTOCOL_V4.md` overrides those historical UART sections. `DESIGN.md` records the preceding architectural decisions.

## Public match browser (UzeSpy build 5)

`include/un_browser.h` defines version-1 public discovery/selection on Room tunnel
3. `server/un_browser.inc` lists `ur_rooms`, rather than the legacy RSVP table.
It returns only opaque match IDs, game IDs, admission state and human/bot/slot
counts. Public-room and browser-pool checks apply, together with authenticated
Room, gameplay and matchmaking permissions. Gameplay secrets are never listed.

Selection stores a two-minute certificate-bound launch choice; it does not issue
a game ticket or claim a seat. The real game's subsequent normal OPEN must match
the selected match ID and compatible game/settings. An unavailable or expired
selection fails closed without creating or falling into another room. Different
games clear the choice. Successful OPEN consumes it, and ordinary ticket retries
remain idempotent. No AVR game protocol or custom ESP firmware change is needed.

The browser replies use Room's message-preserving tunnel queue. The old server
RSVP handler remains for a separate removal review; new UzeSpy has no old browser
fallback. Build/redeploy the matching Room server before using discovery.

Run `make -C uzenet-room test-un-browser` from the repository root for policy,
wire pagination, isolation and selected-match OPEN tests.

## Experimental BL6 boot UART pacing

The grant-based prototype below is now the preferred direction. This fixed-delay
helper remains a reference for the existing AVR transport.

`src/un_boot_pace.c` and `include/un_boot_pace.h` provide a separately tested
local UART pacer for BL6's existing length/opcode/payload/CRC16 frames. It
streams payload bytes continuously, leaves 1 ms after the opcode for the AVR
to arm SPI RAM, and leaves 80 us around the remaining control boundaries.
It adds no wire fields, checksum changes or server round trips. Fragmented
and coalesced TCP input produce the same UART framing.

The ESP-AT bridge does **not activate this helper yet**. Integration must enter
it explicitly after the boot greeting/baud handoff, serialize UART writers,
use bounded transmit buffering, and drain through the final physical stop bit
before each delay. It must also implement the temporary baud change and return
to 9600 on completion/reset/error. Ordinary transparent traffic and `+++`
remain on their current path. This is not a released fast-download feature.

`tools/check.py` includes its host tests. `tests/test_boot_pace.c` covers zero
through 65535-byte payloads, arbitrary chunk sizes, concatenated progress,
split controls, network stalls and terminal I/O failures without replay.

## BL6 bootloader service in the development build

`include/un_boot_stream.h` and `src/un_boot_stream.c` move the transfer boundary
handling into the ESP. Once a boot session and baud handoff have been established,
one raw AVR `0x11` grants the next three-byte header, the declared payload (when
nonempty), or the two-byte CRC. The ESP consumes these bytes locally; they add no
server round trips, version field or per-sector exchange. The payload can stream
continuously for the entire grant, without a 64-byte acknowledgment loop.

The portable helper buffers at most 512 TCP bytes and supports partial UART
writes and network backpressure. It stops at the exact granted byte count,
counts and forwards the existing quoted ACK/data/CRC response, and holds queued
progress until the next header grant. An ordinary reply byte equal to `0x11`
is preserved. CRC validation remains with the server and AVR. The server retains
release lookup, file validation, FAT management and progress calculations;
the ESP owns local buffering and byte admission. This covers updates and ordinary
ROM installation using the same boot frames.

`tools/check.py` and `tools/check_sanitizers.py` include 217 host cases for TCP
fragmentation/coalescing, ring wrap, zero/65535-byte payloads, partial/full output
queues, quoted checksum endings, read replies, queued progress and terminal
errors without replay. The accompanying isolated BL6 prototype is 4022/4096
bytes, including a timer-latch race fix. Fixed BL5 entry points are retained.

The helper is connected through `firmware/un_boot.inc` and enabled by the standard
ESP8266 build: `python3 tools/build_firmware.py --jobs 8`. Its application-only
package is `build/dist/uzebox-pa7/esp-at-un.bin`. The existing `--boot-grants`
option still builds a separate copy at `build/dist/boot-grants/esp-at-un.bin`.
`--no-boot-grants` builds a compatibility package at `build/dist/no-boot-grants`
without replacing the combined package. Both options leave existing AT command
families, game protocols, credential partitions and NVS defaults intact.
Pair this service with BL6's `make -C default fit-grant` (4054/4096 bytes, 42 free).
The manifest reports `bootloader_service_enabled`; the older
`experimental_boot_grants` field remains for existing tooling. Hardware fast-UART
qualification is still pending; inclusion in the default development build does
not change that status. The ESP32-C3 profile is unchanged.

The matching AVR sends raw local commands at 9600: `0x1E` enters browser mode
and receives a local `UNFS` reply; `0x1F` enters/queries with five raw body
bytes; `0x1D` releases before game launch. These bytes are reserved at 9600
outside framed gameplay, including while the provisioned tunnel is connecting.
`UNFS` confirms the ESP boot service, not a working server connection. Query
and transfer bodies may contain any byte. Partial browser queries expire after
100 ms. The ESP supplies `+`/zero escaping for the unchanged server protocol.
Every game-launch path drains its release byte before UART teardown. Online
browser release now queues Room's existing LINK_PING behind all pending queries.
The ESP consumes late status/discovery traffic and holds up to 512 bytes of early
game input in its idle transfer ring until the matching LINK_PONG arrives.
Status CRCs and beacon bodies are counted, so their data cannot fake that reply.
Held game bytes, including `+++`, are then delivered unchanged. The AVR starts
the game immediately; only its network traffic waits for this one handoff fence.
No AVR bytes, heap buffer, protocol version or per-transfer-chunk RTT is added.

Use the matching Room server: a ping before a boot greeting now cancels a queued
takeover before any SD/flash command, and release resumes ordinary ready beacons.
A claimed job is recorded as rejected and never automatically replayed. An
offline release needs no server fence. Missing pong (20 seconds), hold overflow
or connection loss discards held input and uses the existing quarantine instead
of passing old traffic to the game. A disconnect/reconnect between polls also
fails closed; retry requires observing disconnect after the old writer exits.
Already admitted UART bytes cannot be recalled; queued local status tails are
cancelled on release. Browser ownership has no idle expiry. Direct PC `--grants` uses the same raw format. The AVR remains
4054 bytes: this ESP-only local service adds no AVR code or wire fields.

`firmware/un_boot_browser.inc` answers status requests from a fixed 32-entry
executable-CRC cache, shared across page changes and duplicate rows. It coalesces
backend discovery (`L`) and status (`?`) requests, checks the server's `UNFS`
response, and refreshes hints after five seconds while the AVR keeps browsing.
Positive hints can survive a pending refresh for at most fifteen seconds. An
unknown, offline or expired entry returns no positive hint; that does not prove
the installed ROM is current. Polling stops when the AVR stops requesting it,
such as during an SD flash. Discovery probes have no arbitrary give-up count.
Replies are matched to the requested CRC and row before updating the cache, then
retagged for the current visible rows. A tunnel transition invalidates all hints,
even if disconnect/reconnect occurred between worker polls. Release clears them.

Status replies now contain eleven bytes: `=`, row (0..15), executable CRC32
(little endian), and five font tiles (0..94). The server supplies labels such
as `+~25m`; the ESP caches all five tiles and rejects malformed glyphs before
publishing a hint. Offline/expired replies contain five blank tiles. The local
queue holds one complete eleven-byte reply plus the five-byte service prefix;
partial output is completed before service entry. Matching AVR and Room builds
are required. No version field or extra confirmation action was added.

Explicit Update & Play (`0xF0..0xFF` row tags) bypasses the cache and is sent once
on the current tunnel, with background work paused. If Update is selected while
offline, the ESP acts as the local serial server: it supplies the normal entry,
validates the greeting, and sends only the CRC-checked `X` return-to-browser
command through the existing grants and baud handoffs. No flash or SD write is
requested. A connection arriving during this exchange cannot replay the action
or inject bytes into it. This avoids waiting for the AVR's normal input timeout;
it does not report a successful update. Failed local exchanges restore 9600.
Offline actions and failed network transfers are never replayed. The server
still resolves releases, allocates FAT
files, installs the complete `.uze` including appended assets, and supplies the
transfer/progress stream. Local discovery and cached hints are implemented;
remote ROM browsing and automatic reconnect remain separate work.

Interrupted SD installations require an explicit complete redownload; there is
no resume/repair service. Dependency CRC32 remains a proposal. Browser ETA labels
replace the proposed confirmation screen; Select starts Update & Play directly.
The current transfer continues
using BL5 CRC16 and the unchanged `.uze` executable CRC32. Packaged games and the
theme editor remain single padded `.uze` files with their concatenated assets.

At 9600, outside PA7 gameplay/ticket capture, the bridge recognizes the reserved
raw-mode `UNFS` + ESC entry now emitted by Room. It validates the original AVR
greeting, holds TCP input, drains the old UART, switches the requested rate to
3579545 and sends a ready byte after a 3 ms handoff guard. The AVR then grants
header, payload and checksum separately. F/P/X completion restores 9600 and uses
another ready-byte handshake before the AVR proceeds to the game/browser or SD
programming. The ESP holds final completion bytes until that ready byte is
queued, and re-notifies AT of game bytes received during ownership release.
Saved UART/NVS settings and server rate configuration are unchanged.

The bridge has a 512-byte downstream ring and a 1024-byte upstream ring, in
addition to the stock UART driver's bounded queues. It uses existing RX/TX locks
and worker notifications; payload output can advance directly from the TCP
writer without a fixed 1 ms delay per buffer. The server retains FAT/update
policy and its existing command/window completions. Ordinary transparent/`+++`
handling stays on the stock path outside the explicit boot session.

The downstream ring, browser cache and row state share a 1,488-byte allocation
created only on boot-service entry. It is released after returning to ordinary
AT/game traffic and after any suspended writer finishes. The 1024-byte upstream
queue remains available for command filtering even without that allocation.
A failed local allocation consumes the reserved query and its counted body;
a later probe can retry. Failed server entry uses the normal quarantine.
Compared with build c1cd6c33, this saves 1,482 static symbol bytes (1,480 bytes
in the linked DRAM BSS) outside boot mode, with 288 additional application bytes.
Hardware heap/reliability qualification is recorded separately from host tests.
Build 9708a2ec remains experimental: its adjacent hardware run completed one of
three 256 KiB transfers, while a return to c1cd6c33 completed all three. UART
checks passed; the failures accompanied Wi-Fi disconnects. Older c1cd6c33 runs
also include disconnects, so this comparison does not establish their cause.
That comparison restored c1cd6c33. Both runs and the measured heap watermarks are in
`build/boot-scratch-20261117/hardware-comparison.json`.

On timeout, invalid traffic, NAK, UART overflow or disconnect, the bridge stops
admission, restores 9600 and quarantines the failed input until the old
transparent connection ends. **Reconnect or reset is currently required after a
failed transfer.** Automatic tunnel reconnection is not implemented here; old
ROM bytes are never replayed or scanned for a new entry marker.

`tests/test_boot_bridge.c` exercises the actual bridge with mocked UART/AT/RTOS:
fragmented entry/greeting, an in-flight raw status query, both baud changes,
concurrent blocked TCP input, exact grants, queued progress, oversized quoted
read replies, game bytes arriving during release and failure quarantine. The
ESP8266 application builds and packages with its BL6 capability recorded in the
manifest. `tests/test_net_boot_bridge.c` also runs the complete existing AT/relay/
game adapter regression with BL6 enabled in the same bridge, including score
responses, ticket/peer-key filtering and paused OOB handling. Both normal and
ASan/UBSan runners include this combined configuration. The Room TLS tests cover
complete SD installation and Update & Play.
Physical baud tolerance, sustained Wi-Fi throughput and reset recovery still
need hardware qualification. The old 4022-byte isolated AVR probe excludes the
44 bytes used by the integrated handoffs.


## Hardware game-worker clock regression (2026-11-17)

The physical Room/UDP test reached ten correct inputs before reporting a peer
timeout after about 0.4 seconds. The worker sampled its clock before network
polling, then reused that sample for endpoint service after polling had stamped
a received pacing packet with a later tick. Unsigned age arithmetic consequently
looked like a long peer outage. Endpoint service now takes a fresh clock sample.
`test_net_bridge.c` reproduces the failure using an authenticated loopback UDP
packet and an advancing RTOS tick; it rejects the previous code and passes with
the fix, including the BL6-enabled variant. Full host and sanitizer checks pass.

Experimental build 121d1742 is archived in `build/game-clock-20261117/`; it retains
all development features and the earlier on-demand BL6 scratch allocation.
The guarded hardware updater `_ESPCLK.UZE` contains both this candidate and the
physically verified c1cd6c33 rollback. The application-only installation passed
MD5/build identity and independent UART command/data auditing in
BootloaderUzenet's `game-clock-candidate-13` evidence. Consult its measurement
plan and game-qualification report for gameplay results and the current bench
state; installation alone does not qualify gameplay.

The subsequent `lan-game-15` physical run passed both polling and credit-limited
push modes: 600 exact two-seat frames per mode, matching peer/hash/barrier,
verified CANCEL/EXIT, zero UART framing/CRC faults or retries, and no new Wi-Fi
disconnects on the same ESP boot. The push trial verified 599 notifications.
Separate 280-ms scope records contain ten and nine exact RUN replies with no
unexpected HSYNC periods, at 223722 baud, 224 rendered lines and active inline
mixing. Earlier `lan-game-14` also passed both complete UART exchanges but its
scope trigger was too early; it was not counted as a combined game/sync pass.

This is a bounded relay-based qualification. The explicit zero-delay WAIT
policy and 17-ms software-peer scheduling produce roughly 33 game FPS;
compare deferred replies and bounded input delay before drawing rate limits.
PA7 edges, picture pixels and audible output remain unmeasured, and earlier
Wi-Fi failures remain open. The original AVR/BL5 state was restored and verified;
the ESP retains 121d1742. Evidence and reproducible plots are under
`BootloaderUzenet/default/hardware-20261117/game-qualification/`.

The same advancing-clock regression found a second instance in BL6 local
dispatch: release or an offline Update & Play request can stamp a drain/greeting
deadline after `un_boot_poll` sampled time. Its clock sample now follows local
dispatch and output flushing. The bridge tests cover both paths and tick wrap.
This additional source fix is **not included in installed build 121d1742**.
Build 7c204e68 is archived in `build/phase-clock-20261117/` at 881536 bytes;
full host, ASan/UBSan and ESP8266 build checks pass. Its physical qualification
remains separate.
