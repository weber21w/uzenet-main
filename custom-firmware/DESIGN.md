> **Current UART: v4.** See [PROTOCOL_V4.md](PROTOCOL_V4.md) for the sole installed game interface and ESP-managed prediction/replay. Earlier UART command descriptions below are historical; UDP/Room/authentication sections still describe the shared backend. Stock AT/TCP remains unchanged.

# Uzenet custom mode design

## Implemented milestone (2026-10-19)

PA7 has an open-drain entry ACK and AVR-owned readiness phase. A complete ACK-low/high observation precedes AVR READY-low. All custom replies are gated, including ENTERED, with baud-dependent batches and at most batch + 1 encoded bytes after PAUSE-high. See PROTOCOL.md for the formula, admission proof, reserve requirements, EXIT boundary and reset recovery. Host tests cover a physical-FIFO/shifter model, pause races, partial writes and ACK failures; hardware timing is not measured yet.

The follow-up direct-path milestone is implemented: TLS-only pair offers, authenticated simultaneous UDP probes, independent per-peer direct routes, and automatic relay fallback. Local actual input is immediately available to the game; relay upload acknowledgements only govern retention. Room still keeps an input recovery copy, so direct delivery reduces latency and relay fanout but is not server-independent play. Live host tests cover full/mixed/blocked paths, multi-local play, route failure/restoration and source-port changes. Internet router behavior, ESP latency and the game UART loop are not measured yet.

Pin-only PA7 entry and the authenticated Room UDP relay are implemented. The relay uses the saved certificate-authenticated TLS passthrough connection to negotiate a bounded match lease, then an ESP-owned UDP socket for actual inputs. Room's existing TCP game paths remain separate. Two to four seats and multi-local consoles are covered by live host socket tests. Inputs, retries and keys stay on the ESP; no game rollback or prediction is implemented. The UART API reports actual confirmed inputs and does not depend on relay versus a future direct route. See PROTOCOL.md for the authoritative implemented wire format; later topology/rollback sections below remain design proposals.

The first relay path requires PA7 entry from saved mutual-TLS passthrough before the legacy ROM probe. Pin entry while the AT core is in command mode remains usable for controls, but cannot CONFIG a relay match. TLS setup uses a bounded internal send queue at the AT UART boundary, leaving the original connection/settings owned by ESP-AT. Secret replies are consumed by the ESP, including when EXIT occurs midway through a ticket. A close acknowledgement fences the control parser before restoring complete raw transparency. A control failure halfway through a secret record may require module reset; the implementation does not guess where credentials end.

An established UDP lease can survive loss of its TLS control socket. Source-port changes require another authenticated UDP challenge before inputs are accepted. Loss of the UDP path for fifteen seconds ends the session; no silent prediction or automatic new match occurs. Hardware acceptance must still verify the closed AT core's passthrough callbacks, UART pacing and task/heap headroom.

## Compatibility contract

Default behavior remains that of the pinned ESP8266 ESP-AT release with the existing Uzenet module configuration. Retain all existing enabled AT command families, Wi-Fi and credential partitions, UART defaults, saved SSL passthrough and reconnect behavior. Existing TCP games need no migration. Do not replace or reinterpret their stream or Room messages.

A qualified PA7/GPIO0 pulse is the only entry into special Uzenet mode. AT+UN and its query/test forms are removed. CAPS and STATUS remain available as binary requests after entry. Ordinary AT parsing is suspended only after successful entry. Reset restores normal upstream boot behavior, including saved passthrough if configured. Special mode is not persisted.

Saved TLS passthrough is data mode: literal AT command strings remain server data. Pin entry requires no serial escape and leaves the AT core in its prior mode. Preserve UART_DEF=9600; any faster mode uses a temporary setting with an agreed drain/switch handshake, restoration on exit, and a reset recovery path.

The overlay adds no custom AT registration. It starts the GPIO timer and UART worker from the upstream initialization hooks, preserving stock registration. Binary ownership is implemented at the UART device-operation boundary, so pin entry preserves the AT core's previous command or passthrough state without injecting a fake AT command. Failed timer startup leaves custom mode unavailable.

Input ownership alone does not stop asynchronous `+IPD`, Wi-Fi or socket messages. The overlay gates stock UART reads/notifications and serializes stock/custom writes with mutexes. A 512-byte ring preserves stock output while custom mode is active; a full ring backpressures its producer until a framed PULL or EXIT drains it. No socket ownership transfer or second TLS stack is attempted. Pin entry refuses to steal pending UART bytes, and successful entry drains previous TX before its binary acknowledgment. Closed-core behavior under these gates still requires physical testing.

On exit, the bridge queues the binary reply, drains deferred stock output, and resumes the previous UART path. Current code changes no baud rate or socket settings. A future ROM chainload may retain the match through an explicit HANDOFF/RESUME exchange; this is not implemented yet. ESP reset abandons the live custom session. Abrupt AVR restart currently requires explicit reset recovery with GPIO0 released, rather than guessing at binary alignment or interpreting payload strings as AT.

## PROGRAM pin entry

The user confirmed on 2026-10-18 that this Uzebox connects AVR PA7 directly to ESP8266 PROGRAM/GPIO0. GPIO0 low during reset selects the ROM serial bootloader; pulling it low after normal boot does not itself enter that bootloader. A custom application can monitor it as an input. The UNTool implementation's manual GPIO0 prompts are a software limitation, not evidence that this board lacks AVR control. Other boards still require their own pin mapping.

Enabling the Uzenet extension reserves GPIO0 for pin entry. Leave the entire extension disabled on boards where GPIO0 has another purpose. There is no UART-only entry alternative in this build.

Implemented sequence, with timing still to validate on hardware:

1. Boot normally with GPIO0 released/high. Arm only after firmware initialization and a stable high period; do not treat startup levels as requests.
2. With RESET/EN untouched, the AVR pulls GPIO0 low for a bounded pulse (20..100 ms; target about 33 ms), then releases it. A valid pulse requests ENTER on release. It is not a toggle; repeated entry requests cannot accidentally exit a match.
3. The ESP quiesces stock forwarding and drains old UART output, then drives GPIO0 open-drain low for at least 40 ms (with a tick-rounding guard), and releases it back to input. The AVR stays released until it has seen both ACK edges. The entry sampler runs every approximately 5 ms only outside a session; active-session transitions are never entry requests.
4. The AVR now owns readiness: low is READY, released/high is PAUSE. ENTERED waits for READY. Validate the framed reply and PA7-flow capability before requests. The baud-dependent tail limit is enforced by bounded direct FIFO admissions after a fresh pin sample, independently of the entry timer. Delayed worker scheduling can lengthen the ACK or delivery latency, not increase the tail bound.
5. Use framed EXIT to restore stock UART; issuing it commits to continuous unpaced stock reception after its ACK. A stuck/overlong low before entry is not a request. A low held through reset still invokes the ROM bootloader. PD3 remains reset, and PA7 must be released before using it. If ACK edges were missed or an AVR restart loses ownership, release and reset rather than interpreting readiness pulses as another handshake.

For this direct PA7 connection, use open-drain-style control: output low to assert, input with the AVR pull-up disabled to release. The ESP-side 3.3 V pull-up provides the high level; verify that pull-up is present on the module/board. Never drive PA7 push-pull high. GPIO0 is an ESP input except for the open-drain ACK. This build requires PA7 wiring for custom mode.

The current shared kernel initializes DDRA=0x0c and PORTA=0xfb, so PA7 starts as an input with its AVR pull-up enabled. A future board-aware startup change should clear PORTA7 early, and the entry helper must clear it before use. This is a concrete integration requirement; the kernel has not been changed by this prototype. Change only bit 7: PORTA also carries controller and SPI RAM signals.

Candidate bit operations (not yet installed in the game):

```c
/* Release: input first, then disable any AVR pull-up. */
DDRA &= (uint8_t)~_BV(PA7);
PORTA &= (uint8_t)~_BV(PA7);

/* Assert: preload low before enabling output. */
PORTA &= (uint8_t)~_BV(PA7);
DDRA |= _BV(PA7);
/* Keep low for two existing video ticks, approximately 33 ms at 60 Hz. */
/* Release, observe ESP ACK low then high, assert READY, await UN_ENTERED. */
```

Use constant bit operations that compile to atomic CBI/SBI instructions rather than a whole-port read/modify/write competing with scanout. Do not disable interrupts to time the pulse. Qualification and acknowledgment are still required, so a pulse sent before the ESP is ready can time out and be retried after GPIO0 has been released/high. Pulse retries never hold GPIO0 low across an intentional reset.

This path removes the need for a guarded +++/AT entry helper on this board. It does not reduce per-frame network latency or remove framing, input history or rollback. Firmware qualification and the atomic AVR helper are implemented and tested without hardware; neither the PA7 pulse nor the resulting ESP transition has been physically exercised yet. The helper is not installed in the SFA2 ROM startup/menu yet.

Sources: [Espressif boot-mode selection](https://docs.espressif.com/projects/esptool/en/latest/esp8266/advanced-topics/boot-mode-selection.html), [ESP8266 RTOS GPIO API](https://docs.espressif.com/projects/esp8266-rtos-sdk/en/latest/api-reference/peripherals/gpio.html).

## Transport and simulation are independent choices

The ESP now owns simulation pacing, independently of lockstep versus rollback. UART v3 TICK requests permission for the next simulation step, and moving that request forward by one acknowledges the prior RUN-granted step. A spare response-mask bit carries RUN with no added UART bytes. Reading inputs through READ/push does not acknowledge gameplay progress. The AVR keeps its display/audio/communications running during WAIT and repeats the same numbered request. RUN permission is separate from the game's actual-input or prediction-depth checks.

Authenticated peer progress probes measure frame advantage using our own progress midpoint over the round trip, avoiding synchronized clocks and an assumed game Hz. The ESP smooths the estimate, occasionally waits one measured local tick, and limits lead against every physical peer. Stale or absent progress holds new grants; network recovery and probes continue. A network-active stalled game can resume without forcing the slower AVR to simulate twice in one refresh. See PROTOCOL.md for exact tolerances, timeout and retry semantics. SFA2 has not yet integrated this client interface.

| Service | Delivery | Simulation policy |
| --- | --- | --- |
| Existing TCP/TLS game | Existing ordered stream, unchanged | Existing game policy; no rollback required |
| Custom ordered service | ESP presents confirmed complete frames in order | Wait for inputs; never predict |
| Custom timeline service | ESP delivers numbered inputs as available | Game may predict and roll back |

UDP can support the ordered service by retransmitting/reordering at the ESP; the game still needs no rollback. TCP can carry timeline inputs but a lost TCP segment holds up later inputs. TCP ordering is per connection, not a global ordering across several peers. The ESP must aggregate by frame and seat when a custom service promises complete frames. No transport change may silently change a game's simulation policy.

For a non-rollback game, a missing frame produces WAIT, never a repeated pad falsely marked confirmed. For SFA2, use a bounded prediction window; wait when the window is exhausted. Online cadence is based on simulation frame numbers, not rendered frames or game animation age. Rules, combat-data revision, seed, player ordering, tick rate and input-delay changes must agree at a match boundary. A connection restart never means blindly continuing the same session.

## Four players and multiple consoles

Player slots 0..3 are distinct from physical peers. An authenticated peer owns a disjoint nonempty seat mask; the Room server assigns ownership. A two-console match might use masks 0x03 and 0x0c, while four consoles use 0x01, 0x02, 0x04 and 0x08. Unowned slots can be agreed deterministic bots. Only authenticated ownership can submit an input for a seat; reject conflicting duplicate inputs rather than changing confirmed history.

Four consoles form six pairwise connections, with up to three remote destinations per ESP. A console submits its local pads once over UART; the ESP fans them out. One bound UDP socket can serve the peer routes and relay, with sessions and sender identity in authenticated datagrams. Direct/relay selection is per peer pair, so one difficult NAT does not force every pair through the server. Do not require a host console to relay other peers' traffic.

The ESP can use one immutable local history ring and separate per-peer acknowledgment/retry state. All peers must receive the same seat-to-frame inputs. A global confirmed frontier requires every participating device to acknowledge the relevant histories; local receipt alone is not global agreement. Final results and irreversible transitions need confirmed inputs. Mid-match joins, peer departure/bot replacement and seat reassignment happen only at a server-authorized epoch/barrier agreed by the remaining players. First version may abort on disconnect rather than implement migration. MegaBomber's existing TCP late-join and chainload behavior remains unchanged until separately ported.

## Internet transport

Keep mutual-TLS certificate login and Room coordination. Issue short-lived match capabilities and key material via authenticated control; bind identity, epoch, seat ownership, endpoints and expiration. UDP is separately authenticated using established library cryptography, with sequence replay protection and bounded parsing. UART CRC is not authentication. Never export certificate private keys to the AVR.

Implemented: CONFIG width bit 7 opts into newest-plus-three redundant actual inputs, using TLS profile 7. UDP input packets grow from 48 to at most 72 bytes with one HMAC over the complete batch; the unified UART TICK carries no extra history bytes. Direct peers and relayed destinations both merge the history. All room participants agree on profile 6 or 7; older experimental custom profiles are rejected. The existing 64-frame ring supplies history without extra static RAM. Selective bounded retransmission remains necessary for longer losses and the final sample. Carry explicit frame coverage for held inputs; silence is not confirmation. Exchange candidate endpoints, send simultaneous authenticated probes from the gameplay UDP socket, start through relay if available, and promote only verified routes. Keep per-pair relay fallback and optional TCP fallback. No endpoint should receive uncontrolled amplification; validate endpoints and cap rates. Transport-switch duplicates are harmless only when session/epoch/frame deduplication is correct. Configure small-packet latency deliberately and measure TLS buffering, Wi-Fi power saving and UART queuing, not just Internet RTT.

SFA2 needs only two input bytes per seat per tick. MegaBomber currently packs one byte and four fixed seats. Negotiate bytes per input and seat masks once. Internet framing/redundancy/authentication is ESP-owned and need not match the serial packet layout.

## SRAM and CPU boundaries

ESP owns network histories, peer routes, retransmissions, crypto, matchmaking and diagnostics. AVR owns its deterministic simulation and SPI snapshots. AVR/SPI also retain the short input history required for replay, avoiding a serial round trip per replayed tick. Audio playback, rendering, SPI asset buffers, UART producers and hardware clocks are never rolled back.

SFA2's initial AVR inventory is 145 bytes for Game and 304 bytes for the existing trace's state globals; it is not yet a complete serializer audit. Start with uncompressed fixed slots, perhaps 512 bytes and 16 slots (8 KiB), after reserving them in the SPI map. The current release has about 1,076 flash bytes free and 3,732 static SRAM bytes; the wire-codec size probe excludes most integration costs. No claim that the complete feature fits is justified yet.

Sample/replay/display scheduling must keep the physical input timeline intact when rendering misses a deadline. Recovery may skip complete rendered pictures while displaying the previous front buffer. Audio events need frame IDs and duplicate suppression; prefight timing must be deterministic rather than tied to local sample completion. Measure snapshots plus 1/2/4/6/8 worst-case logic ticks under active audio/scanout before choosing a prediction window.

## Serial flow control

PA7 readiness is implemented beneath all custom replies and input events. One 54-byte reply staging array remains paused in place; custom output bypasses the SDK TX ring. At entry the actual UART baud selects batch = clamp(ceil(baud / 10000), 1, 54), covering the nominal 1 ms worker interval at 8N1. The post-pause tail is at most batch + 1 encoded bytes: 2 at 9600 baud, 7 at 57600 and 13 at 115200. The cap matches the staging capacity. FLOW_INFO v2 reports this policy's session values. There is no policy setting, extra worker wakeup or per-admission division. UDP work continues while UART is paused.

There is one compact UART game interface: PLAY anchors the full frame counter and chooses polling or credit push; TICK submits one local sample, advances consumption and fetches one actual frame. The former INPUT/FETCH/RELEASE UART commands are removed, not maintained as a second API. Stock AT and TCP behavior outside custom mode remains intact. This is UART protocol version 3; incomplete backend builds do not advertise the game capability.

Both polled and pushed frames carry the same frame suffix, actual mask, local frontier, retained boundary and remote-only pad slots. Lockstep waits for all actuals; rollback predicts missing bits itself. Each new local sample is sequential, but its low eight bits stay explicit on UART for retries/resynchronization within the 64-frame window. ESP and Internet packets retain full frame numbers. No ancient retry may survive 256 frames or a mode/reset boundary.

Push is optional and bounded to 255 encoded bytes of credit. Exact encoding size is charged before scheduling a whole event, and incrementing grant IDs make retries idempotent. PA7 is an independent physical receive pause. One serializer prevents interleaving. The ESP proactively fetches the earliest missing actual input even with no UART credit, so recovery does not rely on repeated application polls. No uncredited continuous-push API is needed now. Unconsumed inputs remain retained; a CRC-lost event is recovered by TICK, not silently treated as actual.

Optional LINK statistics report direct/relay routing, measured RTT/deviation, frame frontiers, contiguous completion, pending/missing frames, retries and send errors. They are slow-path diagnostics, not mandatory AVR per-frame processing. Fresh input is parsed before network transmission; UART notifications wake the worker and the active timer is 1 ms. Maintenance retains a 5 ms minimum interval. Match setup temporarily disables Wi-Fi power saving and holds a balanced CPU sleep lock, restoring prior state on exit/failure.

The optional AVR helper layer has no static state and no whole-frame TX buffer. The size probe includes helpers, framing and a synthetic caller; it excludes UART driver/rings, handshake, retry state and gameplay history. SFA2 TICK is 9 request / 10 response bytes without escaping (safe upper bounds 15/17). At 9600 baud, 8N1 allows 960 bytes/s in each direction, so worst-case escaped traffic/status/push can exhaust the budget. Measure a paced 115200 link and real scanout service before selecting the game setting; firmware does not silently change persistent baud. Hardware 60 Hz delivery and heap/stack headroom remain unmeasured.

## Reliable queued out-of-band messages

Implemented: opaque 1..128-byte messages, independently queued outside gameplay history. Frame bit 6 reports complete unread messages without adding UART bytes. The AVR uploads at most 18 bytes per command, reads at most 14, and explicitly acknowledges consumption. Reads retain data; any-source selection remains pinned until acknowledged. No unsolicited text enters the UART stream. Stateless optional helpers reuse the existing 28-byte parser.

The ESP owns one outgoing message and one receive slot per remote console. Full queues backpressure the sender rather than overwriting accepted data. Delivery status distinguishes acceptance into the local outgoing slot from acknowledgement by all recipient ESPs; consumption by the remote game is separate. Private seat masks and four-player broadcasts are supported, including several seats on one console. The channel byte is an application tag, not another allocation or ordering queue.

Messages use 24-byte fragments, per-pair message IDs, cumulative acknowledgements, retries with 100-ms to 2-second backoff, and current verified direct routes or Room relay. Only complete messages become readable. At most one OOB packet per 20 ms is scheduled after gameplay/control work. Room forwards once with a separate rate budget; endpoints retain reliable data across route changes. Match loss/reset terminates queued delivery. No extra socket, task or timer is required; PA7 pause does not suspend networking.

Separate HMAC domains and replay/sequence spaces isolate OOB from input recovery and pacing. OOB is authenticated but unencrypted. Metadata, destination ownership, lengths and payloads are validated. Profiles 6/7 require matching firmware and Room instead of silently accepting older experimental peers. Normal AT/TCP commands are unchanged. Serverless LAN pairing and discovery remain future work; this message transport does not depend on a separate TCP service.

This reliable service supersedes the earlier best-effort OOB proposal in response to the chat requirement. For larger objects, an application can divide them into bounded messages without requiring a whole-object AVR buffer. Deterministic gameplay changes must still enter the agreed input timeline; OOB display/consumption must not be repeated by rollback. See PROTOCOL.md for the frozen experimental wire layout and HARDWARE_TEST.md for physical validation still required.
