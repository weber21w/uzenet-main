# Controlled networking trials

## Live RX ownership trace

`tools/build_firmware.py --checkout ISOLATED_CHECKOUT --rx-path-trace hold
--output PRIVATE_OUTPUT` keeps ordinary driver-buffer ownership and adds a
live RAM trace. A separately packaged `--rx-path-trace copy` copies station
frames with a non-NULL driver token and returns driver storage only after all
allocations succeed. It does not copy the heap-backed, NULL-token path. Neither
profile cycles settings or automatically restarts. Normal builds disable both.

This diagnostic traces incoming TCP source port18081 at driver ingress and TCP
input, marking buffers as out-of-order, accepted or read by the socket. It
tracks32buffer objects on both driver and heap-backed paths and saves the four
oldest at the longest observed hold, including after release. The snapshot can be taken at final release with
reference count0; it is not necessarily a list of buffers still held at query.

UNDIAG page0 remains ordinary. Pages1..10 become LIVE trace pages with RX P2
magic0x52585032 in page1; they must not be decoded as retained stream/failure
records or the previous RX P1 layout. Pages1..6 contain counters defined in
`un_rx_path.h`; pages7..10 hold
pointer, sequence, original payload bytes, age, owner flags and sampled refs.
For non-diagnostic TCP/UDP, the sequence word holds source/destination ports;
the flags' high byte holds IP protocol. Stage flags record history, not
simultaneous owners. The six additional counters report minimum free8 heap,
heap at longest hold, peak bound buffers, then bound buffers/heap/oldest age
at the first station-ingress gap. Heap values use the latest worker sample;
they are not synchronous measurements inside the allocator's free callback.
After the first page10 query, if no diagnostic payload has arrived, the trace
resets hold/heap/peak maxima and snapshots for the transfer window. Buffer
ownership, birth times and lifetime bind/release counts remain intact. This
keeps startup traffic from hiding later diagnostic holds. Query pages1..10
once before starting the transfer, then again before and after socket close.
Original lengths on trimmed/overlapping TCP segments are tagged lengths, not
unique delivered byte counts. Tracker overflow or untracked release invalidates
an exact ownership accounting claim. No payload or credentials are retained.

`tools/check_rx_path.py --checkout ISOLATED_CHECKOUT` checks frame parsing,
sequence wrap/gaps, owner tags, snapshots and actual generated SDK allocation
and release paths under ASan/UBSan. Only compare copy mode if non-NULL driver
tokens are actually observed. Keep rate, MSS, feature mask and network fixed.
Match captured missing sequences
to ingress gaps, driver hold maxima and owners. A gap already present at driver
ingress does not distinguish PC/AP/radio loss from the closed driver itself.

## Radio passthrough callback comparison

Radio already uses ESP-AT's transparent SSL connection. Outside custom mode,
the default UART callbacks wrap the upstream adapter with ownership locks and
boot/game checks. `tools/build_firmware.py --uart-direct --output PATH` builds a
separate comparison that calls the upstream UART adapter directly for ordinary
transparent traffic above 9600 baud. It does not replace TCP or TLS, change
framing, add pacing, or select a Radio protocol by inspecting payload bytes.

This comparison retains the idle worker/backend storage, existing TLS fixes,
network policy and stream/heap diagnostics. Custom PA7 entry is disabled for
the entire comparison, including command/status transitions; no game should
use this image. Command mode, 9600 boot observation and owned BL6 transfers
keep the original bridge. The package requires an explicit comparison flag
and a separate output directory. Normal builds reset this option to off.

`tools/check_uart_direct.py` exercises the actual callbacks with their locks
held, exact binary input/output, partial/zero writes, notifications, drain
results, ownership guards and a complete BL6 return, alongside the original
bridge regressions. It runs native, ASan and UBSan checks. These tests do not
measure physical throughput or establish that the bridge causes Radio stalls.

Compare separately built bridge/direct images with the same configuration,
ROM, station, server binaries, access point, fixed audio depth and duration.
Check linked static storage and record any differences; retain a rollback image.
Compare first ACK-progress stalls, received bytes, heap minima, underruns and
UART faults. A later stock-AT comparison must separately account for the custom
feature-policy bootstrap and provisioned partition layout.

## On-demand game-client RAM comparison

`tools/build_firmware.py --lazy-client --output PATH` retains the ordinary UART
callbacks, complete game and BL6 backends, TLS fixes and stream diagnostics. It
allocates `UrClient` only before PA7 entry. An unsuccessful allocation leaves
entry unacknowledged and consumes no stock bytes. The current ESP8266 structure
is 7,352 bytes; the linked report records the actual RAM saving after the pointer
and retained failure record are included.

Exit does not immediately free the client: a partial ticket and the authenticated
control CLOSE acknowledgement may still need it. The worker releases it only
after custom ownership, UDP, ticket filtering, partial control input, pending
injection and cancellation are all retired. Release erases the allocation; the
four-byte last-failure record survives re-entry and its existing explicit clear.
Allocation and release run under the RX/TX ownership locks, outside interrupts.

`tools/check_lazy_client.py` tests the real adapter's failure, close-fence and
re-entry paths, alongside the complete relay/BL6 regressions, with native,
ASan and UBSan builds. The option defaults off and needs a separate explicit
package. Physical playback and game qualification remain required.

The 2026-11-30 hardware comparison did not qualify this option. At fixed 3-bit,
47,203 Hz audio, the candidate had 11 underruns and a 26.9-second longest delivery
gap in 265 measured seconds; the preceding control had 6 underruns and a
46.4-second gap. Both retained clean reported UART/drop/audio-bank counters.
The candidate delivered more samples in this sequential comparison, but did
not sustain playback and was rolled back without a 4-bit trial. The original
ESP image, Radio ROM/settings and normal Radio server were restored and verified;
fresh adaptive 1-bit playback resumed. The candidate's retained stream summary
sampled minimum free byte-addressable RAM of 7,804 bytes and a 6,072-byte largest
free block, so the stalls persisted despite the extra available memory.
Do not promote the option based on the RAM saving. The evidence under
`build/radio-lazy-client-20261130` also distinguishes a 21-second TCP ACK-progress
stall from a later Room application-queue pause with fresh client feedback and
an empty TCP send queue. Neither observation alone locates the underlying fault;
future diagnostics must include Room flow control and batching state.

## Automatic network setting trials

`tools/build_firmware.py --runtime-trace --network-bench sequence --output PATH`
builds a development-only image. It must not replace the standard distribution.
Normal builds compile out the controller and SDK instrumentation.

Keep the AVR ROM, server binaries, station, probes and access point fixed.
The sequence compares these profiles, in order:

| Profile | Change from monitored baseline |
| --- | --- |
| 0 | Monitor group traffic; drop nothing |
| 1 | Drop named mDNS, SSDP, LLMNR and NetBIOS discovery |
| 2 | Drop supported IPv4 broadcast/multicast and IPv6 multicast UDP |
| 3 | Copy station driver RX buffers; release driver ownership before IP queueing |
| 4 | Bound fast transparent UART writes to 256 bytes and yield one RTOS tick |
| 5 | Enable Wi-Fi QoS |
| 6 | Enable QoS plus RX A-MPDU, BA window 4, maximum single packet 1600 bytes |
| 7 | Select B/G protocol instead of B/G/N |
| 8 | Select HT20 bandwidth |
| 9 | Increase beacon inactivity threshold from six to fifteen seconds |

A-MPDU requires QoS, so compare profile 6 to 5 as well as 0. HT20 can
already be active; consult the applied configuration before claiming a change.
Longer beacon tolerance does not by itself prove improved audio delivery.
A quiet hotspot cannot establish whether broadcast filtering helps a busy LAN.
Repeat promising comparisons and compare steady playback intervals separately
from the deliberate restart/reconnect transitions.

`--network-bench baseline --network-bench-iram` creates a separate baseline
image that places `tcp_output`, `tcp_send_empty_ack` and `tcp_enqueue_flags`
in IRAM. Verify linked addresses in the ELF, not just the configuration flag.
This is selective placement, not the SDK's larger full LWIP IRAM option.

`--network-bench baseline --network-bench-sack` separately enables outgoing
TCP SACK. The pinned baseline disables it. The host packet test exercises the
actual lwIP handshake, out-of-order acknowledgments and gap recovery with both
SACK-capable and legacy peers; it does not establish hardware performance.

Adding `--network-bench-sack-ht` runs this follow-up sequence, with SACK enabled
throughout: 0 (original RX pool), 8 (RX packet pool reduced from seven to four),
7 (four RX packets plus QoS and B/G), 5 (four RX packets plus QoS and B/G/N),
6 (the preceding settings plus RX A-MPDU, BA window four). These profile numbers
have these meanings only in this explicitly selected follow-up image. Hardware
RX buffers and the continuous-RX limit remain sixteen. The sequence then holds
the original baseline settings with SACK enabled. This separates the receiver
memory budget, QoS, N protocol and aggregation dependencies; consult the
reported applied protocol. An AP need not negotiate N just because it is allowed.
In this image only, diagnostic page 7 word 3 adds AP RSSI in bits 8–15 (signed),
channel in bits 16–23 and an AP-information-valid flag in bit 31; bit 0 retains
its existing MAC-policy meaning. The AP query runs at startup.

Each trial ends after 300 seconds armed in the current boot, 420 seconds
cumulative armed wall time, or eight boot attempts. The boot limit is also checked before driver initialization, so an initialization crash cannot trap the sequence in one profile. The seconds setting can
be changed explicitly. Positive UART output through the known non-9600 stock write path arms a trial. This can include fast AT replies before audio starts.
The active-time counter means time since arming within each boot; it does
not assert continuous audio delivery. Before first UART traffic, the timer
waits so the OTA helper can finish restoring the AVR. If initial playback
never starts, inspect and stop the experiment explicitly; there is no
pre-traffic wall-time cutoff. The first trial can also overlap the final ISP verification if fast UART output began before that verification. Use captured playback intervals, excluding ISP and reconnect gaps, for duration-dependent comparisons; do not treat armed time as continuous playback. Each completed trial is checkpointed and the
ESP restarts into the next profile. After the sequence, baseline settings
remain active without further automatic restarts. A power-on reset starts
the sequence again. Restore normal firmware after testing.

Settings use WIFI_STORAGE_RAM. No trial writes credentials, certificates,
protocol or bandwidth preferences to NVS. QoS/aggregation settings are
selected before Wi-Fi initialization. Other setters run from the worker
after station start, never inside the Wi-Fi event callback.

Two checksummed RTC journal records and one completed-result record consume
276 bytes. Existing diagnostic RTC storage consumes 228, for a total of
504 of 512 bytes. Results survive warm resets, not power loss. The build ID
is part of the magic so another firmware cannot mistake these records for
its own. Zero sequence marks an incomplete write; the other journal remains
available. Do not add more RTC state without checking the linked map.

For this experimental build only, existing UNDIAG pages 2, 3, 5 and 6 carry
six little-endian 32-bit words each. The last completed result is returned
if available, otherwise the current trial. Page 5 starts with magic NB01
(0x4e423031). Interpret all four pages from the same startup together.

| Page | Words |
| --- | --- |
| 2 | RX bytes, UART calls, UART bytes, total UART call ms, boots, applied settings |
| 3 | disconnects, connects, sequence, flags, profile, build ID |
| 5 | magic, profile, wall ms, active ms, RX packets, peak outstanding driver pbufs |
| 6 | max driver hold ms, allocation failures, copy failures, max UART call ms, minimum heap, filtered packets |

Applied settings: protocol in bits 0–7; bandwidth in 8–15; QoS at 16;
A-MPDU at 17. Flags: completed 1, SDK configuration error 2,
insufficient active duration 4, armed current boot 8, ever armed 16, early driver-init boot exhaustion 32;
last Wi-Fi disconnect reason occupies the upper 16 bits. Metrics use
millisecond RTOS resolution, so a zero maximum can mean less than one tick.

The host checker compiles the actual controller and extracts the actual
patched SDK common receive/free callbacks. It uses AddressSanitizer and
UndefinedBehaviorSanitizer to check RTC recovery, profile transitions,
volatile settings, STA/AP paths, driver/heap ownership and allocation
failures. Run it against the overlay checkout with:

    python3 tools/check_network_bench.py --checkout PATH

Physical evidence must also include AVR buffer/underrun reports, UART CRC
and fault counters, server TCP progress/retransmissions, and configuration
identity. Group-drop counters alone cannot establish improved playback.
