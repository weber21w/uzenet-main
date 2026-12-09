# Hardware diagnostics and private fault tests

These observations do not change game pacing, input ownership, baud, saved Wi-Fi,
credentials or match compatibility. No telemetry packets are sent. Counter storage
is boot lifetime, separate from CANCEL/START. Existing PERFORMANCE pages and AVR
game transports remain unchanged.

`AT+UNDIAG?` works in command mode without joining a match. The service-profile
build emits pages 0, 1, 2, 3, 5 and 6, plus page 7 on ESP8266 when the worker
exists. Normal builds also emit reset-retained pages 4, 8, 9 and 10, described
below. Each line is `+UNDIAG:<page>,<48 lowercase hex digits>`, followed by OK.
A private fault build
also emits page 4. Older builds emit only pages 0–3 (plus private page 4 when
enabled). Each line contains 24 bytes. Pages are sampled observations,
not a simultaneous snapshot.

In binary mode, control 6 with one page-selector byte returns type 0x86 and the
same 24 bytes. Invalid pages return UN_ERROR. Control 8 echoes 0..24 payload bytes
as type 0x88, using normal framing/escaping/CRC. It does not submit inputs, advance
simulation, require TLS or consume transaction tags. Use PA7 readiness and one
outstanding control request.

All words below are unsigned little-endian 32-bit values unless noted.

| Page | Six words |
| --- | --- |
| 0 | Custom source fingerprint; SDK reset-reason code; retained boot count; previous boot's first recorded fault; previous source fingerprint; uptime milliseconds |
| 1 | CRC failures; malformed frames; observed FIFO overflows; framing-error events; parity-error events; software RX-buffer-full events |
| 2 | Longest PA7 pause in microseconds; longest active worker service gap in microseconds; longest worker service duration in microseconds; service calls; total pause microseconds; actual UART baud |
| 3 | Packed radio status; disconnect events; connection events; last disconnect reason; free heap; minimum free heap |
| 5 | Maximum elapsed microseconds in UART phase; boot phase; network receive phase; network scheduling phase; endpoint phase; service mutex wait |
| 6 | Maximum elapsed microseconds in recvfrom; sendto; packet MAC; admitted UART flush; minimum sampled active-session byte-addressable heap; sample count |
| 7 | `STK1` magic (0x314b5453); allocated worker stack bytes; minimum untouched worker stack bytes; flags (bit 0: live heap-free packet MAC); reserved zero; reserved zero |

Page 7 queries the SDK stack-fill watermark only on request, under the existing
bridge locks. It adds no static state or per-packet scan. The pinned ESP8266
port's `StackType_t` is one byte; both stack words explicitly convert SDK units
to bytes. This page is absent on ESP32-C3 and before worker creation. The
watermark covers the worker's lifetime and exercised paths, not every possible
call path. A private `CONFIG_UN_MAC_BENCH` image substitutes the `MAC1` page
described below; consumers must check the magic before interpreting its words.

Pages 5 and 6 add 48 bytes of static state. They take elapsed-time observations
only while a Uzenet session is active, using the existing microsecond clock.
Intervals include preemption and interrupt time. Nested stages and independent
maxima must not be added together or treated as one event. They do not identify
radio airtime or establish absolute host-to-device latency.

The page 6 heap word is the minimum `MALLOC_CAP_8BIT` free-heap observation at
active worker boundaries; zero samples means no valid observation. It is not
an allocator low-water mark or a measure of the largest contiguous block. Short
allocation peaks between samples can be missed. No packet logging, dynamic
allocation, saved settings, or game protocol changes are introduced by these
pages. Instrumentation overhead must be kept consistent in comparisons.

Candidate `3a3d2c70` and its source/build archive are in
`build/service-profile-20261117/`. It was installed and verified on November 21
local time, with two passing 600-frame video/inline-mixer game trials. Relative
to prior installed `121d1742`, the application is
512 bytes larger and DRAM BSS is 48 bytes larger. This candidate also includes
the separately tested boot-service clock refresh, so a comparison is not an
instrumentation-only A/B experiment.

At requested 223722 baud, same-clock D0/D1 capture measured median complete
request/reply times of 3.39 ms (two-frame delay) and 3.49 ms (one-frame delay);
maxima were 38.16 and 35.91 ms. The lowest sampled active-session byte heap was
11600 and 11728 bytes. Both trials had correct data, no new UART faults or
Wi-Fi disconnects, and no unexpected sync periods in the paired scope record.
These short trials do not establish sustained connection reliability: an
earlier SD staging attempt stopped on a beacon timeout. The host LAN address
also changed, so historical timings are not a controlled comparison.
Full evidence and scope/ISP restoration records:
`../../uzebox-master/demos/BootloaderUzenet/default/hardware-20261121/service-profile-qualification/`.

On the pinned ESP8266 SDK, both heap words cover `MALLOC_CAP_32BIT` regions.
The minimum word is the sum of each region's historical minimum; those minima
need not have occurred together. It does not identify the low-water phase,
byte-addressable heap availability, or largest contiguous allocation. Record
those separately before budgeting buffers. The active worker requests a 1 ms
wait after each service (1000 Hz RTOS tick in the installed 121d1742 build);
service work, mutex waits and preemption add to the actual interval.

Radio word 0 has signed RSSI in byte 0, channel in byte 1, SDK power-save mode in
byte 2, and validity flags in byte 3: bit 0 AP information available, bit 1 power
mode available, bit 2 event observer registered. No SSID, password, identity,
traffic key or packet payload appears. Counts cover events observed after
registration, not inferred events before startup.

The source fingerprint is generated by apply_overlay.py; pair it with compiler,
SDK and configuration information when comparing builds. The RTC breadcrumb is
a checked 20-byte no-init record. Power-on clears it. It records the first
UART/backend fault, not a stack dump or exception PC; SDK reset reason separately
identifies panic/watchdog resets. Warm-reset retention depends on the target.
Fault words contain source in bits 31..24, stage in 23..16, reason in 15..8 and
peer mask in 7..0. Source 6 reasons 1/2 mean FIFO overflow/other UART I/O failure.
No flash writes are made.

Timing is observed at worker service boundaries using the SDK microsecond clock.
It includes interrupt/task interference and is not a cycle-exact GPIO trace.
Counters wrap modulo 2^32; a single interval must be shorter than that clock
period. UNTestRig independently measures AVR round trips and bytes arriving after
PA7 pauses. Keep instrumentation enabled consistently when comparing builds.

## Private deterministic faults

CONFIG_UN_FAULT_INJECTION defaults off and requires the Room backend. Normal
builds have no fault state, delay-slot storage or fault command handler.
build_firmware.py and package_firmware.py reject production packaging when it is
enabled. Build a private image explicitly for tests.

`AT+UNFAULT=<seed>,<every>,<mask>,<delay_ms>` configures outgoing custom UDP faults.
Seed: 0..2147483647; every: 0..65535; mask: 0..15; delay: 0..2000 ms. Every zero or
mask zero disables injection. Each configuration restarts the generator/counters and discards its pending delay.
Settings/counters are volatile. Wi-Fi/TLS/AT/LAN
traffic is unaffected; these controls do not inject physical UART framing errors.

Mask bits: 1 drop, 2 duplicate, 4 corrupt the authentication tag, 8 delay. Every
Nth eligible packet selects an enabled effect using a seeded LCG. One delayed
packet is retained. If that slot is occupied another delay selection passes
through and increments queue-full. LEAVE bypasses faults; close clears pending
data. This is a bounded fault model, not a general network emulator.

Binary control 7 takes nine bytes: seed LE32, every LE16, mask, delay LE16.
Reply 0x87 contains one byte (1 accepted, 0 invalid). Production rejects it as
unsupported. Diagnostic page 4 exists only in fault builds: current PRNG seed,
eligible packets, selected packets, delay-slot-full count, then every LE16,
delay LE16, mask byte, pending byte, two reserved zero bytes. Identical seeds
reproduce decisions for the same ordered packet sequence; task/Wi-Fi scheduling
can change that sequence, so retain settings and counters.

Run tools/check_diagnostics.py for normal and ASan/UBSan codec/bridge/fault tests.
These do not establish physical timing or electrical correctness.


### ESP8266 connection timing

In AT command mode, `AT+UNSSL?` returns boot-relative milliseconds for the
latest station IP event and latest synchronous ESP-TLS attempt:

`+UNSSL:ip,start,dns_done,tcp_ready,tls_done,attempts,failures,stage,result`

Subtract successive timestamps (unsigned 32-bit wrap) to estimate resolver,
TCP, and TLS costs. TCP includes socket setup; TLS includes certificate/context
setup. Start minus IP is time before the SDK connection began, which may include
AT-layer work. Stage 0 means no attempt, 1 started, 2 resolved, 3 TCP ready, and
4 returned; unset boundary timestamps are zero. A returned result of 1 is
success, 0 is timeout, and -1 is failure. Counts include all synchronous
ESP-TLS attempts since boot; query before other TLS activity to isolate the
saved Room connection. The command reads RAM counters and does not alter the
connection, credentials, TLS settings, or flash.

The ESP8266 diagnostic build also appends up to four retained failure records:

`+UNSSLERR:attempt,elapsed_ms,result,esp_error,tls_error,certificate_flags,connection_state,handshake_state,last_errno,heap8,min_heap8`

Records survive later successful attempts until module reset. Codes are copied
before the SDK TLS owner frees its context; the SDK error object is not cleared.
`tls_error` uses the SDK's positive magnitude for a negative mbedTLS return.
The final two values are current and boot-minimum byte-addressable free heap,
measured after the failed call. They do not establish the size of the largest
available allocation. `last_errno` is observational and may reflect SDK logging.
Only codes, counters and states are retained, never credentials or TLS payloads.
The original `+UNSSL` line remains unchanged. The instrumentation and memory fix are hardware-validated in the2026-11-23
[investigation](../build/radio-tls-investigation-20261123/FINDINGS.txt).

Compare several fresh boots and reconnects. Confirm the ESP sees a station IP,
the Room replies, and capture the counter before running an update check.
The pinned firmware build has this instrumentation; physical ESP8266 timing
still requires measurement.

### Fixed-bench measurements, 2026-11-17

The installed ESP reported fingerprint `431eb04d`, AT 2.3.0.0 and SDK
`v3.4-c965e03d`, compiled November 3. This is not the current generated
development fingerprint. Its `AT+UNDIAG?` works; `AT+UNSSL?` returns `ERROR`.
The matching installed source snapshot has not been established.

The headless ATmega644/UART0 ATPROBE diagnostic captured both UART directions
at 2 MS/s. With echo disabled and sleep mode 1, selected steady-rate windows
passed 78 queries at 9600, 278 at requested 115200, and 285 at requested 223722.
The ESP reported rounded rates 115273 and 224089; scope timing independently
agreed. No UART fault counters, AVR receive-fault/timeout markers or analyzer
framing errors occurred in those windows. This does not qualify continuous
traffic, video-active reception, PA7 flow control or game networking.

Two observations need follow-up on a matching/current firmware image:

- One-pass startup probing sometimes missed the AT link. Repeated guarded
  probes at saved 9600 recovered it; the longer capture showed normal flash
  boot mode `(3,6)`, followed later by `CLOSED`/busy responses and usable AT.
  The cause of the delay is not isolated. The 115200 run's minimum-since-boot
  heap was 1024 bytes, with about 35.9 KB free during the survey; this alone
  does not demonstrate an allocation failure.
- During 9600-to-115200 `AT+UART_CUR`, the response began `CR LF O K CR`, but
  the last LF ended early and decoded incorrectly at 9600 in two captures.
  Probing the new rate succeeded afterward. Audit actual TX completion before
  reconfiguration, including custom hooks and the UART driver. Current pinned
  SDK source already waits for FIFO empty plus a byte delay, so this evidence
  does not justify assuming a particular one-line fix is sufficient. Exercise
  the separate boot-service baud-switch path too. UNTestRig already permits a
  missing old-rate ACK while requiring successful new-rate communication; the
  new diagnostic now follows that approach.

Local evidence is under
`/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/default/hardware-20261117/`:
`at-speed-comparison.json`, `at-speed-115200-e0-2/baud-transition.json`,
`at-speed-115200-e0-3/`, and `at-speed-223722-e0-1/`. Raw samples, source/package
snapshots and unsuccessful attempts are retained. The associated
`tools/hardware/at-probe/README.txt` gives timing definitions and replay commands.
Original AVR flash, EEPROM and fuses were restored and verified after every
trial; no ESP firmware was flashed and no physical connections moved. Keep this
dataset separate from CUEX's older fingerprint `805b233a` calibration.


### Nov 17 LAN transfer and PA7 baseline

Physical ESP fingerprint remains `431eb04d`; no ESP reflash was performed.
UNTestRig ISP build 2801 passed 1024 escaped echo exchanges in each of four
cases: 115200/223722 baud, polled/scanline-buffered. AVR-observed pause tails
were 8 of advertised 13 bytes and 19 of 24 bytes. Independent UART captures
have no framing/CRC errors in the echo windows. PA7 is not directly probed.
The buffered echo workload has an intentionally frame-quantized pause; it is
not a game RTT measurement. Post-echo diagnostics had no UART faults, maximum
active worker gap 3383 us and work duration 3336 us (observations, not bounds).

Full 128-line mode-80 bulk tests at 223722 verified 256 KiB three times with
1 KiB passive reads (17.083/17.117/17.450 s) and three times with 4 KiB requests
(13.350/13.650/13.500 s). The same 256-byte UART ring and null mixer were used.
Median throughput improved 26.8%, to 19.4 kB/s. Two captures for each block size
independently validate the entire stream and CRC32 `0f4ef0f6`; there are no AVR
UART errors. Scope snapshots during transfer show no missing sync intervals.
The 4 KiB runs use 80-85 returned blocks because the ESP may return less than
the requested maximum. They do not allocate a 4 KiB AVR buffer.

The 115200 trials remain failing: 1 KiB requests stopped after 86349 correct
bytes, and 4 KiB requests after 169600. Both have captured WIFI DISCONNECT,
no wire framing error in the payload window, zero AVR UART errors, and no ESP
reboot. The latter's disconnect reason is 200 (beacon timeout), with one added
disconnect and one reconnect. The 4 KiB session started with two ESP framing
errors from prior startup/rate discovery; none were added by its transfers.
Do not claim the block-size optimization fixes Wi-Fi reliability. Exact
cause of beacon loss remains open; the last-reason counter can also be
superseded by a subsequent failed reconnect (201).

Evidence: `uzebox-master/demos/BootloaderUzenet/default/hardware-20261117/`
`lan-rig-1`, `lan-rig-4k-1`, and `lan-bulk-comparison.json`. AVR session manifests
record verified restoration separately from transfer outcomes. These rates
are general AT passive-receive measurements, not BL6's specialized fast grant
protocol, and do not qualify longer game renderers or an active audio mixer.


The optimized AVR CRC32 test (build 2804) subsequently passed three 256 KiB
transfers at 298295 baud, 11.883/10.767/11.100 seconds, median 23.6 kB/s.
No ESP faults/disconnects were added. The initial 2803 trial with the old CRC
failed at AVR offset 1100 with software ring overflow; its complete first
4096-byte UART block was correct. Checksum processing pressure was therefore
part of that failure, not a demonstrated ESP transmitter baud limit.

The final 2804 diagnostics also exposed an invalid worker-work maximum:
4294966397 us (unsigned representation of -899), at only 496736 ms uptime.
Treat it as a diagnostic anomaly, not a measured 71-minute service stall. The
pinned SDK esp_timer_get_time reads shared g_esp_os_us plus the CPU cycle
counter without a critical section; investigate an atomic microsecond helper
and physical verification. AVR and external wire transfer timings are separate
and remain usable. Evidence is lan-rig-crc-1/diagnostics-final.json.

### ESP8266 diagnostic clock snapshot fix (2026-11-17)

The physical build-2804 bulk run ended with `max_service_work_us=4294966397`
(unsigned -899 us) at only 496736 ms uptime. In the pinned SDK,
`esp_timer_get_time()` independently reads `g_esp_os_us` and CCOUNT; the tick
ISR adds CCOUNT to that base and resets CCOUNT. A tick between those reads
can create the observed backward step. The host regression reproduces the
exact -899 us delta and verifies a short critical section around the snapshot,
including PA7 diagnostic reporting and legitimate 32-bit microsecond rollover.
Worker execution remains outside the critical section, and durations are not
clipped or ignored. The C3 path retains its SDK timer implementation.

`un_diag_time_us()` now supplies all custom diagnostic/service timing and TLS
milestone timestamps. Host tests and ASan/UBSan diagnostic checks pass. The
host-only `+UNSSL` registration guard was aligned with its already excluded
SDK-dependent implementation; the physical ESP8266 command remains enabled.
The standard combined ESP image links at 881216 bytes, with 36288 bytes free
in its application slot. Application SHA-256:
`48feaf502d610d4bfda1311ff379c2143d9a4d6bc569ddd82cf8196234219a31`.

Archive: `build/clock-fix-20261117/validation.json`, source files, host/build
logs and application-only image. **Not yet installed or physically verified.**
The bench still has firmware fingerprint `431eb04d`; do not treat this host
regression as proof that its clock anomaly or Wi-Fi timeouts are fixed.

### Longer game observations, November 21/22, 2026

Two 18,000-frame sessions on installed `3a3d2c70` passed exact UART/game data,
with no new UART faults or in-game Wi-Fi disconnects. Minimum sampled active
byte heap was 11460/11268 bytes. Worker service gaps reached 27.322/29.498 ms;
work maxima reached 26.935/28.814 ms. These still include task/ISR interference.
Complete UART exchange maxima were much longer: 165.363/155.989 ms.

In the second run, all 21 exchanges above 100 ms were within the 12 seconds
preceding a recorded host Wi-Fi scan completion. This is post-hoc correlation;
control host scanning before attributing that cluster to ESP execution cost.
The normal p99 exchanges were 12.776/12.877 ms across the full runs, including
outliers. The scope covered the initial 14 seconds only. Evidence and the
original/corrected host-analysis results are in the `game-soak-qualification`
checkpoint described in HARDWARE_TEST.md.

Profiling follow-up: the SDK's optional CPU-cycle runtime counter is narrowed
to 32 bits by FreeRTOS; at 160 MHz it wraps after about 26.84 s, and the
scheduler drops a crossing interval. The Kconfig default instead selects the
1 MHz ESP timer, which wraps after about 4295 s. That avoids a counter wrap
in these five-minute tests, but task/ISR attribution still needs validation.
Trace/runtime stats remain disabled in the installed build. Do not enable the
CPU-cycle option for long-run attribution without wrap-safe accounting.

### Timed scan comparison

Run 11 reproduced the long latency clusters with two explicitly scheduled host
scans. All 38 UART exchanges over 100 ms fell in the preset request-through-
completion-plus-250-ms windows. Outside them, p99 was 12.66 ms and the maximum
56.55 ms. No in-game ESP Wi-Fi/UART faults occurred. Worker service gap/work
maxima were 32.415/30.122 ms; sampled active byte heap reached 10908 bytes.
These elapsed measurements do not isolate task execution from preemption.
See HARDWARE_TEST.md and the controlled-scan qualification evidence. Preserve
the distinction between host scanning delays and remaining ESP/AP/air effects
when selecting the next firmware experiment.

### Three-frame delay comparison

Run14 on unchanged3a3d2c70 passed18000 exchanges with fixed delay3. After the
first scheduled scan window, excluding the second scheduled window, the UART
maximum was29.59ms with no exchanges over33.333ms (13372 samples). Delay2's
matching interval had maximum56.55ms and6 over33.333ms (13388 samples). There
was an extra startup scan in run14, retained in full results and excluded from
the later comparison by an addendum saved before latency decoding. The full
maximum remained176.92ms. An extra input frame is a latency tradeoff, not a
fix for host scans or proof of lower ESP CPU cost. No defaults were changed.
See HARDWARE_TEST.md and the delay-comparison qualification record.

Host BSSID pinning could not be qualified: live Reapply was unsupported and
system D-Bus denied the original-profile reload preflight before mutation.
Both probes verified unchanged host configuration. No scan-free five-minute
baseline has been established; do not mislabel windows outside known scans
as guaranteed free of all radio/scanning delays.

### Direct UDP and route-health evidence

Runs 15/16 on unchanged `3a3d2c70` qualified actual direct game-input coverage,
not just authenticated probes. Run 15's deliberate 1500 ms direct-only loss
fell back to relay inputs and recovered; run 16 completed 18000 exact frames
with 93.54%/98.64% direct-only coverage toward/from ESP. All Room redundancy
is subtracted from those conservative lower bounds. No new in-game UART or
Wi-Fi faults; run 16 already had three startup disconnect events before its
initial snapshot. Sampled active byte heap minimum was 9648 bytes.

Run 16 retained a spontaneous 100.92 ms host-route expiry. Host-clock metadata
shows a 400.55 ms accepted-PONG gap while direct inputs and accepted direct
pacing replies continued; a pacing reply arrived only 96.79 ms before expiry.
Current `ud_receive()` refreshes `last_ok` only for PONG. This motivates a
bounded route-health improvement, not a blind timeout extension: a pacing
reply proves outbound direct reachability only if its fresh challenge and
every retry used direct transport. `up_next()` can send a direct reply to a
request received through Room, so source-authentication alone is insufficient.
Track token transport history; preserve 300 ms freshness, one-way-failure
fallback, replay checks and the original game/protocol features. No such
firmware change has been made yet. See direct-qualification/summary.txt.

The one-shot `mbedtls_md_hmac` per datagram is also a performance candidate to
profile for allocation/CPU cost. Current stage maxima include preemption and
cannot alone establish crypto cost. Do not tune task priority from them.


The direct pacing proof follow-up is implemented and physically qualified in
84ab482e (2026-11-22). Request transport history is sticky per nonce: any relay
send or validated endpoint change disqualifies it. Fresh direct responses still
need source/MAC/replay/live nonce/echo checks. up_begin preserves the nonce serial
across pacing restarts; delayed old replies and counter exhaustion are tested.
No periodic probe or wire-format change. Punch-only loss retained both routes;
full bidirectional direct loss still fell back and recovered. See
HARDWARE_TEST.md and build/direct-proof-20261122/CHANGE.txt.
Next: 18000-frame direct soak, asymmetric hardware loss, startup Wi-Fi events,
CPU/preemption attribution, and checking/synchronizing emulator portable sources.
CUEX SBI/CBI timer-flag and advancing-clock correctness remain project follow-ups.

2026-11-22 extension: 84ab482e passed18000 frames without host-route expiry and
both one-way direct-loss tests. Relay fallback and actual direct input recovery
passed independently of exact UART/game/sync checks. See HARDWARE_TEST.md and
the direct-proof-extended evidence. The portable emulator snapshot is aligned
and tested in an isolated checkout; RTOS/preemption timing is not thereby
calibrated. Preserve the timer-flag and advancing-clock follow-ups. Service
phase maxima still include preemption, so they do not establish exclusive HMAC
CPU cost. Startup Wi-Fi disconnects remain; no priority tuning from maxima.

## Paired MAC measurements, November 22, 2026

`tools/build_firmware.py --mac-bench` builds a development-only comparison into
`build/dist/mac-bench/`; the normal build explicitly disables it. The pinned
ESP8266 scheduler increments a counter on task switches only in this profile.
The first 4096 active-session MAC calls alternate reference/candidate order,
compare both tags and retain the reference result for the wire. Only pairs
without a task switch contribute timing totals. Interrupt time still counts;
neither priorities nor interrupt masking are changed by the comparison.

Optional diagnostic page7 is six little-endian uint32 values: `MAC1` magic,
attempts, uninterrupted pairs, reference total microseconds, candidate total
microseconds, and errors. Page4 remains the existing fault-injection page.
This `MAC1` variant is absent in ordinary builds; current ESP8266 builds use
the `STK1` layout above. Rig2824 and `--mac-profile` decode `MAC1`;
qualification requires at least1000 uninterrupted pairs and zero errors.

Measured build `db8b189e` ran two600-frame hardware games. Across5229 accepted
pairs the existing path averaged1003.034us and the heap-free path447.889us,
a55.35% reduction in this paired wall-time measure. All6651 attempted pairs
agreed;1422 interrupted pairs were excluded from timing. Native tests also
verify all14592 domain/body-length combinations and five RFC4231 vectors,
with zero candidate heap calls versus two allocations/frees per reference
call. The same SDK SHA-256 primitive and16-byte wire tag are retained.

These are not exclusive CPU timings or proof of lower game latency. The
candidate did not supply live tags in these runs. These comparison results
alone do not qualify the live path; separate worker-stack and ordinary-path
soak/fault tests are required. The benchmark added704 app bytes and24 static
DRAM bytes relative to the882272-byte reference build. Ordinary builds have
no linked benchmark/scheduler hook.
See `HARDWARE_TEST.md` for the interrupted installation and fresh verification.

The live-path follow-up `a5cbf74d` passed five hardware game trials (20400 frames,
including an18000-frame soak and three direct-loss cases). `STK1` measured at
least672 of2048 worker bytes untouched. This image adds160 application bytes
and no static DRAM/IRAM relative to84ab482e; no benchmark hook is linked.
Startup observations and limits are recorded in `HARDWARE_TEST.md` and
`build/heapless-mac-20261122/HARDWARE.txt`. The faster MAC is now used on wire;
this does not imply that the maximum observed game delay is eliminated.

### TLS allocation failure identified (2026-11-23)

Diagnostic build177e3004 captured mbedTLS magnitude0x4310 at internal state9
(CertificateVerify), with zero certificate-verification flags. The pinned
headers decode this as RSA_PRIVATE_FAILED plus MPI_ALLOC_FAILED. Fixed build
d685577e releases the verified peer chain before client signing. Six boots
all connected first attempt, with no retained TLS failures; normal Radio then
passed its real SSL/115200 startup. See the investigation above for exact
hashes, measurements, negative cases, deployment and restoration evidence.


### TCP latency follow-up (2026-11-23, qualified reset and Radio trials)

The second d685577e reset survey156 retained no RSA allocation failures, but
three of six first TCP attempts failed after about9.27seconds. Server capture
shows ACK-only replies acknowledging older sequence8044 against fresh SYN6509,
including reused source ports across resets. This is evidence of stale peer TCP
state, rather than a nine-second server response delay.

Candidate652d82e3 defaults every TCP PCB to NODELAY, holds one CPU sleep lock,
reapplies WIFI_PS_NONE at lifecycle/TLS-entry hooks, and randomizes automatic
source ports when allocated. The collision search remains unchanged. Actual
power state is reported by the additional +UNNET line on AT+UNSSL?.
The peer-chain memory fix remains enabled. No persistent provision changes.
See ../build/radio-tls-latency-20261123/FINDINGS.txt for captures and qualification.


Qualification completed: install161, six-reset survey162 and normal Radio163
all passed. Every survey attempt connected first time, actual modem sleep was
NONE, and policy calls reported zero failures. Median IP-to-ready improved
15821ms ->4003ms and TLS after TCP7166.5ms ->3351ms. All nine public ESP opens
in the server capture (including restoration boots) had distinct source ports,
a single SYN and a valid SYN+ACK; no TCP retransmissions were observed for it.
Server-local health checks are excluded from the audit. Normal163 independently
qualified the115200 PONG/Link/Buttons/Startup/settings/favorites exchange with
zero framing errors, and sampled video SYNC passed. All original AVR flash,
EEPROM, signature, fuses/lock and scope settings restored. Diagnostic restore162
hit a varying-address AVRDUDE verify error; complete independent raw reads
matched originals twice after boot before marking restoration verified. Initial
error logs and recovery evidence remain intact. No physical PD7/PWM claim.

Exact tested652d82e3 SHA2565cde3d48b9b455bf841f60802909710bd100506dfdeff01151a90b9fa23b36ed
is the promoted standard bundle. See build/dist/uzebox-pa7/HARDWARE-VALIDATION.json
and ../build/radio-tls-latency-20261123/results.json. Baseline7a9af5b9 slot0 is
retained; next unused run164. Bench uses explicit4us ISP for subsequent trials.

### Startup phase tracing (2026-11-23)

The standard2MiB profile adds bounded
Wi-Fi/DHCP event and TLS-step timings to `AT+UNSSL?`. Use
`--no-startup-trace --output build/dist/no-trace` for a separate comparison. Existing `+UNSSL`,
`+UNSSLERR` and `+UNNET` formats remain unchanged.

* `+UNTRACE:total,count`: events observed and retained (16-entry ring).
* `+UNWIFI:ms,event,detail`: boot-relative milliseconds; events 0=diagnostic
  initialization, 1=STA_START, 2=associated, 3=disconnected (SDK reason),
  4=GOT_IP, 5=DHCP state, 6=Wi-Fi initialization completed/policy applied.
* `+UNSSLSTEP:state,calls,total_us,max_us`: mbedTLS handshake state timings for
  the latest attempt, with at most 20 states. State 8 is ClientKeyExchange;
  state 9 is CertificateVerify in this pinned SDK.

The ring contains numbers only. TLS measurements bind to the automatic-link
SSL context so unrelated TLS work cannot contaminate an attempt. The early
Wi-Fi hook registers event tracking after SDK default handlers and applies the
awake policy before STA_START; initialization and event registration are
idempotent. DHCP observation does not change timers or address-conflict checks.
Run `python3 tools/check_diagnostics.py` for ring rollover, attempt reset,
context isolation and sanitizer checks.

The separate `--crypto-speed --output ...` experiment changes only the pinned
software exponentiation compiler optimization. Its O2 hardware trial was slower
and is rejected for distribution. Keep it disabled. Native arithmetic tests in
`tests/test_exp_optimization.py` are correctness checks, not speed evidence.
# Radio UART burst pacing comparison

`tools/build_firmware.py --radio-pacing --output PATH` builds a separately
packaged ESP8266 comparison image. The normal build disables this option.
The image retains relay, BL6, TCP_NODELAY and awake networking. It changes
no stored Wi-Fi, certificate, UART baud, or beacon inactivity settings.

Pacing arms after the existing explicit `Link 298295/PCM128` or
`Link 447443/PCM128`, followed by `Audio47`. It recognizes native47 A/X/Y
audio frames by their complete header and length; it preserves every byte,
including CRC, without decoding audio. Other tunnels pass through in order.
Each release window contains at most1200decoded samples, with a51923sample/s
budget measured from actual release time. Before the next window, it drains
the UART driver and physical transmitter and waits out the remaining period.
Late wakeups cannot accumulate catch-up credit.

The existing writer mutex maintains stream order. RX/TX bridge locks are
released during UART waits, so client reports can still be serviced. A
partially buffered Room frame prevents custom-mode takeover; a connection
epoch change clears its pending claim without replaying old-session bytes.
Storage is bounded to one257byte frame and small counters; no heap is used.

Portable tests cover all splits/depths/wrappers, timer wrap, late wakeup,
urgent controls, byte identity and failed I/O. The actual bridge tests also
cover arm/reset, partial callbacks, pending ownership and unlocked waits;
the enabled bridge is checked with ASan/UBSan. These are software results.
Hardware playback and Wi-Fi stability still require separate qualification.

# Reset-retained network failure records

Normal ESP8266 builds now save numeric network evidence in a double-buffered,
checksummed 208-byte RTC journal. This survives reset-pin and software resets;
switching off power clears it. The optional RTC runtime trace remains a separate
profile and keeps its original page format.

On each boot, the prior journal is frozen for `AT+UNDIAG?` pages 4, 8, 9 and 10
(magic `NFR1`). Private fault-injection builds retain their original page4
instead; runtime-trace builds retain their original RTC trace page format.
Radio48 already relays those pages through its debug channel.
Use `python3 custom-firmware/tools/read_radio_debug.py LOG --uid 273` to decode
the server's numeric firmware log, including both the reporting boot and the
boot that observed each event. Incomplete reports produce no decoded record.

The record contains the last established-link Wi-Fi disconnect (reason and
association history), the latest TCP/TLS read/write error or peer EOF, last
successful receive/transmit times, and the last TLS handshake failure's ESP,
TLS and certificate error flags. Receive/transmit activity is sampled into RTC
once per second, including periods of silence; fatal errors commit immediately.
Activity means a positive SDK read/write return, aggregated across sockets;
a successful write means accepted by the SDK, not necessarily acknowledged
over the air. Radio uses a single saved TLS connection during playback.
New join failures do not erase an earlier established-link loss. A newly
associated link can subsequently replace that Wi-Fi record. Fields carry boot
numbers and boot-relative milliseconds; events can belong to different boots.
The source build is shared; the first event in a changed source build starts
a fresh journal, while the frozen previous report still identifies the old one.
The decoder marks how many boots old each component is. An old join failure
must not be attributed to a later playback stall. Absence of a disconnect
record does not prove the RF link was healthy: a client reset before the
driver's beacon timeout can preempt its Wi-Fi-disconnect event.

Normal nonblocking WANT_READ/WANT_WRITE, EAGAIN/EWOULDBLOCK and EINTR are not
fatal errors. An absent last-receive timestamp can also mean no receive has
yet succeeded. A TLS error's system errno may be stale; interpret the actual
TLS return code with it. Observation leaves SDK return values and errno intact.
There are no packet contents, identifiers, hostnames, certificates or keys in
the journal, and no per-event flash writes, heap allocations or diagnostic UART
messages on the streaming path. A record can establish delivery stopped without
a reported transport error; it cannot by itself distinguish upstream silence
from a blocked internal worker.

Normal builds also retain teardown provenance in a separate112-byte RTC
journal (`NCL1`, frozen pages5 and6). These pages replace current-session
profiling only when a valid prior close request exists. Radio48 already
relays the same11 pages, so neither its ROM nor the wire protocol changes.
The total normal RTC footprint is340 bytes of the available512. Private
runtime, fault and network-trial profiles keep their prior RTC/page budgets
and do not retain this additional journal.

The open SDK boundaries `esp_tls_conn_delete`, `lwip_close` and
`lwip_shutdown` record the descriptor, teardown kind, direct return address,
and two outer return addresses obtained through the pinned SDK unwinder.
The TLS request is retained through its own nested shutdown/close calls for
one second on the same descriptor. Failed unwinds are reported as missing
addresses. Resolve addresses against the exact source build's ELF and linker
map, including function sections from the prebuilt AT core. Optimized tail
calls can omit frames; these addresses are not a complete causal history.

The record also snapshots the latest fatal I/O result and its timestamp,
TLS connection/handshake state (or shutdown direction), and last delivered
Wi-Fi association/disconnect event. A last-known associated event does not
prove the AP remained reachable until teardown. An older I/O failure is not
automatically the cause of a later close, and activity is aggregated across
sockets as in NFR1. Match boot, timestamp, TCP reset packet and AVR recovery
ordering before attributing a failure. Explicit AP shutdowns are external
outages and must be excluded from unexplained-close comparisons.

Caller unwinding runs only on teardown requests. The hooks preserve return
values and `errno`, add no polling, allocation or UART logging, and leave
Nagle, power management, retransmission limits, TLS settings and pacing
unchanged. `tools/check_close_hooks.py CHECKOUT` exercises the actual SDK
functions with and without weak callbacks under native, ASan and UBSan tests.

Failed nonzero libc `malloc` requests now record their caller and size as NFR1
I/O operation7. Its result word contains the caller's offset from0x40000000,
and the usual errno word contains the requested bytes instead. The decoder
exposes `allocation_caller` and `requested_bytes` and reports no system errno
for this event. Positive socket/TLS I/O does not erase the failure, so NCL1
can snapshot an AT receive-buffer or UART-handoff allocation failure just
before teardown. Zero-size requests and successful allocations add no journal
writes. The hook preserves `errno` and runs after the allocator returns.

The TLS backend retains its full transmit buffer after handshake completion
instead of shrinking and reallocating it on every application write. With the
current2048-byte output limit this reserves2344 bytes more than the idle cache
per established TLS connection, without increasing the block required for a
write. Handshake-time reclamation and final SSL/session cleanup remain dynamic.
Tests force all later allocations to fail while1000 established writes preserve
their counters/results without an allocation or free. This is a memory-policy
change; Radio playback and other firmware workloads require hardware validation.

TLS backend deletion also relinquishes the generic socket alias before
`mbedtls_net_free` closes it. The outer generic destructor then cannot close
a replacement socket that another task assigned the same descriptor. Tests
exercise actual SDK cleanup functions, modeled intervening descriptor reuse,
plain TCP, distinct descriptors, partial initialization and null cleanup.


### 2026-11-30 retained-TX hardware comparison

ESP35343df7 was installed and verified with the original Radio48, then the user
confirmed a full power cycle. The memory-only capture444 had eight underruns in
324 measured seconds. Its retained reports did not show another allocation
failure or explicit socket/TLS teardown; repeated AVR recovery resets followed
roughly3.5-second delivery gaps instead. This is bounded evidence, not proof
that every allocation path is safe.

A separate Radio-only server deployment corrected the native47 quality reserve
calculation to use the client's reported encoded capacity. Room was unchanged.
Capture445 then measured431 seconds with zero underruns, drops, UART faults,
FINs or RSTs, and a6.86-second median reserve. Bit depth remained adaptive and
was mostlyone bit; stablefour-bit delivery is not established. The user confirmed
the hotspot was beside the board and powered. RF signal reporting remains an
open question. The deployment's deliberate own-console reset is excluded.

The client PONG budget was also found to expire before captured TCP backoff
intervals. An isolated Radio48 variant now permits720 frames instead of180,
without blocking rendering/input/audio. Native and linked timing checks and
the current local emulator passed a six-second silent-link recovery and a
twelve-second dead-link reset. Physical installation and subsequent observation
are recorded separately in the radio-underrun-isolation evidence directory.

### STR1 transparent-stream measurements

The standard ESP8266 build now retains a separate18-word stream summary in two
checksum-protected RTC slots. Total standard RTC use is500/512 bytes. Runtime
trace, network-bench and fault-injection profiles keep their prior RTC layouts.
While fast transparent output is active, the existing timer samples once per
second without taking UART locks or allocating memory. It records minimum
free/largest blocks for8-bit and32-bit capable heaps, largest whole UART write,
maximum elapsed write call, UART/TLS byte counts, UART faults, sampled RX backlog,
minimum TX enqueue headroom and the latest RSSI/channel/reduced AP tag. The heap
walk uses the pinned allocator's own locks, tagged-list helpers and allocation
headers. Probe elapsed time includes preemption and is itself retained.

After a warm reset, a valid previous summary uses UNDIAG pages1..3. The remaining
NFR1, NCL1 and worker-stack pages stay intact; there are still11 pages and no new
bytes inserted into playback. A cold power cycle clears the summary. Values are
sampled extrema, not proof that every shorter transient was observed. TX enqueue
headroom reaching zero means backpressure and does not by itself mean dropped
bytes. The current malloc/TLS failure hooks and actual wire/TCP captures remain
necessary for attribution. `read_radio_debug.py` emits STR1 independently of NFR1.
