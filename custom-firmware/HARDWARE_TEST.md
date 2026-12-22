# Two-console acceptance run

These measurements have not been run. Host correctness tests and a linked ESP image do not establish 60 Hz delivery on Wi-Fi or the Internet. The SFA2 ROM is unchanged and still needs UART/rollback integration.

Use the application-only development image with the actual module's existing OTA layout and provisioning. Preserve its keys, NVS, factory pin table and saved settings. Verify the current Room server and saved mutual-TLS connection before entering the mode.

1. Check stock AT commands, saved transparent TCP, reconnect, and ordinary legacy-game bytes before/after a custom session. Confirm the prior sleep mode returns on EXIT and after a failed match. Test CONFIG failure without a saved TLS connection.
2. Scope GPIO0/PA7 and UART: qualify entry, observe both ACK edges, then assert READY. Repeat at 9600, 57600, 115200 and higher configured baud rates; re-enter after changing stock UART settings. Pause at every encoded-byte position, including initial ENTERED and the READY-sample race. No more than batch + 1 additional encoded bytes may arrive after PA7 rises, where batch = clamp(ceil(actual ESP baud / 10000), 1, 54). Expect limits of 2, 7 and 13 respectively for those first three rates; FLOW_INFO v2 must agree. Include a pending UART shifter byte and bytes already in the AVR hardware/ISR when sizing its reserve. Exercise a prolonged pause and resumed escaped frame. Confirm no extra worker timer/interrupt was introduced; record actual throughput and worker latency under Wi-Fi load separately from the pause count.
3. Drive TICK at the console's actual video cadence with frame-varying deterministic pad values. Track each request's complete serialization, response completion, reported actual mask, retained boundary, and locally observed frame time. Use both polling and finite-credit push; deliberately lose one UART reply/event and verify identical retry/refetch.
4. Capture UDP at Room and each network endpoint while sending 60 samples/s. A 60-packet/s average is insufficient: record sample-to-complete p50/p95/p99/max, empty video ticks, burst arrivals, missing frames, longest correction depth and window stalls. Compare redundancy off/on and direct/relay paths. LINK queries are optional and should run slowly enough not to dominate UART.
5. Exercise two different routers, forced blocked direct traffic, source-port changes, interference and burst loss. Verify promotion/fallback/recovery without changed actual inputs. Repeat with four physical consoles and with two local players per console.
6. Measure worker stack high-water mark, free/minimum heap and socket send errors through the run. The worker stack remains 2048 bytes; linked static RAM is not a peak-memory measurement. Confirm callbacks/AT writes cannot bypass the custom serializer during ownership.
7. Only after transport is stable, enable the game UART path and measure scanout/audio deadlines. Confirm deterministic replay and snapshot costs separately before enabling prediction or describing the game as rollback-capable.
8. Verify UART v3 RUN/WAIT against independent physical video clocks. Requesting the next simulation frame must acknowledge only an actually completed tick; READ/push must not change it. Track simulation lead and occasional repeated pictures over a long match, with two and four consoles, direct and relay-only paths. Stall one AVR while its ESP remains online, then resume; the other consoles must hold within the pacing limit while networking/audio/video remain serviced. Also test stale/lost progress, lost RUN replies, startup before all players press PLAY, and initial pacing failure after ten seconds. A lockstep client requires both RUN and all actual seat bits; a rollback client additionally checks its own prediction window. None of these physical-clock measurements has been run yet.

9. Exercise CAPS bit 0x80 and frame pending bit 0x40 with two/four physical consoles. Send private and broadcast 128-byte messages containing escaped bytes, including two local seats on one console. Leave messages unread while gameplay continues, verify BUSY backpressure and exact delivery after consumption, and corrupt a UART READ/ACK reply before retrying. Pause PA7 with a message arriving; the ESP must retain it and emit no unsolicited text on resume. Force direct-to-relay changes during message transfer. Measure input latency and worker stack/heap with chat active, idle and queues full. Confirm reset/match expiry ends queued delivery and never replays text in the next session. Host tests cover these protocol behaviors but do not replace electrical, Wi-Fi or peak-memory measurements.

At 8N1, the unescaped two-player TICK request/reply costs 9/10 bytes, or approximately 0.78/0.87 ms per direction at 115200 baud. These are serialization times, not end-to-end latency. The firmware preserves the provisioned UART rate; it does not negotiate or switch baud automatically. At 9600, those same records take approximately 9.38/10.42 ms and leave little room for escaping, extra polls, pushed corrections, OOB reads and status. The OOB pending flag adds no bytes; fetching a message consumes UART bandwidth when the game requests it.
# UART v4 addendum

Use `PROTOCOL_V4.md` and `client/un_minimal.h` for the current game interface.
Historical CONFIG/PLAY/TICK/OOB command examples below describe the preceding
backend, not a supported second UART API. START/POLL now establish play,
EXCHANGE latches pads and reports RUN/WAIT or repair, and the ESP owns message
and replay cursors. ENTERED includes the automatic tail; no FLOW_INFO request
is needed by the game client.

Before enabling prediction in a real game, first validate lockstep at the saved
baud and measure actual ISR/scanout/audio deadlines. Test two consoles and then
four, direct and forced relay, with delay 0 and nonzero delay. Verify the game
uses echoed local pads while WAIT/delay can retain an earlier sample. A fresh
EXCHANGE after RUN must correspond to a genuinely completed game step.

Query PEER_STATUS slowly between completed transactions for every remote seat.
Compare its smoothed application RTT against captured progress request/reply
times, including ESP scheduling, first directly and then through the relay.
Verify shared local seats report one console's connection, lost progress sets
the stale flag without clearing the cached RTT, and no ping results arrive on
UART unless requested. RTT is not a Wi-Fi-only or one-way latency measurement.

Exercise BARRIER with different SD loading times, four consoles and multiple
local seats. Neither a cached readiness reply nor a previous generation may
release a later load. Check label/frame mismatch and the 120-second loader
timeout. Exercise END from one console, simultaneous quits and a disappearing
peer; no new RUN may be granted after the terminal decision. A missing
termination acknowledgement must abort within 10 seconds. Check that AVR
scene waits continue audio refill, scanout and PA7 flow service.

For prediction, compare actual game snapshot hashes against deterministic
all-actual replay, including controls held/released during WAIT, eight-frame
window exhaustion, actuals arriving during replay, and retries at every replay
cursor boundary. Verify no duplicate sound/chat effects during resimulation.
PA7 must still pause safely while the AVR restores SPI RAM snapshots; networking
and OOB delivery continue independently on the ESP. Host model tests establish
protocol correctness but do not establish these game/hardware properties.


## Service profile hardware checkpoint, November 21/22, 2026

Firmware `3a3d2c70` is installed and verified, with `121d1742` retained as the
recovery image in one padded `_ESPPRF.UZE`. Application-only installation passed
both scope and full UART audits. Existing command families, configuration and
partition/customization layouts remain present. The candidate adds 512 bytes
of application flash and 48 bytes of DRAM BSS.

Two 600-frame relay games passed at 223722 baud with 224 rendered lines and the
inline mixer. One/two-frame input delay trials measured median complete UART
request/reply times of 3.49/3.39 ms and maxima of 35.91/38.16 ms. Both UART
channels were captured on the same analyzer clock. No new UART faults, in-game
Wi-Fi disconnects or unexpected sync periods occurred. Minimum sampled active
byte heap was 11728/11600 bytes; these are boundary samples, not allocator lows.

Worker gaps reached 21.2–23.7 ms. Stage timings include task/interrupt
preemption, so they do not yet identify intrinsic execution costs. At the
largest reply-gap examples, Room forwarding took only 23–25 microseconds;
investigate the path after server enqueue, including host Wi-Fi, AP/air and
ESP handling. The host LAN address changed to `192.168.0.103`; historical runs
are not controlled A/B comparisons.

Long reliability remains open: the first SD staging attempt stopped on a
beacon timeout after 1,153,024 exact bytes. Its temporary file was removed;
the next attempt passed a complete 1,826,816-byte UART match and SD readback.
A post-restore ISP USB failure was recovered through read-only verification
of the original flash, EEPROM, signature, fuses and lock. No wiring changes
or further recovery writes were needed. Scope settings and original AVR
state are restored; ESP remains on the candidate. No active bench owner.

Evidence and exported timing chart:
`../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/service-profile-qualification/`.
Continue with scheduling/CPU-time attribution, longer same-connection tests,
the separate boot-clock path, direct UDP, SPI RAM and BL6 UART0/high baud.
Keep CUEX SBI/CBI timer-flag and advancing-clock behavior in follow-up notes.

## Five-minute game qualification, November 21/22, 2026

Two separate 18,000-frame sessions on firmware `3a3d2c70` passed complete
D0/D1 protocol, exact-input, checksum and fault checks. The AVR rendered
224 lines with the inline mixer, at 223722 baud with deferred replies and
two-frame input delay. Rates were 59.25/59.21 game frames/s; median complete
UART exchanges were 3.18/3.22 ms, p99 12.78/12.88 ms, and maxima 165.36/155.99 ms.
There were no in-game Wi-Fi disconnects, UART errors or AVR retries.

The second run recorded host NetworkManager scan completion. All 21 replies
over 100 ms occurred within the preceding 12 seconds; 37 of 47 over 33.333 ms
were in that interval. This window was selected after observing the cluster.
Treat it as evidence of a host scanning contribution, not a controlled causal
result or a reason to change ESP task priority. Next control the host scanning
variable, or use a wired host when available, without changing other test
conditions. Host network settings were not modified.

The scope checked only the initial 14 seconds: 825/826 consecutive exact
replies with normal sync. Full-session correctness comes from the UART capture.
Run 9's original host-analysis failure remains preserved alongside corrected
raw-data reanalysis; run 10 passed the corrected harness normally. The isolated
long-test UZE uses the same flash/RAM as the short test; rebuilding the default
600-frame package remains byte-identical. All 82 hardware-tool tests pass.

Evidence: `../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/game-soak-qualification/`.
Original AVR/BL5, EEPROM, fuses and lock were restored and verified at
02:52:04 UTC; scope settings restored, ESP unchanged on `3a3d2c70`.
The broader throughput, direct UDP, startup/reconnect, task attribution,
boot-service, SPI RAM, BL6 UART0/high-baud and CUEX follow-ups remain open.

## Timed host scan intervention, November 21/22, 2026

A third 18,000-frame game kept ESP `3a3d2c70` and rig 2823 unchanged, with
explicit host Wi-Fi scans at 60 and 180 seconds. Both were accepted and
completed after 11.726/11.820 seconds. Windows were declared before the test:
request through completion plus 250 ms, assigned by matching game-frame
Room enqueue timestamps. No unrequested scan completions were observed.

All 38 exchanges over 100 ms fell within those windows, as did 76 of 84 over
33.333 ms. Outside them, 16,981 exchanges had median 3.14 ms, p99 12.66 ms and
maximum 56.55 ms. The full game retained all pauses: 58.47 frames/s and
180.94 ms maximum. Complete data/protocol/hash/fault gates passed, with no new
UART faults or in-game Wi-Fi disconnects. Scope checked the initial 14 seconds.

This timed intervention establishes host scanning as a major source of the
severe stalls on this bench; smaller outliers and ESP execution attribution
remain open. Establish a scan-free host baseline before changing ESP task
priority. NetworkManager documents BSSID pinning as disabling background
scans, but this has not been applied or qualified here, and would need
explicit preservation/restoration of the current host configuration.
No network settings were changed in the intervention.

All 86 hardware-tool tests pass. Original AVR/BL5, EEPROM, fuses and lock were
restored and verified at 03:08:11 UTC; scope restored; ESP unchanged. Evidence:
`../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/controlled-scan-qualification/`.
Primary references: [scan requests/completion](https://networkmanager.dev/docs/api/latest/gdbus-org.freedesktop.NetworkManager.Device.Wireless.html),
[BSSID setting](https://networkmanager.dev/docs/api/latest/settings-802-11-wireless.html).

## Input-delay comparison, November 21/22, 2026

Run14 kept ESP `3a3d2c70` and rig2823 unchanged and increased fixed input delay
from two to three frames. All18000 exchanges passed exact data/hash checks
(`accb094d`), with no retries, UART corruption, new ESP UART faults or in-game
Wi-Fi disconnects. The initial14second scope sample passed762 replies and
227835 sync edges; full-game correctness uses D0/D1. Active byte heap minimum
sampled11040bytes. No production policy or ESP firmware changed.

An extra host scan occurred near startup. The full report retains it; an
addendum saved during acquisition, before latency decoding, defines a later
matched comparison after the first scheduled scan window. Outside the second
scheduled scan, delay2/3 gave p99 of12.78/11.61ms and maxima56.55/29.59ms;
6/0 of13388/13372 exchanges exceeded33.333ms. Full game rates58.47/58.69Hz;
full maxima180.94/176.92ms. The extra frame costs about16.7ms of input latency,
which is additional to the UART timings. One trial per setting suggests a
useful option, not a universal default. Severe scan stalls remain; next repeat
the comparison and qualify the existing adaptive-delay policy and direct UDP.

Host pinning probes stopped without changes: NetworkManager rejected live
BSSID Reapply; system D-Bus denied LoadConnections during the rollback
preflight, before any profile mutation. Original settings hash, connected
state and192.168.0.103 were verified. Do not bypass that policy; the prepared
pinning helper has unit tests but no successful physical pin/restore qualification.

All92 hardware-tool tests passed. Original AVR/BL5, EEPROM, fuses and lock
restored and verified at03:33:39.526383UTC; scope restored, ESP unchanged,
no active owner. Deployment remains one padded UZE with dependency payload.
Evidence: `../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/delay-comparison-qualification/`.

## Direct UDP qualification, November 21/22, 2026

The bench software peer now negotiates authenticated direct links and records
header-only metadata. Run 15 completed 600 exact UART exchanges while direct
UDP was deliberately dropped both ways for 1500 ms. Both peers fell back to
normal relay inputs; the host validated its route again 97.78 ms after the
drop ended. Independent coverage proves 375/413 actual game frames traveled
toward/from the ESP without a relay copy supplying that input. Complete-game
paired sync/RX passed. No corruption, AVR retries or new UART/Wi-Fi faults.

Run 16 completed 18000 exact exchanges on unchanged `3a3d2c70`. Direct-only
coverage was 16838/17756 frames (93.54%/98.64%), exceeding the predeclared 90%
minimum both ways after subtracting all Room redundancy. Full D0/D1 capture
passed; the initial 14-second scope sample passed 824 replies and 227844 sync
edges. No new in-game Wi-Fi/UART faults or retries occurred. Three disconnect
events and two API timeouts preceded the measured game; startup remains open.
Active byte heap minimum sampled 9648 bytes. Full rate 58.97 frames/s; UART
median/p99/max 5.13/16.87/176.60 ms, with all stalls retained.

A brief spontaneous host route expiry recovered in 100.92 ms. Direct pacing
replies still arrived before expiry, but only punch replies refresh route
health. Investigate reusing fresh, authenticated pacing replies only when
the request and all retries were sent directly. Relay-origin requests can
also receive direct replies, so indiscriminate refreshing would hide a
one-way failure. Preserve the 300 ms health bound and test mixed/stale paths.
No target code was changed. LAN tests do not establish Internet NAT behavior
or a latency advantage when the relay is remote; Room and peer share the host.

All 101 hardware-tool tests passed. Original AVR/BL5, EEPROM, fuses and lock
restored at 03:59:45.817260 UTC; scope restored, ESP unchanged, no active owner.
Both target deployments remain single padded UZE packages with dependencies.
Evidence: `../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/direct-qualification/`.


## Direct route proof qualified, November 21/22, 2026

Installed ESP `84ab482e`: fresh authenticated pacing replies can refresh an
established direct route only when every request transmission used the same
proven endpoint. Relay/mixed requests and incoming-only traffic do not qualify.
Pacing restarts preserve nonce uniqueness within the peer session. Application
growth is 240 bytes; static RAM is unchanged and 35232 slot bytes remain.

Controlled 1500 ms punch-reply loss: old `3a3d2c70` used 66 normal relay ESP
inputs in the central comparison window; new firmware used zero and continued
direct inputs both ways. A separate 1500 ms full direct outage correctly used
relay both ways and revalidated the host route 116.63 ms after loss ended.
Both candidate trials completed 600 exact exchanges/hash66338170 with full
UART and paired sync checks, no retries and no new in-game Wi-Fi/UART faults.
Baseline and punch-loss candidate both had two pre-game Wi-Fi disconnects;
startup remains open. These tests establish routing behavior, not a speed gain.

Single padded `_ESPPRO.UZE` embeds candidate and measured `3a3d2c70` rollback.
Full SD payload/readback, read-only preflight, exact app-only writes, MD5 and
post-reset identity passed independent scope/UART audits. Original AVR/BL5,
EEPROM, fuses and lock restored at 04:40:22.078047 UTC; scope restored; ESP
remains `84ab482e`; no active owner. Prototype `798572f7` was staged only and
never flashed after a new test exposed nonce reuse on pacing restart.

Evidence: `../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/direct-proof-qualification/`.
Repeat the 18000-frame direct soak, qualify asymmetric hardware loss, investigate
startup Wi-Fi failures and align the emulator portable snapshot after checking
local changes. High-baud/boot-service/SPI-RAM/BL6 and CUEX timer follow-ups remain.

## Extended direct qualification, November 22, 2026

`84ab482e` passed the 18,000-frame hardware soak: exact hash `0bc401a0`,
zero UART errors/retries and no in-game host-route expiry. Direct-only input
coverage was 93.71% host-to-ESP and 98.58% ESP-to-host after subtracting all Room
forwarding, including redundant samples. The full game has a shared-clock UART
capture; the clean sync check covers the initial 14 seconds only.

Separate 1.5-second host-to-ESP and ESP-to-host direct packet losses each
completed 600 exact game frames with full paired sync/UART verification. Both
peers used the relay during each fault. Host routes revalidated 62.04 ms and
91.53 ms after the respective faults ended; actual direct inputs resumed both
ways. The opposite direction was observed working, with no unintended drops
or blocked-direction leaks. No new in-game Wi-Fi/UART faults occurred.
Pre-game Wi-Fi disconnects remain an outstanding issue.

The emulator's 32 portable files now match this firmware in the isolated
`/home/datastream/dev/cuzebox-ex-uzenet-84ab482e` checkout. Native TLS build,
adapter tests, actual AVR entry/EXIT, two-cartridge Room and upstream pacing
regressions passed. Other emulator checkouts remain unchanged. This aligns the
portable implementation; RTOS/Wi-Fi timing and CUEX timer-flag behavior still
need verification. The sync tool now writes and hashes LF-normalized sources
consistently; the emulator Room test includes the current native audit writer.

Evidence: `../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/direct-proof-extended/`.
Runs24/25/26 restored original AVR/BL5/EEPROM/fuses/lock and scope settings;
final restore 05:02:54.484238 UTC. No further ESP writes were needed.
Keep the existing single `_ESPPRO.UZE` candidate/rollback package. Next work:
startup Wi-Fi, exclusive CPU versus scheduling attribution, hardware/emulator
interoperation, then the existing bulk/boot/SPI-RAM/BL6 follow-ups.

## Heap-free authentication comparison, November 22, 2026

Temporary benchmark `db8b189e` compared the existing HMAC-SHA256 wrapper with
the same SDK SHA-256 primitive using stack state and no per-packet allocation.
Reference tags remained authoritative. Two independent600-frame games passed
exact hash66338170, full paired sync/UART checks, direct input coverage and no
new in-game Wi-Fi/UART faults. The first run measured1003.500us versus447.493us
over2596 uninterrupted pairs; the repeat measured1002.575us versus448.279us
over2633 pairs. All6651 comparisons agreed;1422 task-switch pairs were excluded.
The weighted paired reduction is55.35%. ISR time remains; this is not a claim
about exclusive CPU cycles, frame rate or end-to-end network latency.

Installation29 is retained as FAILED. At146.533s its last FLASH_DATA packet
was truncated after440 of1048 bytes, following596992 complete application
bytes; the next ROM session began at170.055s. The captured fragment matches
the expected packet prefix, and both sessions' complete commands target only
the intended application bytes. The second sequence wrote all882976 bytes;
analyzer D1 independently verified MD5dadbb6e29171199c47da6d2689f2b071.
The expected scope marker was absent, so the normal qualification was not
relaxed. Fresh read-only preflight32 passed full command, MD5, build and scope
checks before either game run. The restart happened before the candidate app
could run; its cause is unknown. Preserve AVR reset-cause evidence in future
bench images and investigate recurrence with the existing fixed wiring.

Evidence: `../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/mac-bench-qualification/`
and `mac-bench-install-29/restart-audit.json`. The single padded `_ESPMAC.UZE`
embeds the benchmark plus verified84ab482e rollback; no runtime sidecar files.
Do not deploy the paired benchmark as an optimization: it computes both paths.
Next: measure worker stack headroom, qualify a candidate using only the new
path, then repeat sustained gameplay, direct-loss and boot-service regressions.
Startup Wi-Fi, SPI RAM, BL6 UART0/high baud/fixed bootlib and CUEX SBI/CBI timer
flags/advancing-clock behavior remain open.

Final bench state: ESP `84ab482e` restored by run33, with full write/MD5/build
verification. Original AVR/BL5/EEPROM/fuses/lock restored and verified at
2026-11-22T05:53:39.224167 UTC; scope settings restored. No active hardware owner.
Next service34. Detailed qualification and hashes: mac-bench-qualification/qualification.json.

## Live heap-free MAC qualification, November 22, 2026

ESP `a5cbf74d` now uses the tested heap-free HMAC-SHA256 path for ordinary
ESP8266 packet authentication. The SDK primitive, domain separation, fixed key
size and 16-byte tag are unchanged; ESP32-C3 retains its existing backend.
All existing features remain compiled. The app is 882432 bytes, +160 versus
`84ab482e`, with no static DRAM or IRAM growth. The paired benchmark and its
scheduler hook are disabled. Native SDK/reference-vector, sanitizer, bridge
and boot tests passed, as did 111 hardware-tool tests and linked AVR timing
checks. The earlier paired comparison measured 55.35% lower MAC call wall
time; that result does not establish an end-to-end latency improvement.

Runs 37–41 passed 20400 exact game frames at 223722 baud, with 224 rendered
lines, inline mixer and two-frame input delay. This covers a short game,
18000-frame soak, 1500 ms bidirectional direct loss and each direction blocked
separately. All UART transactions, input hashes and direct/relay recovery
gates passed with no new in-game UART faults or Wi-Fi disconnects. Minimum
untouched worker stack was 672/2048 bytes (688 in two short runs), above the
predeclared 256-byte floor. This is a lifetime watermark of exercised paths,
not a proof for untested worker paths such as simultaneous chat traffic.

The soak's shared-clock UART exchange times were median 2.831 ms, p99 10.440 ms
and maximum 174.301 ms. They include UART serialization, AVR polling, pacing
and host/network scheduling, so residual long delays cannot be attributed to
one component from these values alone. There were no unexpected sync periods
in the initial 14-second soak sample; the short tests cover their entire game
with paired physical sync/UART capture. No pixel/audio capture was performed.

Startup remains separate: pre-game Wi-Fi disconnect counts were 3/0/2/2/2;
runs37 and40 each already had two ESP UART framing events before gameplay and
added none.
Do not describe the whole boot-to-exit sequence as fault-free. Both asymmetric
tests proved the unblocked direction continued; relay fallback and resumed
direct inputs passed, with host route recovery 39.17/25.88 ms after loss ended.

Single padded `_ESPHEA.UZE` contains the candidate and verified `84ab482e`
recovery image. Exact delivery34, fresh read-only preflight35 and app-only
installation36 passed independent wire, MD5/build and private-region audits.
The new updater startup record captured raw AVR MCUSR=0x06/count=1 once in
each run. Treat that as the observed ISP-start baseline; failed install29's
restart cause remains unknown. No recovery write was needed after this suite.

Source/build archive: `build/heapless-mac-20261122/`. Complete measurements and
artifact hashes: `../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/heapless-qualification/`.
The original AVR/BL5/EEPROM/fuses/lock were restored and verified after every
run, latest at 2026-11-22T06:47:24.270448 UTC. Scope settings are restored;
all tested services are archived/stopped and there is no active bench owner.
ESP `a5cbf74d` remains installed. Services42/43 are unused recovery recipes;
next new service44. Broad optimization remains active. Next measure reduced
input delay and other worker paths, then hardware/emulator interoperability;
retain startup, high-baud/bulk, boot, SPI RAM, BL6 UART0/fixed bootlib and CUEX
SBI/CBI timer-flag/advancing-clock follow-ups.

## Lower delay and concurrent messages, November 22, 2026

The unchanged `a5cbf74d` firmware passed the 600-frame one-frame-delay test44,
but soak45 remains **failed**. Its 18000 exact game frames, UART, initial sync
sample and worker stack passed; host-to-ESP direct-exclusive coverage was
15133/18000 (84.07%), below the unchanged 90% gate. The host direct route stayed
up. Host/ESP relay FETCH counts rose from 549/768 in delay2 soak38 to 3299/1158;
host skipped video slots rose from 226 to 440. Separate trials do not isolate
Wi-Fi jitter, but these results do not support lowering the default delay.

New isolated rigs2827/2829 exercise two128-byte messages in each direction
during600 game frames, holding the first unread until frame180 and requiring
BUSY for a third BEGIN while the second waits. Every byte, metadata field,
cursor and consumption was checked on AVR, software peer and both captures.
Reference46 passed but made220 optional UART calls, including32 empty reads.
Rig2829 uses EXCHANGE's existing OOB flag and at most one STATUS per16 completed
frames. Run47 passed with53 optional calls and zero empty reads. Recorded game
spans were12.538 versus10.767 seconds; the exact call reduction is75.91%, but
the separate timing observations are not an isolated network-latency benchmark.
The simulation still takes longer than600/60 seconds; no60Hz chat claim.

Run48 repeated the paced workload with1500ms direct loss at frame180. Both
peers fell back to relay, all messages/game inputs completed and direct traffic
recovered; the host route revalidated15.00ms after loss ended. There were still
53 optional calls. Full paired sync/UART passed in all three message runs;
minimum untouched worker stack was672/688/688 of2048 bytes. No new in-game
UART/Wi-Fi faults. Startup counts and the two pre-game framing events in46
are retained separately in the report.

Both message ROMs use59144 program bytes and3231 static SRAM bytes (865 linked
bytes left, not peak-stack proof). Each is one padded `.UZE` with concatenated
dependency data. No ESP firmware write or protocol extension was needed.
120 hardware-tool tests, native ASan/UBSan exercise tests for both policies,
two native peer loopbacks, linked ISR budgets and raw-capture replays passed.

Evidence: `../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/message-qualification/`.
Original AVR/BL5/EEPROM/fuses/lock and scope settings restored, latest
2026-11-22T07:24:08.805897 UTC. Units44–48 are archived/stopped; failed45 is
preserved, ESP a5cbf74d remains installed, no active owner. Next service49:
long paced-message rig2830 and30-cycle capture, then investigate remaining
main-loop message cost. Existing startup/boot/bulk/BL6/SPI-RAM and CUEX
SBI/CBI timer-flag/worker-clock follow-ups remain open.

## Long message soak and video timing, November 22, 2026

Run49 on unchanged `a5cbf74d` passed 18000 exact game frames, all60 messages
per direction,30 backpressure proofs per direction and zero empty reads.
The AVR made1588 optional calls and the peer1594, below the2340 bound.
Full360-second UART replay verified every input and message byte. Initial14s
physical sync passed; this is not full-soak video/pixel/audio qualification.
No new in-game Wi-Fi/UART faults; startup disconnect count2 is retained.
Worker minimum untouched stack672/2048 bytes. Direct-exclusive coverage
16856/17744 of18000 frames passed the unchanged90% gate in both directions.

The captured game span was326.280s. Offline decomposition shows message-bearing
intervals often taking two video frames. In short47,655 exact ordered replies
align the scope and analyzer clocks to1.252us maximum residual after drift
correction. Requests cluster around16.275ms from the vertical burst; game
replies end around2.259ms in the next field, messages around3.322ms. The AVR
then issues the next request near the end of rendering. Main-thread execution
was not directly probed; these gaps are not isolated CPU time or network RTT.

The next candidate experiment is a shorter hardware UART receive timeout
scoped to custom ownership, with the original stock setting restored on EXIT.
The source default is10 character times (roughly0.49ms at223722baud). Whether
reducing it helps replies fit in the video budget must be measured. The code
already wakes its worker on UART notifications and flushes ready replies
before network polling. No ESP change was made in this experiment.

Rig2830 remains one padded UZE with concatenated dependency data.124 hardware
tool tests and raw UART/scope/direct replays passed. Evidence and timing plot:
`../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/message-soak-qualification/`
and adjacent `message-soak-development/`. Original AVR/BL5/EEPROM/fuses/lock
restored at07:40:41.039440UTC; scope restored, unit49 archived/stopped, no owner.
Nextservice50. Failed delay1 soak45 remains failed; existing startup, boot,
bulk, SPI RAM, BL6 UART0/bootlib and CUEX timer-flag/clock follow-ups remain.

## Custom UART receive timeout, November 22, 2026

Candidate `39f1a66a` sets the ESP8266 RX timeout field to 1 while binary mode
owns the UART. It saves/restores the actual prior timeout fields atomically,
including disabled timeout, while preserving unrelated UART settings. No
protocol, AVR image, C3 or boot-stream change. All prior features and sdkconfig
remain enabled. Application growth is 128 bytes; the four-byte saved field
fits existing BSS alignment, so allocated DRAM and IRAM do not grow.

Native tests cover all 256 timeout states and the existing ownership, AT/TCP,
boot and relay paths. Full checks and ASan/UBSan pass. The sanitizer runner
was repaired to link the current SDK SHA-256 backend; its initial failure is
retained. The single padded `_ESPRXT.UZE` contains candidate and verified
`a5cbf74d` rollback. Delivery50, read-only preflight51 and application install52
passed exact checksums, byte/write-range audit, MD5, running build and startup
record checks. No private-region access occurred.

Trials53/54/55 passed 19,200 exact game frames and concurrent messages,
including 1.5-second direct loss and an 18,000-frame soak. The soak verified
60 messages and 30 BUSY proofs each way, zero empty reads and 1,589 AVR message
operations. Direct-exclusive coverage was 16,946/17,771 of 18,000 frames,
above the unchanged 90% gate. All worker watermarks were 672/2,048 bytes.
No new in-game Wi-Fi/UART faults. Startup Wi-Fi counts 2/3/2 and two pre-game
framing events in53 remain recorded. Full short-game sync, initial 14 seconds
of soak sync only; full UART throughout. No pixel/audio or power-cut claim.

Baseline49 versus candidate55: game span 326.280 → 321.471 seconds (1.474%
shorter); mean message-bearing interval 31.558 → 28.021 ms. However, ordinary
exchange median/p99 rose from 2.805/10.259 to 2.959/12.157 ms. These separate
runs support a modest observed message-workload gain, not a general latency
victory, 60Hz simulation with chat, or an optimal timeout. Next use paired
measurements to distinguish UART coalescing from worker/network phase effects.
The SDK/API and technical reference differ in their approximate timeout-unit
duration; precise interrupt timing remains to be measured.

Evidence: `../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/rx-timeout-qualification/`.
All raw replays matched. Original AVR/BL5/EEPROM/fuses/lock and scope restored,
latest 08:24:00.420680 UTC; units50–55 archived/stopped, no active owner.
`39f1a66a` remains installed. Recovery60/61 are prepared and unused; next56.
Retain all earlier startup, CUEX timer/clock, boot/bulk, SPI RAM and BL6 work.

### Local command timing versus rendering, November 22, 2026

Run 57 used unchanged ESP firmware `39f1a66a` and the same padded rig 2829 ROM
as the message tests. On one ESP boot, it issued 1024 local status operations
plus 64 deliberate cached retries at each of 8, 224, 224 and 8 rendered lines.
The inline mixer stayed active. No game server, peer or host polling ran during
capture; Wi-Fi remained associated. All 4352 transactions and complete active
sync windows passed; no new UART or Wi-Fi faults occurred.

| Rendered lines, order | Total time | Median ESP response gap | Mean delay after reply |
| --- | ---: | ---: | ---: |
| 8, first | 2.470 s | 0.698 ms | 0.191 ms |
| 224, first | 9.726 s | 0.691 ms | 6.814 ms |
| 224, second | 9.694 s | 0.689 ms | 6.793 ms |
| 8, last | 2.482 s | 0.695 ms | 0.194 ms |

About 99.3% of the additional full-height duration is between completed replies
and subsequent AVR requests. Same-clock UART timing and exact packet alignment
to scope sync show that these waits track video phase. They include parsing
and foreground scheduling, so this is not an exclusive CPU measurement or a
network RTT comparison. No receive-timeout A/B was performed here.

Run 56 remains an analysis-gate failure: its cadence check included a setup
render-mode transition outside the active test. The corrected checker retains
the observed 32.922 ms setup frame intervals and rejects abnormalities that
overlap the active window. Run 57 is a fresh complete repeat, not a relabeled
failure. Original AVR/BL5/EEPROM/fuses/lock and scope settings are restored;
latest restoration is 08:48:45.566819 UTC. No ESP or SD writes were needed.

Evidence: `../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/local-latency-qualification/`.
Raw replay matches live results exactly after JSON tuple/list normalization;
29 focused tests pass. The immediate next experiment is asynchronous optional
AVR message work across rendering, retaining all existing correctness gates.
Timeout/coalescing, setup cadence and the previously recorded hardware/emulator
follow-ups remain open. ESP `39f1a66a` is unchanged; service 58 is next and
recovery services 60/61 remain reserved.

### Optional message wait placement, November 22, 2026

The AVR-only overlap experiment keeps a message request on its live call stack,
queues its entire encoded frame, then moves the existing frame wait before
reply processing. The outer loop skips that consumed wait. It changes neither
the ESP firmware nor the protocol/kernel. Separate rig2831/2832 padded UZEs
retain the previous linked flash/SRAM totals. Native ASan/UBSan lifetime,
backpressure, retry and delayed/error-response tests pass, as do linked timing
and 40 relevant capture/analysis tests.

Hardware run58 passed600 exact frames, both128-byte messages in each direction,
both BUSY checks,53 AVR message operations and no empty READs. Full UART/paired
sync and direct-route audits pass; worker headroom is688/2048 bytes. No added
in-game UART/Wi-Fi faults; startup disconnect count2 remains recorded.

The experiment is **not promoted**: mean message-bearing intervals were
28.143ms in control53 and28.158ms in58. Overall game time changed from10.603378
to10.582132s, a0.20% reduction between independent Wi-Fi trials that does not
establish a causal improvement. The overlap loss/long-soak tests remain
unrun; the long image is only build-verified. The standard paced profile and
ESP39f1a66a remain the reference.

Evidence: `../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/message-overlap-qualification/`.
Original AVR/BL5/EEPROM/fuses/lock and scope restored at09:03:00.729408UTC.
Service58 is archived/stopped;59 is next,60/61 reserved. Next assess the existing
full-duplex input stream before adding wire commands. Its zero endpoint-delay
requirement needs explicit client-side equivalent input buffering; exact
sequence/cursor/retry/flow and host-peer behavior must be validated first.


### 2026-11-22: input stream62 baseline; recovery timer fix pending hardware

Input stream baseline62 and pending recovery-timer fix,2026-11-22

Run62 passed600 exact game frames (hash66338170), explicit client delay2 with
endpoint delay0, direct UDP, full D0/D1 capture and full paired CH1/CH2 sync.
No CRC/framing or new ESP UART/Wi-Fi faults. The peer checksum matched; the
stream used CHECK/CHECK_STATUS/END because the existing API rejects BARRIER.
Scope settings and original AVR/BL5/EEPROM/fuses/lock were restored and verified
at09:30:49.656360UTC. ESP39f1a66a is unchanged. No active session or service.

The single padded diagnostic UZE is rig2833,59656 flash bytes,3299 static SRAM,
797 bytes linked headroom. It retains borrowed upload bodies and bounded local/
remote input histories. Native tests cover both seats, upload/download loss,
TX backpressure, delayed replies, bad data/cursors and finite timeouts.

Hardware receipt span:11.707659s for599 intervals; median16.6535ms,p99 99.09437ms.
This is an input-only correctness baseline, NOT a promoted performance improvement.
No stream chat, forced direct-loss or18000-frame soak was performed.2us sync
samples do not establish cycle-level jitter, pixels or audio output quality.

Run59 originally failed only because the new audit rejected normal cancel-busy
replies. Its report remains failed. A separate corrected raw replay verifies
600 frames and sync, with12.573271s span. Fresh run62 passed the corrected audit.
Both raw recordings and original reports are retained.

Following those measurements, a native reproducer confirmed the stream scan
resetting the missing-frame FETCH retry timer while visiting ready prefixes:
8 FETCH requests in40ms instead of1. The narrowly scoped un_endpoint.c source
fix preserves retry timing, requests a new gap promptly, and avoids fetching
beyond submitted local inputs. Full tools/check.py and ASan/UBSan pass.
The fix is NOT installed or hardware tested. Whether it explains the measured
stalls, and whether it improves game performance, remain unproved.

Next build/qualify an all-features ESP candidate with a rollback to current39,
then remeasure stream latency/traffic and the existing paced-message reference;
follow with loss/soak if gains and correctness warrant it. Next service63;
60/61 remain old reserved recovery units, not available for unrelated tests.

Evidence: /home/datastream/dev/uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/input-stream-qualification


FETCH pacing candidate qualified on hardware, November 22, 2026 (runs 63–70)
-------------------------------------------------------------------------
ESP build 9d7c4237 is now installed. This supersedes the preceding pending-fix
status: the portable endpoint fix is built and verified on the ESP, with all
existing features retained. Scanning ready input prefixes no longer resets
the first missing input's 40 ms FETCH retry timer, and scanning stops at the
local upload cursor. Native regression: 8 FETCH requests in 40 ms before,
1 after. Full portable checks and sanitizers pass. Application size is 882624
bytes (+64); allocated DRAM/IRAM and sdkconfig are unchanged.

The single padded _ESPFET.UZE contains candidate and verified 39f1a66a rollback
payloads through packrom dependency=. Run 64 retained and verified it on SD;
65 verified the old application without flash writes; 66 independently audited
all 882624 application bytes, 216 erase sectors, RAM stub, MD5 and post-reset
build ID. No private regions were accessed. No loose runtime data files.

Hardware gates and independent raw replays passed:
  67: stream, 600 exact frames, 10.0590675 s analyzer span.
  68: unchanged paced-message control, 600 exact frames, 10.605026 s.
      Two 128-byte messages each way, BUSY/backpressure, zero empty READs.
  69: stream, 600 exact frames with 1.5 s direct-link outage, 10.042351 s.
      Both peers used relay fallback and resumed direct input. Host route
      expired 292.340 ms after blocking and recovered 15.958 ms after reopening.
  70: stream, 18000 exact frames/hash 0bc401a0, 304.424316 s analyzer span.
      Direct-only coverage 16421 outbound/17846 inbound, both above 16200.

Total: 19800 exact frames; no added in-game UART/Wi-Fi faults. Full short-game
paired sync passed. Long run has full UART coverage and an initial 14 s paired
sync sample only (882 packets, offered input cursor 825). No full-soak sync,
pixel/audio or cycle-level jitter claim. Minimum unused worker stack was 672
bytes for messages and 688 for streaming, of 2048 allocated. Two startup Wi-Fi
disconnects each in 68 and 70 remain recorded, with none added during gameplay.

Stream 62 baseline was 11.707659 s, p99 interval 99.094 ms; 67 is 10.059068 s,
p99 32.919 ms. ESP FETCH arrivals fell from 281 to 20 in the short trials.
Both host and ESP use the fixed endpoint in 67. Host-only 63 produced correct
inputs/sync but FAILED the direct-only outbound gate (37 < 100); its original
verdict and raw replay remain. Separate Wi-Fi trials do not isolate RF effects
or establish a universal speedup. The unchanged message control is effectively
flat: 10.603378 s before, 10.605026 s after. Long stream maximum interval remains
182.741 ms; host FETCH traffic remains about 57.6/s. ESP arrival bunching in the
long run is retained and cannot be interpreted as ESP send-clock retry timing.

Evidence: default/hardware-20261121/fetch-pacing-qualification/ contains results,
summary and a frozen 557-artifact SHA-256 manifest. Development/replay tools and
retained host-only failure are in fetch-pacing-development/ and run 63.
Candidate archive: custom-firmware/build/fetch-pacing-20261122/.

Original AVR/BL5/EEPROM/fuses/lock and scope settings restored and verified at
2026-11-22T10:16:20.764464 UTC. All services through 70 are terminal/archived;
no active bench owner. ESP 9d7c4237 remains installed. Next free service 73;
71/72 are unused recovery preflight/rollback to 39. Earlier reserved recovery
42/43/60/61 also remain unused and must not be reused for unrelated work.

Next experiments, not implemented or qualified here:
- Combine consumption acknowledgments with the next real input upload to
  reduce two AVR packets per frame toward one. Preserve actual sample timing,
  bounded retention, loss recovery and final receipt draining; do not invent
  future inputs. Use a separate ROM profile and unchanged control.
- Test optional messages concurrently with streaming. Existing message control
  is not that proof: um_datagram rejects pending requests to protect the cached
  retry body, and the stream pump currently rejects tagged replies. Do not
  simply remove these guards or introduce unbounded buffering.
- Investigate remaining speculative host FETCH traffic and long frame stalls
  without delaying genuine missing-input recovery. Keep all direct gates.
- Sync portable changes into the isolated emulator worktree. CUEX SBI/CBI
  timer-flag W1C handling and advancing worker-clock reminders remain open.
- Retain earlier setup-only 32.922 ms cadence, startup Wi-Fi, four physical
  consoles, bulk/bootservice, SPI RAM returning FF and BL6 UART0/fixed-bootlib
  follow-ups. No high-baud bulk or power-interruption qualification this round.


Combined input/consumption experiment, November 22, 2026 (runs 73–75)
-----------------------------------------------------------------
The isolated --input-stream --coalesce-stream profiles are rig2835/2836.
They carry consumption with the next actual upload after the existing frame
wait, retain bounded borrowed buffers, and confirm the ESP's final consumption
cursor before shutting down. A lost final upload or reply is retried. ESP
firmware remains the qualified 9d7c4237; no ESP firmware changes this round.

Both single padded UZEs use packrom dependency= and retain the entire asset
payload. Flash remains 59656 bytes; static AVR SRAM rises from3299 to3301 bytes,
leaving795 bytes linked headroom. Linked UART/mixer/sync and262144 PA7 states
pass. Full native ASan/UBSan tests pass for both seats and600/18000 frames,
including independent frame-wait sampling limits, TX pressure, lost/delayed
uploads/events, lost final receipt/reply and bounded missing-receipt timeout.
46 capture-analysis tests pass. An initial overstrict empty-receipt assertion
and a harness parenthesis typo were corrected before ISP testing; failed logs
remain with the final passing tests.

73 and74 passed all gates:600 exact frames each, confirmed final consumption,
full paired sync, no new in-game UART/Wi-Fi faults and direct-only coverage.
Uploads fell from1200 in baseline67 to601 in73. Total valid input UART bytes
(including CRC, escaping and delimiters) fell32036 ->23414, or26.91%. Download
events increased600 ->640, so the claimed saving includes both directions.
74 also passed a1.5-second direct outage with both peers using relay fallback
and resuming direct inputs. Host route recovery occurred113.091ms after
reopening; this is not a cross-clock latency or improvement claim.

75 is FAILED overall and must remain so. All18000 frames/hash0bc401a0 and final
consumption were correct; full UART and initial14s paired sync passed, with no
new in-game UART/Wi-Fi faults. It missed the existing90% direct-only outbound
gate by50 frames:16150 <16200 (inbound17875 passed). The host direct mask stayed
active throughout established play, and both peers sent no ordinary INPUT
packets in that interval. Additional Room-delivered copies conservatively
exclude frames from the direct-only proof; the trace cannot identify which
copy the ESP consumed. Do not lower the threshold or repeat simply for a pass.

Long input UART traffic fell949879 ->704372 bytes (25.85%); uploads36029 ->18028.
Wire receipt span was304.505718s versus304.424316s for70. Receipt p99 was17.569ms
and maximum184.338ms. Acknowledgment scheduling moved the timing markers, so
these intervals do not directly prove better simulation/input latency. The
long tail remains. Minimum unused ESP worker stack672/2048 bytes; two startup
Wi-Fi disconnects before75 remain recorded, with none added during gameplay.

The profile remains experimental despite the UART saving. Existing2833/2834
and qualified9d controls remain available. No streaming-chat qualification,
full-soak sync, pixel/audio, cycle-level jitter, high-baud bulk, bootservice,
power-loss or multi-physical-console claim is made.

Evidence: default/hardware-20261121/stream-coalescing-qualification/ contains
results, summary and322 frozen SHA-256 artifacts. Development, independent
replay/traffic tools, source-before archive and retained failures are in
stream-coalescing-development/. Sources and package identities are archived
per hardware run. All73–75 units terminal/archived;75 reset-failed after the
verified original AVR/BL5/EEPROM/fuse/lock restore at10:41:11.755632 UTC.
Scope settings restored, no active bench owner. Next service76; reserved
42/43/60/61/71/72 remain unused recovery. No ESP rollback was needed.

Next: compare recovery-lookahead policies natively using real endpoints and
actual delay2 sample production. Current scanning can request the first gap
several frames ahead. Compare current behavior, current-frame-only and a
one-frame lookahead under no loss, delayed/lost direct input, separate Room
latency/loss and ring wrap. Measure blocked simulation frames as well as
traffic; reducing a proof metric alone is insufficient. Run75's established
route interval contains17247 host FETCH requests and717 ESP FETCH requests.
Do not trade away genuine gap recovery to avoid speculative traffic. Detailed
requirements are in stream-coalescing-development/next-experiments.json.
Concurrent optional messages must preserve pending-request retry ownership.
Keep isolated-emulator synchronization and CUEX SBI/CBI timer-flag W1C/worker
clock follow-ups, plus earlier bulk/boot, SPI RAM and fixed-bootlib work.

2026-11-22: Recovery lookahead native experiment (no bench/ESP write)
-----------------------------------------------------------------
Added tools/hardware/input_lookahead_model.c and input_lookahead_check.py.
The model uses the production Room UDP handler and MAC, real portable client,
direct-route probes, pacing, metadata and wire codecs. Application samples
remain delayed by two frames, with eight retained slots; it models223722-baud
packet serialization, a255-byte AVR receive ring and held UART replies.
It uses250us steps, a1ms worker and16653/16667us video periods. These are model
assumptions, not new hardware measurements or an exact replay of run75.

Key finding: firmware/un_net.inc calls ug_recover even while UART is held.
That second caller requests the first missing input ahead of consumption.
Changing only input_duplex_service therefore leaves real recovery unchanged.
The initial model omitted UrGame.active and is retained as preliminary only.
The corrected negative control (matrix-v2) proves all endpoint-only policies
behave identically. A single recovery owner in ue_tick, with the legacy
ug_recover call guarded only for input_duplex, preserves background recovery.
The unlimited-lookahead ownership control matches baseline exactly in28 cases.

Final evidence: matrix-v5 has168 optimized runs (six policies,28 cases);
sanitized-v2 has84 ASan/UBSan runs for baseline, ownership control and the RTT
candidate, with identical results. Exact600/18000-frame hashes, accepted and
consumed watermarks, final receipt/Room release, ring wrap, minimum40ms retries,
direct expiry/recovery,8 deterministic loss seeds,40/80/160ms bursts and300ms
held UART output pass. An unsigned-shift issue in the test model was caught
by UBSan and fixed; old failure and all preliminary results remain archived.
The fix changes no optimized results. Production firmware sources unchanged.

The RTT candidate requests ahead only when ready-prefix duration is within
Room RTT +2*jitter +5ms, with current/unknown-RTT gaps always eligible. No new
protocol fields or persistent state. Clean18000-frame simulation: FETCH
17984 ->6272 (65.12% less), identical wait time and missed slots.600-frame
fast-LAN phase8:569 ->1, identical timing. Slow direct/fast Room improves
missed slots48/47 ->4/3, although maximum wait is not uniformly improved.
It is NOT universally faster:160ms recurring loss bursts increase missed
slots52/52 ->53/53 and peer1 accumulated wait1.449s ->2.164s. Slow-route loss
and outage cases otherwise mostly retain baseline behavior. Held UART output
still performs recovery (two FETCHes during the pause). RTT/period adaptation
after stalls deserves investigation before selecting a hardware candidate.

Evidence and limitations: input-lookahead-development/assessment.json and
input-lookahead-native-evidence/manifest.json. This does not exercise TLS
matchmaking, actual RTOS/ISR/PA7 timing, CHECK/END/CANCEL/EXIT, concurrent chat,
full video/audio, hardware stack/flash limits or multiple physical consoles.
Both simulated endpoints use the production worker; the historical Python
software opponent omits ug_recover, another reason this is not a75 replay.

No new UZE or firmware installation this round. Installed ESP remains9d7c4237;
last AVR/scope restore remains75 at10:41:11.755632 UTC. No active session/unit;
next service76, recovery reservations42/43/60/61/71/72 unchanged. Reverified all
322 coalescing artifacts and557 qualified9d artifacts. Run75 stays failed and
the90% direct-only gate stays fixed. Next: resolve the burst tradeoff, add a
worker/held-UART recovery regression, integrate one owner without changing
legacy modes, full native suite and measured ESP build, then a new padded
single dependency UZE containing candidate +qualified9d rollback for hardware
short/message/loss/soak trials. Existing frozen updater _ESPFET.UZE stays intact.
CUEX timer-flag/worker-clock, isolated-emulator synchronization, SPI RAM and
BL6 fixed-bootlib/UART0/bulk follow-ups remain in the earlier project notes.


Input-stream recovery qualification, November 22, 2026 (runs 76–82)
----------------------------------------------------------------
ESP build 7a9af5b9 is installed and qualified for the exercised paths below.
Streaming input recovery now has one owner in ue_tick, including while UART
output is paused. It fetches the first missing remote sample when the ready
prefix is within Room RTT + 2*jitter + 5 ms. Current-frame gaps and unknown
RTT remain eligible immediately. Prefix duration uses the configured game
tick, not the observed period: a stall must not inflate the horizon and delay
recovery. Legacy non-streaming ug_recover behavior remains unchanged.

The observed-period candidate's 160-ms burst regression was traced to period
inflation (18.805 ms observed versus 17 ms configured). Using the configured
tick restores the baseline 52/52 missed slots rather than 53/53. The final
33-case matrix adds 20/30/100-Hz cases and includes 198 optimized/sanitized/
integrated runs. Sanitized integrated firmware matches the selected policy.
No additional missed slots occur in these cases; waiting is not uniformly
lower. A 30-Hz burst case increases accumulated wait with unchanged missed
slots, and slow-direct/fast-Room increases one maximum wait while reducing
total wait and missed slots. See native-assessment.json for exact numbers.

The actual ESP-worker regression fails on 9d at premature future FETCH and
passes this build, including held UART output, an inflated measured period,
urgent gap retries at least 40 ms apart, slow Room RTT and legacy recovery.
Full portable checks, BL6-enabled integration and ASan/UBSan pass. Earlier
compile failures remain archived. Offline replay initially assumed stream
upload counters existed in the legacy-message summary; that reporting bug
was fixed without changing capture validation. Its failed log is retained.

Only src/un_endpoint.c and firmware/un_net.inc change in production.
Application size is 882688 bytes, +64 bytes; allocated DRAM/IRAM and build
configuration are unchanged. Existing features, including BL6 service, stay
enabled. This does not newly qualify every feature on hardware.

The single padded _ESPREC.UZE uses packrom dependency= and contains both the
candidate and qualified 9d7c4237 rollback: 1828352 bytes total. Run 76 staged
it on SD; 77 verified the old app without writing; 78 installed the candidate.
Independent capture replay confirms 882688 app bytes and 216 erase sectors,
no private-region access, matching MD5 2349d171f2b8bb988a72ae90341c2ae9 and
boot build 7a9af5b9. The earlier _ESPFET.UZE remains intact. Credentials, NVS,
partition table and ESP bootloader were not rewritten. Recovery services
83/84 are prepared but unused; no rollback was needed.

All four hardware gameplay trials and independent raw-capture replays pass:
  79: coalesced input, 600 frames, 10.008058 s UART receipt span.
  80: unchanged paced-message control, 600 frames, 10.496769 s analyzer span;
      two exact 128-byte messages each way. This is not streaming-chat proof.
  81: coalesced input with 1.5 s direct outage, 600 frames, 10.041366 s.
      Both peers used relay fallback and resumed direct inputs. Host route
      expiry was 286.957 ms after loss and recovery 72.035 ms after reopening.
  82: coalesced input soak, 18000 frames, 304.339223 s, hash 0bc401a0 and
      confirmed final consumption 18000. Direct-only coverage was 16777/18000
      outbound and 17678/18000 inbound, above the unchanged 16200 minimum.

All 19800 frames match their expected inputs/checksums. No new in-game UART
faults, Wi-Fi disconnects or resets occurred. Full paired sync passes for
the short trials. The soak has full UART coverage and only its initial
14-second paired sync sample; no full-soak sync claim. Minimum unused worker
stack is 672/2048 bytes in the legacy-message control, 688 in short streaming,
and 704 in loss/soak. Startup Wi-Fi disconnects remain recorded separately.

Run 75 remains FAILED for its original direct-only coverage gate. It used
the same coalesced AVR profile with 9d. Its long-run FETCH counts were host
17255 + ESP 742 = 17997; run 82 has 12583 + 530 = 13113 (27.14% fewer).
Long UART input bytes are 702166, versus 704372 in run 75 and 949879 in the
earlier non-coalesced run 70 (26.08% fewer than 70). Short-run UART bytes are
24436, higher than 23414 in run 73; the two-packet-to-one upload reduction is
retained, but asynchronous download counts vary. Do not claim all traffic
metrics improve in every run. These are separate Wi-Fi trials, not an RF-
controlled A/B experiment. The native model's 65.12% FETCH saving is not the
hardware result. Receipt timing includes foreground/UART scheduling and
cannot alone establish simulation/input latency gains.

Long receipt p99 is 17.543 ms and maximum 167.169 ms. Occasional long stalls
remain. Room arrival bunching remains visible and cannot establish the ESP's
send-clock retry spacing; the native tests independently verify that rule.
The bench is one physical AVR/ESP and one software opponent. No new claim
is made for multiple physical consoles, streaming chat, pixels/audio,
cycle-level sync jitter, high-baud bulk, BL6 bootservice or power loss.

Evidence: input-recovery-qualification/qualification.json and summary.txt;
input-recovery-development/ retains decision traces, source snapshots,
negative controls, all trials, replay tools and native assessment. The prior
2423 native-lookahead, 322 coalescing and 557 qualified-9d artifacts were
rehash-verified before freezing this qualification.

Original AVR application, BL5, EEPROM, fuse/lock bytes and scope settings were
restored and verified after every run. Last restore: 2026-11-22 11:57:58 UTC.
No active bench owner. Next free service is 85; reserved recovery services
42/43/60/61/71/72/83/84 remain unused. Installed ESP stays 7a9af5b9.

Next: synchronize portable changes into the isolated emulator worktree,
preserving the main emulator; investigate remaining recovery traffic/stalls;
assess bounded concurrent messages without breaking retry-body ownership.
Retain CUEX SBI/CBI timer-flag W1C and advancing-worker-clock follow-ups,
setup-only 32.922-ms cadence, startup Wi-Fi, multiple physical consoles,
SPI RAM returning FF, and BL6 UART0/fixed-bootlib/high-baud bulk work.


Isolated emulator input-stream alignment, November 22, 2026
---------------------------------------------------------
Worktree: /home/datastream/dev/cuzebox-ex-uzenet-84ab482e
New test binary: cuzebox-input-recovery. The earlier binary and pre-existing
worktree changes are preserved. No main-emulator or physical bench writes.
The installed ESP remains qualified 7a9af5b9 and the original AVR/BL5/EEPROM/
fuse/lock configuration remains restored from run 82.

All 32 vendored portable source/header files match qualified 7a9af5b9 after
CRLF-to-LF normalization. Only un_endpoint.c differed from the prior portable
snapshot. Refreshing that file alone was insufficient: the host adapter did
not dispatch asynchronous input uploads, parse uploads while PA7 held an
outgoing reply, or implement the real out-of-band cancellation fence.

The adapter now handles those paths with the same bounded pending-request
ownership as hardware. An encoded reply remains intact while streaming
uploads arrive; one later control request waits behind it and stops further
parsing until dispatch. Stream recovery belongs to ue_tick, including while
output is held; legacy recovery is guarded only for the duplex input mode.
The configured-tick lookahead and 40-ms retry rule therefore remain effective.
CANCEL drains the complete Room CLOSE fence before reporting success. The
host's TCP callback is serviced during that wait, as the independent AT task
does on hardware. Snapshot/timed-upload dispatch follows the same receive
path, but this round's new cartridge integration exercises input streaming.

Three independent regressions fail against the old host adapter with the
updated core and pass against the new adapter: held-UART escaped input,
worker-owned recovery and cancellation fencing. Native tests also cover
ordered replies across a 300-ms pause, current-gap retries, no request beyond
local uploads, slow-RTT lookahead despite inflated observed frame period,
legacy recovery, partial CLOSE acknowledgement and idempotent cancellation.
Both normal adapter builds (with/without OpenSSL) and ASan/UBSan pass.
The first fixture omitted the already-established transparent connection;
that fixture was corrected and its failure retained. Re-running all three
negative controls against the final fixture still fails at the intended
behavioral assertions. No validation threshold was weakened.

A fresh full emulator build passes. The existing AVR PA7/UART/EXIT/stock-AT
probe and two-cartridge 32-exchange Room test still pass. New --stream mode
in tools/test_uzenet_room.py runs two actual AVR cartridges through the real
local mutual-TLS Room/UDP server. Both consume all 600 expected one-byte input
values, acknowledge the final 600 cursor, wait for each other's completion,
cancel through the actual server CLOSE fence and return via EXIT. This
checks frame-counter wrap beyond the 64-slot history and UART escaping.
The Room fixture uses its test identity hook and temporary certificates;
production provisioning is not part of this test. No runtime SD assets are
required by the synthetic cartridge. Temporary build files are not deployed.

Limits: the synthetic AVR test has no video or HSYNC UART scheduler. It is
not a timing benchmark, packet-loss sweep, multi-physical-console test or
full firmware emulation. The host worker executes atomically on emulated
cycles; ESP RTOS preemption, RF latency and the hardware's long stalls remain
unmodeled. The host adapter still lacks BL6 transfer-service and score-service
integration. Portable source parity is not complete platform feature parity.
CUEX SBI/CBI timer-flag W1C and advancing-worker-clock calibration stay open.

Evidence: emulator-input-recovery-qualification/qualification.json contains
source/binary identities, commands, logs, negative controls and limitations.
No hardware service numbers were consumed; 85 remains next free, and all
existing recovery reservations remain unused. Next: attribute the remaining
long hardware frame stalls using saved run 82 captures and host event traces,
keeping their separate clocks explicit, before another firmware experiment.


Long-stall attribution, November 22, 2026 (saved hardware run 82)
--------------------------------------------------------------
This is offline analysis of qualified 7a9af5b9/rig2836 evidence. No firmware,
bench wiring, network settings or physical device state changed. Original
AVR/BL5/EEPROM/fuse/lock and scope restoration remain verified from run 82.

Added tools/hardware/stream_frame_timing.py with three regression groups for
late/already-available input, repeated packets and invalid receipt timelines.
The full raw UART capture was decoded again and its 18000-frame hash0bc401a0,
exact data, final consumption and error-free framing were rechecked. The
17999 consumption-receipt intervals reproduce the original statistics.

Each interval is partitioned on the single analyzer clock at the first
complete UART event containing that frame's remote input. Before that point,
the AVR cannot consume the input. The remainder includes AVR foreground/video
scheduling and receipt serialization; it is not an isolated CPU benchmark.
Duplicate events retain first availability, and duplicate receipts do not
move the earlier consumption marker. Receipt construction cannot precede
completion of the input packet; missing, regressed or skipped cursors fail.

All 23 intervals above 100 ms fall in the host scan-completion context.
The window was recorded before examining run 82's per-frame result: observed
completion minus 12 s through completion plus 250 ms, using the earlier
controlled scans' 11.726/11.820-s durations as context. Actual scan start in
82 was not observed. This remains descriptive correlation, supported by the
earlier controlled run 11, not a new controlled intervention.

Longest interval: 167.169 ms at frame5362. Its needed remote input completed
161.875 ms after the previous receipt; the next receipt completed 5.294 ms
later. Across the entire game, the remainder after availability is at most
17.6775 ms. No >100-ms pause is explained by delayed AVR consumption after
input is already available. Waiting before UART availability still includes
ESP/transport/UART work; it is not an isolated network one-way measurement.

Outside the completion-relative context: 17467 intervals, p99 17.5175 ms,
maximum 67.059 ms, 53 above 33.333 ms and none above 100 ms. Inside: 532
intervals, 39 above 33.333 ms, including all 23 above 100 ms. The unqualified
assertion "all stalls are solved" would be wrong: shorter pauses remain.

Independent host-clock correlation uses each input's first successful direct
send or Room forward and the first cumulative ESP RELEASE acknowledging its
consumption. It accounts for redundant samples and covers all 18000 frames.
This elapsed interval includes two network directions, game scheduling and
batched RELEASE, so it is neither pure RTT nor one-way latency. All 23 long
UART intervals' consumption acknowledgements are in the scan context. The
largest host loop gap across their causal offer-to-ack intervals is 1.254 ms.

There are 26 gaps above 100 ms between any accepted incoming direct packets,
not merely between game inputs. All are in the same scan context; the largest
is 165.084 ms. During each, the host successfully queues 3–7 outgoing direct
packets and continues its loop (maximum gap1.187 ms). Socket enqueue is not
RF transmission. Together with the previous controlled scan experiment,
these observations support treating the severe cluster as a network-path
limitation rather than evidence for changing ESP worker priority.

No clocks were aligned or subtracted across instruments. The original
per-frame host RUN window refers to the software peer's counterpart frame,
which may run earlier than the AVR. The separate causal analysis uses only
host-clock offer/RELEASE timestamps for its loop-gap claims. Full long-run
sync/pixels/audio were not measured; run82 has an initial14-second sync sample.

Plot: stall-attribution.png/pdf. Machine-readable UART and causal-host CSVs,
decoded packet cache, scripts, test logs and source hashes are preserved in
stall-attribution-evidence/. Prior qualified measurements/verdicts are intact.

Network conditions remain unchanged. eno1 has no carrier, so this bench has
no available wired-host path. Earlier NetworkManager in-memory BSSID reapply
was unsupported and profile-reload permission denied; no bypass attempted.
SPI RAM presence remains unconfirmed (earlier probe read FF); a user question
is pending, but UART0 build preparation does not depend on the answer.

Next hardware phase: prepare and validate a BL6 UART0 build for the actual
ATmega644, retaining the fixed BL5 bootlib addresses, 0x6000 marker and4-KiB
limit, with USART1 retained only as an optional supported-target build.
The current prototype targets ATmega644P/USART1; the bench's m644 device
header defines only USART0. GPIO PD3 remains the official ESP reset pin.
Do not run the existing USART1 image on this bench. Keep old artifacts and
test all relevant linked instruction/cycle models before ISP deployment.
High-baud payload/SPI/SD testing and the boot-phase clock regression remain
unqualified. Missing-RAM fallback can be tested if the chip is absent.
Game-side shorter stalls, streaming chat, multiple physical consoles, startup
Wi-Fi and CUEX W1C/worker-clock follow-ups remain open. Service85 is still
next free; existing recovery reservations remain unused.

## 2026-12-21 Cold-Boot & Room-Join Hardware Fixes (`f8ef9a5c`)

Verified end-to-end on real Uzebox + ESP8266 hardware running `UN_TOOL.UZE`
v1.2 build `2026122111` (2 MiB app `24a99a32...`, 1 MiB app `c3e24d34...`,
`UZENET4.DEP` `b57d08f8...`) and `BARBARIN.UZE` (`b18db877...`, CRC32
`0x6eec07d3`), connecting over `9600` -> PA7 -> `UN_SET_BAUD(115200)` ->
`UM_START` -> `UR_OPEN` -> `UNCT` ticket -> UDP `34567` `UR_HELLO`/`UR_CONFIRM`
-> `UC_WAITING` -> `UR_PEER_INFO` on the **first cold boot** with zero retries.

Four independent ESP8266 firmware bugs were uncovered and fixed (every one
affected all UzeNet games using the unified binary PA7 `UN_SET_BAUD` protocol
on `--boot6 --deferred-link` builds):

1. **Baud-switch shift-register clipping (`0x7E -> 0xFE` on `UN_SET_BAUD(115200)`)**
   - `uart_wait_tx_done()` returns when the ESP8266 TX FIFO empties while the
     final byte is still in the hardware shift register (~1.04 ms at 9600 bps,
     ~100 us at 115200 bps). Flipping baud immediately truncated the closing
     `0x7E` frame delimiter into `0xFE`.
   - Fix (`custom-firmware/firmware/un_esp.inc`): added `un_uart_switch_baud()`
     to wait `ets_delay_us((prev <= 19200u) ? 2000u : 250u)` after
     `uart_wait_tx_done()` before calling `uart_set_baudrate()`.
   - Follow-up: `un_coproc.inc` (lines 83-86, 224-225, 327-329) still calls
     `uart_wait_tx_done()` + `uart_set_baudrate()` without this drain delay.

2. **Dangling `else` across `#ifdef CONFIG_UN_BOOT6_HOST` blocking `UR_OPEN`**
   - In both `un_at_read()` and `un_at_available()` (`un_esp.inc`), the `else`
     after `if (un_inject_count && un_transparent)` inside
     `#ifdef CONFIG_UN_RELAY` attached only to the first `if` inside
     `#ifdef CONFIG_UN_BOOT6_HOST`. Both functions fell through and returned
     `0` on every `--boot6` build, so `UR_OPEN` was never sent (`010A0100`).
   - One-shot diagnostics returned `3F19F05F` (`un_inject_count=25`,
     `un_d_avails=15`, `un_d_reads=0`) and `FF000000` (`s_pdata - s_pbuffer=0`),
     confirmed in Xtensa disassembly.
   - Fix (`custom-firmware/firmware/un_esp.inc`): unlock `un_rx_lock` and
     return `un_inject` directly inside `#ifdef CONFIG_UN_RELAY` in both
     functions (disassembly re-verified).

3. **Cold-boot `E1 03` (`UM_LOW_ACK` timeout) from dropped `un_pin_requested`**
   - `un_service()` cleared `un_pin_requested = false` unconditionally before
     calling `un_enter()` and discarded its return value, violating
     `un_enter()`'s retry contract. Right after `un_link_go()` entered
     passthrough, `at_task` was often still printing `"\r\n>"` at 9600 bps
     (`un_legacy_writer == true`), causing `un_enter()` to fail once and drop
     the pulse forever while `uzenet-room` logged a fresh TLS connection at
     that exact second.
   - Fix (`custom-firmware/firmware/un_esp.inc`): keep `un_pin_requested` armed
     and retry `un_enter()` every `1 ms` (`un_worker` polls at `1 ms` when
     `un_pin_requested` is set) for up to `1500 ms` (`UN_PIN_RETRY_MS`), using
     `un_pin_link_ready` so `unsl_entry()` is not re-entered once ready. On
     timeout expiry, log `un_diag_fault(0x06000300u | un_enter_fail_mask)`.

4. **Cold-boot `E4 04` / `010A0100` from `trans_config_reinit()` transmit-fn race**
   - One-shot diagnostic `diag4` returned `17001119` (`un_transparent=1`,
     `un_capture=1`, `un_ticket_pending=1`, `un_d_n_ok=1`, `un_d_avails=1`,
     `un_d_reads=1`, `un_d_last_avail=25`, `un_inject_count=0`), while
     `uzenet-room` received zero bytes of `UR_OPEN`.
   - Disassembly of `libesp8266_at_core.a` `trans_config_reinit()` (`0x40239250`)
     showed it posts `ESP_AT_STATUS_TRANSMIT` (`un_transparent = 1`) **before**
     calling `at_port_print("\r\n>")` and `at_transparent_transmit_set_func()`.
     When `un_at_read()` returned `UR_OPEN` in that window,
     `at_transparent_transmit()` (`0x40232e5c`) silently dropped it (returning
     `0` when `s_at_transparent_transmit_fn == NULL`, or `-1` before
     `link_id >= 0` / `mode & 1`).
   - Fix (`custom-firmware/firmware/un_net.inc`): retain the exact 25-byte
     `UR_OPEN` frame (`un_open_req`) and resend it with the same nonce after
     `1000 ms` (up to `4` retries) if `un_client.state == UC_TICKET` and
     `!un_inject_count && !un_control_used`. Idempotent on `uzenet-room`
     (`un_room.inc:318`).

### Why Emulation Missed These Bugs & CUEX Parity Alignment

- `cuzebox-ex` (`cu_esp_uzenet.c` / `cu_esp_uzenet_net.inc`) switches baud rate
  instantaneously without a shift-register drain delay, injects `UR_OPEN`
  directly via `cu_esp_net_send()` rather than ESP-AT's `un_at_available` /
  `un_at_read` / `at_transparent_transmit` callback chain, and previously
  dropped `un_entry_pending` after `250 ms` or on the first busy check instead
  of mirroring `unsl_entry()` + `un_pin_requested`'s `1 ms` / `1500 ms` retry.
- Updated `cuzebox-ex` (`cu_esp_uzenet.c`, `cu_esp_uzenet_net.inc`) to mirror
  `unsl_entry()` deferral, the `1 ms` / `1500 ms` `UN_ENTRY_RETRY_MS` loop,
  shift-register/UDR-empty gating before `UN_SET_BAUD` switches, and the `1 s`
  idempotent `UR_OPEN` retry (up to `4` retries).

### Real-Hardware Evidence (`uzenet-room`)

- `2026-12-22 02:12:32 UTC`, `63.231.161.142:55893` (TLS):
  `bytes_received: 3233`, `data_segs_in: 57` (`UR_OPEN` + ~50 `UR_PEER_INFO`
  queries), `bytes_sent: 8757`, `data_segs_out: 89`.
- Cold boot skipped `E1 03` and `E4 04` completely and sat in the live
  `BARBNET1` waiting room for the full 30 s wait (`E3 02` / `CONNECTION TIMEOUT`
  is Barbarian's label for `UMP_CONNECT` expiring when no second player joins).

5. **Cold-boot `E4 08` (web) / `E4 07` (hardware) from missing `ue_reset()` at boot**
   - Loopback capture on `uzenet-room` (`lo` UDP `34567`, `2026-12-22 03:16:53 UTC`)
     caught the first `US_HELLO` pair right after `UR_READY`:
     - Web → Hardware: `01 01 00 04 11 04` (`tick = 17`)
     - Hardware → Web: `01 01 00 04 00 04` (`tick = 0`)
   - `un_services.c:135` rejected `p[4] < 10`, raising `E4 08` (`UE_METADATA`)
     on the web emulator immediately (`US_END` sent 97 ms later) and leaving
     hardware to time out with `E4 07` (`UE_NEGOTIATION`).
   - Root cause: `static UnEndpoint un_endpoint;` (`un_net.inc:50`) is zeroed in
     BSS, and `ue_reset(&un_endpoint)` (which sets `policy[3]=17`, `read_peer=4`,
     `name_fallback='?'`) was only called inside `un_net_close()` on session exit,
     never on cold boot. Both `cu_esp_uzenet.c` and `browser_endpoint.c` called
     `ue_reset()` on init/connect, hiding the bug in emulation. On hardware,
     retrying ran `un_net_close()` → `ue_reset()`, so the second attempt sent
     `01 01 00 04 11 04` and succeeded.
   - Fix (`custom-firmware/firmware/un_net.inc`, `un_esp.inc`): added
     `un_net_init()` calling `ug_reset(&un_game); ue_reset(&un_endpoint);` and
     invoked it from `un_start()` at boot.
