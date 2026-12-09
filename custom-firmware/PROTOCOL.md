> **Current UART: v4.** See [PROTOCOL_V4.md](PROTOCOL_V4.md) for the sole installed game interface and ESP-managed prediction/replay. Earlier UART command descriptions below are historical; UDP/Room/authentication sections still describe the shared backend. Stock AT/TCP remains unchanged.

# Uzenet serial protocol draft

This is an experimental UART protocol entered through the Uzebox PA7 / ESP GPIO0 pin. No AT+UN command/query is registered. Control framing, authenticated direct UDP, and automatic per-pair relay fallback are implemented. Opt-in TLS commands obtain match/pair keys from Room; existing Room/TCP game protocols are unchanged. Room retains recovery copies of inputs. Offline LAN and game rollback are future work.

## Entry and framing

Pulse PA7 after normal ESP boot: release high for at least 100 ms, pull low for approximately 33 ms (accepted range 20..100 ms), then release. After draining old UART output, the ESP acknowledges by pulling GPIO0 low, open drain, for at least 40 ms. The AVR must observe ACK low and then high while remaining released. Only after that rising edge may it pull PA7 low to indicate READY. The ESP then transmits framed UN_ENTERED. Released/high means PAUSE and also holds back ENTERED. A busy request has no ACK; a missed/ambiguous handshake requires a timeout with PA7 released, then module reset if ownership is uncertain. After successful entry, pin pulses only change readiness and cannot request another entry. The proposed four-byte `@UN!` marker is not implemented.

Enabling UN_ENABLE reserves PROGRAM/GPIO0 for entry and readiness; there is no UART command alternative. The byte sequence before entry remains stock UART output. The host must validate the complete entry frame, including signature/version/CRC and capability 0x20, before sending binary requests. Pin entry drains/quiesces old output first and refuses pending stock input. CAPS, STATUS and FLOW_INFO are available after entry. See DESIGN.md for electrical and reset requirements. This handshake supersedes the earlier input-only prototype; those prototype clients must be updated. Stock AT/TCP clients are unchanged.

### PA7 readiness contract (capability 0x20)

- After handshake, AVR output-low = READY; AVR input with its pull-up disabled = PAUSE. The ESP remains an input. Neither side drives high; use the board/module 3.3 V pull-up.
- At entry the ESP reads its actual UART baud once and sets **batch = clamp(ceil(baud / 10000), 1, 54)**. This covers the existing nominal 1 ms worker interval at 8N1, capped at the complete reply staging capacity. No setting, negotiation or additional wakeup is needed. Invalid/failed baud reads refuse entry without ACK or taking UART ownership. A later entry samples the baud again; the firmware never changes the baud.
- After GPIO0 is electrically high, **at most batch + 1 additional encoded UART bytes may arrive while it stays high**, including a byte already in the ESP shift register and the race where PAUSE follows the last READY sample. Count framing, escapes and CRC too, not just payload. This limit applies from the initial ENTERED reply, before FLOW_INFO can be queried.
- Reserve batch + 1 free receive slots when pausing, plus capacity for bytes already received into the AVR hardware FIFO or pending ISR. Continue servicing UART after PAUSE. A small hardware FIFO alone cannot absorb the tail. No maximum tail completion time is promised; scheduling or CTS can delay it. Retain the reserve until resuming or resetting.
- The ESP admits at most batch bytes directly into an empty hardware TX FIFO after a fresh READY sample. The shifter may hold one more byte. Custom bytes never enter the stock 2048-byte TX software queue. One worker serializes replies; later requests cannot overwrite a pending response. Zero/partial FIFO writes resume at the correct byte; errors fail closed.
- Network polling continues during PAUSE. It controls delivery to the AVR, not UDP reception/retries or membership timeouts. Optional credit-bounded input push obeys the same PA7 limit. Reliable OOB messages accumulate in bounded ESP queues and are returned only on explicit reads.
- Suspend the AVR response/inter-byte timeout during an intentional receive pause, preserving partial frame/escape state. Send each outbound request promptly; ESP request assembly has a 250 ms idle timeout. Keep one request outstanding; PA7 does not provide AVR-to-ESP flow control.
- EXIT explicitly commits to unpaced stock reception. Its ACK obeys PA7 first; the bridge waits for its FIFO to empty and READY before restoring deferred/raw stock output. The tail guarantee ends at that handback. Keep receiving continuously after requesting EXIT. Release PA7 afterward and before any PD3 reset. Reset/boot output is outside this contract.

| UART baud | Maximum batch | Maximum post-PAUSE bytes |
| ---: | ---: | ---: |
| 9,600 | 1 | 2 |
| 19,200 | 2 | 3 |
| 38,400 | 4 | 5 |
| 57,600 | 6 | 7 |
| 115,200 | 12 | 13 |
| 230,400 | 24 | 25 |
| 460,800 | 47 | 48 |
| 921,600 | 54 | 55 |

The standard baud settings above remain in those bands with the pinned ESP8266 UART divisor rounding. For custom rates near a 10,000-baud boundary, use the actual ESP rate or an upper bound when sizing the initial receive reserve. `UN_PA7_RX_TAIL_RESERVE(baud)` in `include/un_flow.h` is a constant expression usable by AVR clients without runtime arithmetic. FLOW_INFO v2 reports the same session bound. The earlier fixed-17 prototype is superseded, not a selectable mode. The nominal 1 ms service interval is not a throughput or scheduling-latency guarantee; a delayed worker reduces delivery speed without enlarging the pause bound.

Readiness is sampled immediately before each admission, independently of the 5 ms entry-pulse timer. After releasing ACK, the ESP waits two RTOS ticks before interpreting low as READY, allowing the pull-up to settle; the AVR may assert READY as soon as it has observed ACK high. Console/log output must use another UART; initialization refuses a configured console/AT UART collision. Hardware scope validation is still required for electrical transitions, FIFO/shifter assumptions and closed-core UART ownership.

Wire: `7e [TYPE PAYLOAD CRC8, escaped] 7e`. Escape 7e and 7d as `7d` followed by byte XOR 20. CRC-8/SMBUS: polynomial 07, initial 00, no reflection, final XOR 00, over TYPE and PAYLOAD. CRC is escaped too. Maximum payload 24 bytes; type+payload+CRC is at most 26; worst encoded frame 54 bytes. An empty frame is ignored. Bad escapes, short/oversized bodies and bad CRC are discarded until the next delimiter. Reset the parser on serial overrun, session exit or inter-byte timeout; application logic must request missing data or abort, not treat a discarded packet as an unchanged input.

The receiver uses 28 bytes including its 26-byte buffer. `un_receive` returns the valid type+payload length; consume it before the next byte. Sender `un_put` must accept each encoded byte; hardware queueing/backpressure is not supplied by this codec. CRC detects accidental UART corruption and is not Internet authentication. Application frame numbers and idempotent request IDs remain necessary.

## Implemented control messages

All multibyte fields little-endian. Response opcodes are request opcode OR 80, except ERROR=7f and unsolicited ENTERED=80 / FRAME=b0. Protocol version is 3, with automatic simulation pacing. Older experimental custom interfaces are not selectable compatibility modes. This remains an experimental ABI pending hardware validation. Stock AT/TCP is unchanged.

| Type | Purpose |
| --- | --- |
| 01 CAPS | Empty request; reply: version8, capability_mask8, max_payload8, reserved_player_limit8=4 |
| 02 STATUS | Empty request; reply: active8, entry_source8, deferred_bytes16 |
| 03 EXIT | Release custom mode with ordered acknowledgment/drain |
| 04 FLOW_INFO | Empty request; reply: flow_version8=2, max_tail_bytes8=batch+1, batch_bytes8, min_ack_low_ms8=40 |
| 11 PULL | Request: encoded-byte budget8 (6..255); reply: up to 24 deferred stock UART bytes, in original order |
| 7f ERROR | Reply: offending_type8, reason8=1 for unsupported type/length/argument |
| 80 ENTERED | Unsolicited reply: ASCII U,N, version8=3, source8, capability_mask8, generation16 |

Entry source is always 2 for the GPIO pulse; source value 1 is retired. Generation increments only on a new session; active-session PA7 transitions do not change it or emit another ENTERED. It is a local serial generation, not an authenticated network epoch. Capability bits: 1=control, 2=legacy-output PULL, 4=GPIO entry, 8=authenticated Room UDP relay, 16=authenticated direct UDP with relay recovery, 32=PA7 handshake and bounded readiness, 64=the unified compact gameplay interface including credit push and link statistics, 128=reliable queued OOB messages. No rollback capability is advertised.

EXIT has an empty request/reply. Its acknowledgment is queued first, then any deferred stock bytes, then the previous raw UART path resumes. The client must stop custom transmission at EXIT. Only one request should be outstanding at a time in this initial control protocol. PULL removes bytes already returned from the deferred ring; UART corruption is therefore a session error for this experimental legacy-read path, not a reason to blindly repeat PULL expecting the same bytes. Reliable request IDs/acknowledgments are still needed before using it for game-critical data.

The session parser discards an incomplete request after 250 ms without a new byte when no outgoing reply is pending. Unknown input never reaches the stock AT parser while custom mode is active. UART write errors, receive overflow and ACK-release failure latch a fault and stop custom output; recover by resetting the module with PA7 released. Control framing is not a replacement for network authentication.

## Reliable queued OOB messages (capability 0x80)

OOB is a separate message channel on the existing authenticated UDP socket. It requires a ready match but not PLAY, has no frame number or rollback history, and never grants simulation progress. No text is injected into the game stream. FRAME/TICK/READ bit 6 is the only notification; the AVR can instead poll OOB_READ/STATUS at any time. All commands obey normal PA7 readiness and one-outstanding-request rules. Numeric opcodes below are hexadecimal; sizes are decimal.

| Type | Request payload | Reply payload |
| --- | --- | --- |
| 25 OOB_WRITE | upload_id16, destination_seats8, channel8, total8, offset8, data[1..18] | a5: attempted_id16, busy8, current_uploaded8, current_pending_peers8 |
| 26 OOB_READ | source_peer8 (0..3, or 4=any), offset8, max_data8 (1..14) | a6: source_peer8, message_id32, source_seats8, destination_seats8, channel8, total8, offset8, data[1..14]; or single byte 4 when empty |
| 27 OOB_ACK | source_peer8, message_id32 | a7: same five bytes |
| 28 OOB_STATUS | empty | a8: upload_id16, state8, uploaded8, total8, pending_peers8, max_message8=128, max_write8=18, max_read8=14, unread_peers8 |

Messages contain 1..128 opaque bytes. Channels are opaque application tags; they do not create separate queues or ordering domains. An outgoing destination mask must be nonzero and contain only remote assigned seats. Broadcast is `all_seats & ~local_seats`. A console hosting multiple selected seats receives one copy with the selected local-seat subset preserved; the source identifies the sending console and its assigned seats. Application data can identify a particular local typist when necessary. Peer masks in status use physical console indices, not seat indices.

Upload IDs start at 1 and increment for each new message, without wrap. Begin at offset zero, then upload contiguous chunks. Identical retries of already uploaded chunks are accepted without duplication; changed content/metadata, gaps, overlaps extending beyond the accepted data, or skipped IDs are rejected. Nothing transmits before the whole message is uploaded. There is one outgoing slot. Another message gets busy=1 while upload or delivery is pending, or while target membership is still unknown; busy does not consume its ID or bytes. On busy, progress fields describe the current upload. STATUS state is 0 empty, 1 uploading, 2 awaiting recipient ESP acknowledgements, or 3 delivered to all selected ESP queues. Delivered does not mean the remote AVR displayed or consumed it. An interrupted partial upload must be completed or the session reset.

Each remote console has one receive slot. Partial messages do not set the pending flag. OOB_READ returns complete messages and never removes bytes. Any-source reads require offset zero and pin the selected message until ACK, so a new arrival cannot change a retried selection; consumption rotates the search among senders. Continue reading that source with offsets. The reply length determines the returned data count. OOB_ACK releases the entire complete message; repeat ACK for the most recently consumed ID is harmless, including after the next message starts arriving. Do not ACK until the game has used or stored the message. Network message IDs are per directed console pair and are distinct from the AVR's upload ID.

When a receiver is occupied, a later message remains in the sender's outgoing slot. Its other recipients can still receive their copies. The sender backpressures further uploads instead of overwriting either queue. Accepted data remains available while the match is live; session reset, lease expiry or match failure terminates delivery. Requests/retries must never carry over into a new session. Messages are authenticated, not encrypted. Very large application objects can be split into multiple bounded messages with an application object ID/offset; this service does not allocate arbitrary-sized objects.

The ESP uses 24-byte network fragments and cumulative acknowledgements. One OOB datagram at most every 20 ms across all destinations is admitted after gameplay/control scheduling. Retries back off from 100 ms to 2 seconds per destination; progress resets the backoff. One peer's unread queue does not prevent acknowledgements or other peers' copies, though it holds the single outgoing slot until all recipients accept the message. PA7 pause never stops UDP processing. Chat still shares radio/UART capacity and is deliberately low priority; this is not a latency guarantee.

Network types: client-to-Room 0b DATA / 0c ACK; Room-to-client 8a DATA / 8b ACK; direct 45 DATA / 46 ACK. They use the existing UNR2 envelope. DATA is 72 bytes, ACK 48. Header frame32 becomes a nonzero per-pair message ID. Byte 23 contains width plus c0 for DATA, plain width for ACK. The eight payload metadata bytes are `channel, total, offset_or_received_count, data_count, destination_seats, 0, 0, 0`; DATA appends 24 bytes, zero padded beyond data_count. ACK has data_count zero. Direct header seat mask identifies the sender; relay upload mask selects one physical recipient; Room substitutes authenticated source peer/seat ownership on forwarding.

OOB has independent send sequences and replay windows on every direct/server link. HMAC domains are 6 client-to-Room, 7 Room-to-client, and 8+sender for direct peers. Input/pacing replay state cannot be advanced by OOB traffic. Room forwards once to a bound match participant, with a separate per-sender 20-ms limiter, without retaining message data or consuming gameplay tokens. Endpoints retain/retry across direct/relay changes. Profiles 6/7 require this implementation on all peers and Room; older profiles 4/5 are not silently matched with it. No extra socket, hole punching, TCP stream, task or timer is added. Offline LAN discovery/pairing remains unimplemented.

Use `client/un_oob_client.h` for optional stateless AVR helpers. The UART maximum remains 24 payload / 54 encoded bytes and the parser remains 28 bytes. The game chooses when to read, how many bytes to accept, and when to display them. Keyboard handling and an SFA2 chat UI are separate game integration work.

## Unified gameplay interface (capability 0x40)

CONFIG requires PA7 entry while ESP-AT is already in the provisioned mutual-TLS transparent connection to Room, before any stock ROM probe. Command-mode entry still offers controls/PULL/EXIT; CONFIG fails there. Provisioning remains responsible for Wi-Fi, the preferred server, its certificate validation, and the device certificate. The extension neither replaces the socket nor exposes its keys to the AVR.

All numbers below are little-endian. `8` and `32` suffixes denote bits. One request may be outstanding; a lost reply is retried with exactly the same request. There is one gameplay API for all games: TICK. Polling and optional push share the same actual-input record. No earlier INPUT/FETCH/RELEASE UART handlers remain.

| Type | Request payload | Reply payload |
| --- | --- | --- |
| 20 CONFIG | game_id[8 bytes], compatibility32, room_code32, local_count8, total_count8, input_width8 | a0: accepted8=0 |
| 21 NET_STATUS | encoded reply grant8 >=34 | a1: state8, error8, local_mask8, all_mask8, width8, seed32, retained_before32 |
| 22 PLAY | push8 (0 or 1), consumed_before32 | a2: same five bytes, window8=64 |
| 14 TICK | sample_frame8, consumed_before8, requested_frame8, local pad bytes | 94: common frame record below |
| 15 READ | requested_frame8 | 95: common frame record, RUN clear; read-ahead/recovery only |
| 23 CREDIT | grant_id8, encoded_bytes8 | a3: grant_id8, remaining_credit8 |
| 24 LINK | peer8 (0..3, or 4 for Room), encoded reply grant8 >=54 | a4: 24-byte diagnostics below |
| b0 FRAME | ESP event; only with push enabled and sufficient credit | common frame record below |

CONFIG is 19 bytes. Local seats are 1..4; total seats 2..4; widths are 1 or 2 opaque bytes per seat. Width bit 7 (`UR_REDUNDANT`) requests four-sample UDP redundancy (`0x82` for SFA2). Without it, packets contain one sample. The AVR API and UART data are identical either way. All participants use the same width/flag; the ESP negotiates the matching Room profile. Increasing the width alone cannot enable larger records. Larger opaque messages use the separate OOB commands below.

Room code zero requests automatic matching; other codes group matching requests but are not passwords. Game ID, deterministic rules compatibility, room, total seats and width/flag must match. Room assigns contiguous seat bits from zero, potentially multiple seats per physical console. All peers receive the same seed and start only after every console binds UDP. No late joins or membership changes.

States: 0 idle, 1 awaiting TLS ticket, 2 UDP binding/rebinding, 3 waiting for peers, 4 ready, 5 failed. Ticket errors 1..4 mean unauthorized, malformed/server failure, device already leased, and capacity. Client errors: 6 invalid ticket, 7 conflicting actual input, 8 match ended, 9 sequence exhausted, 10 ticket timeout, 11 UDP timeout/lease expiry, 12 control lost during setup, 13 socket failure, 14 no pacing-capable partner within ten seconds of PLAY. UART ERROR reasons: 1 unsupported type/length/grant, 2 busy/wrong mode/not ready, 3 invalid frame/config/input/OOB request, 5 unable to establish the active-match power policy.

### Frame numbering, consumption and retries

Start with PLAY(0, 0) for polling, or PLAY(1, 0) for push. PLAY's full anchor must equal the current game-consumption position, initially zero. PLAY also establishes simulation progress. Repeating the same accepted PLAY is idempotent; a changed PLAY during the same match is rejected, so it cannot reset pacing or credits. Do not retain request retries across a match/reset boundary.

The ESP keeps full 32-bit frame numbers; UART sends their low eight bits. It expands each suffix only in the retained 64-frame window, rejecting out-of-window and skipped new local frames. New local samples are sequential from zero; a retained sample can be repeated only with identical bytes. Maintain one outstanding request and discard completed retry state. An ancient UART request delayed by a full 256-frame epoch cannot be distinguished by its suffix; retaining such requests is outside the contract. An unknown AVR reset/session loss requires explicit module reset, not guessed epochs. A session lasts at most one hour, without 32-bit wrap.

TICK submits one local sample, advances the consumption boundary, and requests permission to simulate `requested_frame`. That requested frame is either the same uncompleted step, or exactly one beyond the previous RUN-granted step. Asking for the next step acknowledges that the prior step was simulated. Local pad bytes are in ascending local-seat order and immutable on retry. The local sample frame may be between the requested simulation frame and eight frames ahead, supporting a bounded input-delay pipeline. It must also be sequential within retained history.

`consumed_before` still means every earlier input has been copied into game-owned history; it never establishes simulation progress or frees game rollback snapshots. The ESP rejects advancement across a missing actual input, beyond the supplied sample, or backwards. The requested simulation frame must be at/after the new consumption boundary and inside the retained window. All validation occurs before advancing consumption or simulation progress. READ and pushed FRAME records copy inputs without acknowledging or granting simulation steps. Rollback replays use game-owned history and must not move this monotonic simulation position backwards.

The ESP may retain consumed local inputs while awaiting Room's recovery-copy acknowledgement. Therefore the returned retained boundary may lag the consumption boundary. Samples must fit `[retained_before, retained_before+64)`; a full window backpressures the game rather than overwriting actual inputs. Retry the same sample after acknowledgements create room. A pending TICK response snapshots its retained boundary; use NET_STATUS if a full window needs refreshing without accepting another sample.

### Common frame record

94 TICK replies, 95 READ replies and b0 FRAME events have this identical layout:

`frame8, actual_mask_and_flags8, local_next8, retained_before8, remote pad bytes`

`local_next` is the next sequential local sample the ESP will accept. Bits 0..3 identify actual input seats, including locally submitted seats. Bit 7 is RUN, and is set only by a TICK reply when pacing permits that simulation step. Bit 6 (`UN_FRAME_OOB`) reports at least one complete unread OOB message; bits 4..5 are zero. READ and push always clear RUN. OOB availability does not count as a new actual input or trigger a push by itself. Only remote seats have pad slots, in ascending seat order, with the negotiated fixed width. Unknown slots contain zero bytes with their mask bits clear; they are not confirmed neutral inputs. In SFA2, this is still six payload bytes. Consume the parser's record before receiving another byte.

All games require RUN before advancing a new simulation step. Lockstep also requires `(flags & 0x0f) == all_mask`. Rollback also checks its own prediction/history budget and can then predict missing seats. RUN is timing permission, not an assertion that all inputs have arrived. The ESP never predicts, simulates or serializes game state. On WAIT, keep video/audio/UART/network servicing and retry the same frame and immutable sample on a later refresh. Stop generating new numbered input frames while waiting; never discard gameplay ticks to catch up. An issued RUN remains valid on retries even if later telemetry becomes stale. A polled TICK remains nine unescaped request bytes and ten unescaped reply bytes for SFA2, with safe encoded upper bounds of 15/17 including escapes and CRC. See `client/un_gamepad.h` for stateless helpers.

### Automatic simulation pacing

After PLAY the ESP sends authenticated progress probes approximately every 100 ms per physical peer. A probe carries our next simulation frame and a nonzero token; its reply carries the responder's current progress and echoes our token/frame. Compare the responder's frame against the midpoint of our own frame progress over the round trip. This avoids synchronized wall clocks and a fixed 60 Hz assumption. A Q8 moving average (1/8 weight), four initial measurements and a two-frame tolerance absorb normal quantization/jitter. Retransmitted requests update peer progress but do not contribute ambiguous round-trip estimates.

When the filtered lead exceeds two frames, with at least 250 ms since the last correction, WAIT lasts one estimated local tick. The period estimate starts at 17 ms and learns from acknowledged local progress; outlying gaps over 100 ms are excluded. The controller accounts for that correction immediately to avoid repeatedly reacting to an old estimate. This is a rate correction, not a promise of a particular end-to-end delay or frame rate.

Independently, new RUN grants stop at 24 frames ahead of any peer's reported progress, after progress becomes over one second stale, or until every remote seat is represented. Missing initial participants fail setup after ten seconds. A network-active but stalled game remains waiting until progress resumes; ordinary UDP lease timeouts still apply on connection loss. Probes/replies and input recovery continue during WAIT and PA7 pause. The four-player decision includes all physical peers, with multiple local seats sharing a progress counter. The 64-frame input history remains the final storage bound; upload acknowledgments can independently cause backpressure.

No AVR pacing parameter, extra UART byte, clock calculation or extra RTOS wakeup is introduced. READ is only needed when intentionally fetching inputs separately from the next simulation step. Frame pointers in LINK remain input-history diagnostics, not the pacing progress counter.

### Optional bounded push

PLAY push=1 allows updates after known remote masks change. Start credits at zero. The first grant ID is 1; each new grant increments it modulo 256. Repeating the current ID with its identical original byte count returns remaining credit without adding it again. A different amount for that ID, a skipped/old ID, or a sum above 255 is rejected. Even a zero-byte new grant advances its ID.

Credit counts the exact encoded event bytes, including escapes/delimiters/CRC. A complete event must fit before it is scheduled. Ordinary solicited replies use their own reserved receive space and do not debit push credit. PA7 independently pauses both replies and events; it does not stop networking or freeze credits already committed to a staged event. Reserve capacity for authorized push plus the outstanding reply, or use PA7 with the baud-dependent tail reserve. A grant is not a replacement for receive flow control.

One serializer prevents interleaving. Already staged events finish before a command reply; no new event starts while an incoming command is partially assembled. A TICK that has delivered a remote mask suppresses duplicate push of that mask. Updates are advisory delivery: if UART loses/corrupts an event, TICK can re-fetch the same retained frame. Never release data merely because the ESP sent it. Credits can run out without stopping UDP reception/recovery; the ESP requests the earliest incomplete frame up to its local input frontier even when UART is paused. Continuous uncredited push is not a separate supported interface.

### Link diagnostics and scheduling

LINK is an optional slow-path query; it is not required per tick. Its payload offsets are:

| Offset | Value |
| --- | --- |
| 0 | queried physical peer, or 4=Room |
| 1 | low bits: 0=unknown route, 1=direct, 2=relay; bit7=RTT sample available |
| 2 | smoothed RTT16 in milliseconds |
| 4 | smoothed absolute RTT deviation16 in milliseconds |
| 6 | saturating recovery retransmission count16 (whole client) |
| 8 | next local sample32 |
| 12 | highest actual frame seen + 1 for this peer/link32 |
| 16 | complete_before32: contiguous all-seat actual inputs from consumption boundary |
| 20 | pending local recovery uploads8 |
| 21 | incomplete frames8 between consumption and local frontier |
| 22 | saturating socket send failure count16 (whole client) |

Peer RTT comes from authenticated punch round trips; Room RTT comes from unambiguously acknowledged uploads. Retransmitted probes/samples are excluded. Estimates may be historical after route changes; a peer estimate is not relay end-to-end latency, and Room RTT is only this console's server leg. The frame frontier is a high-water mark, not a completeness assertion. These frontiers describe input availability, not simulation progress; use `complete_before`/incomplete counts for holes. Automatic pacing has its own acknowledged simulation positions. RTT starts invalid, not zero-latency. No hardware clock synchronization or delivery deadline is implied.

UART notifications wake the worker, which parses fresh input before scheduling network transmission. The active poll cadence is one RTOS tick (1 ms in the pinned profile), with at most one fresh upload per millisecond and maintenance spaced at least 5 ms. Direct copies/probes remain bounded. These are scheduler limits, not promised physical latency or guaranteed 60 Hz delivery. Loss, Wi-Fi contention and network jitter still require buffering/prediction.

CONFIG saves the current Wi-Fi power-save mode, disables it and holds a balanced SDK CPU-sleep lock during setup/play. EXIT restores the saved mode and releases the lock; match failure also attempts restoration. A failed restore leaves the lock held and is retried, with EXIT returning busy rather than abandoning restoration. The previous AT sleep configuration, UART settings, credentials and socket ownership are preserved. No new hardware deployment has validated these paths yet.

EXIT can also be busy while its internal TLS request is queued. Do not send stock bytes before the ordered EXIT acknowledgement. A best-effort UDP LEAVE and TLS CLOSE end the lease; ticket filtering continues through the TLS close fence so late keys never enter PULL/raw output. Established UDP play can survive control-TCP loss; a ticket interrupted mid-transfer may require reset recovery.

## Room control and UDP wire format

### Authenticated progress routing

Progress controls are 48-byte datagrams using the existing MAC, match binding and replay window. Client-to-Room types are 09 PACE and 0a PACE_REPLY; Room delivers them as 88 PACE_FROM and 89 PACE_REPLY_FROM. Direct types are 43 PACE and 44 PACE_REPLY. For all four forms, `frame32` is the sender's next simulation step; payload bytes 24..27 are a nonzero probe token, and bytes 28..31 are zero in a request or the requester's echoed frame in a reply. Inputs are not stored in these payload slots.

Toward Room, byte 22 is a one-bit **physical destination-peer mask**. Room requires a bound authenticated sender, an existing bound target in the same started match, and exactly one target other than the sender. It forwards once with byte 22 set to `(source_peer << 4) | source_seat_mask`, derived from the TLS lease, then authenticates with the recipient's key. Direct progress uses the sender's exact seat mask and requires a proven endpoint and pair key. Neither form forwards key material or lets a sender choose someone else's source identity.

Probes choose the current verified direct path, otherwise Room. Responses can follow the current path even if the request used the other route. One response slot per peer bounds memory; one pacing packet per 5 ms bounds worker output, and requests are spaced by 100 ms per peer. Lost probes retry the same token/frame; after one second a fresh token replaces them. Only matching tokens and echoed frames can complete a measurement. Peer progress remains monotonic, seat masks cannot overlap, and incomplete membership holds RUN. These controls require profiles 6/7; they do not alter the existing Room TCP game protocols.

### Tickets and common envelope

The new commands are accepted only in Room's pre-ROM certificate-authenticated state. OPEN is 25 bytes: `79, version8, CONFIG[19], nonce32`. Reply is 68 bytes: `UNCT[4], version8, status8, nonce32, match_id64, seed32, peer_index8, local_mask8, all_mask8, width8, IPv4[4], port16, key[32], lease_seconds32`. This firmware requests profile 6 by default, or profile 7 with the redundant-input CONFIG flag. Both require the pacing/OOB-capable Room implementation and support direct delivery. Earlier experimental custom profiles are rejected; existing stock TCP/Room protocols are unaffected. IPv4 is in network byte order; other numbers are little-endian. A denied ticket has no key. Certificates require room.use and gameplay.use. Keys are random per physical peer. Matching repeat requests reuse the lease; another active lease for the same device is refused. CLOSE byte 7a ends that certificate's lease and replies with `UNCX`, then normal idle Room beacons resume. TLS disconnection alone does not end an established UDP lease.

`UZENET_UN_RELAY_IPV4` can advertise a public IPv4 address instead of the accepted TLS socket's local address. The advertised UDP port is the server's UDP_PORT (normally 34567). A server behind NAT must expose that same UDP port. This is a server configuration, not an AVR setting. IPv6 and external-port translation are not implemented.

Gameplay control and single-input UDP datagrams are exactly 48 bytes. Profile 7 input datagrams may be 48, 56, 64 or 72 bytes. OOB DATA/ACK use their separate 72/48-byte layout described above:

| Offset | Field |
| --- | --- |
| 0 | `UNR2` (4 bytes) |
| 4 | type8 |
| 5 | physical peer index8; destination peer for server replies |
| 6 | match ID (8 bytes) |
| 14 | sequence32 |
| 18 | frame32 |
| 22 | seat mask8 |
| 23 | bits 5:0: pad width 1 or 2; bits 7:6: sample count minus one (0..3) |
| 24 | newest frame: four fixed 16-bit pad slots (8 bytes); unused slots/high bytes zero |
| 32.. | profile 7 only: up to three preceding frames, newest first, eight bytes each |
| final 16 bytes | first 16 bytes of HMAC-SHA256(key, direction8 + all preceding datagram bytes) |

Only INPUT (03), INPUT_DIRECT (08), FRAME (84) and direct INPUT (42) may carry additional samples. All samples share the packet's seat mask and input width; frame IDs are `frame32, frame32-1, ...`. Underflow and inconsistent lengths are rejected before authentication/replay mutation. One sequence number and one authentication tag cover the entire batch, including every older input. Old 48-byte packets retain their exact wire representation.

The sender gathers the selected input plus up to three immediately preceding actual inputs from its existing ring, stopping at a gap. It never repeats a held value as a substitute for an unknown frame. Released slots may supply redundant data until overwritten, with exact frame-tag checks across ring wrap. No extra history array or static ESP RAM is needed. Packet and crypto scratch space on the ESP stack grow; hardware peak stack/heap use remains to be measured.

When UART submissions arrive in a burst, fresh inputs are sent newest first. Every included sample is marked transmitted together, preventing an immediate redundant fresh-send of the same older records. Pending samples outside that packet still get scheduled, and the existing retry timer covers missing acknowledgements. Retry packets may target an older missing frame rather than the newest frame.

For example, receiving frame 103 with samples 103/102/101/100 repairs three missing earlier inputs without waiting for a retransmission round trip. This is bounded redundancy, not a guarantee against longer bursts. Fresh samples still have scheduling priority; unacknowledged uploads retry after 25 ms and an outstanding missing FETCH retries after 40 ms, including when no newer input arrives. Out-of-order packets merge immutable actual samples; an authenticated conflicting sample fails the client. Samples below the receiver's retained floor are ignored.

Room validates and retains the entire incoming batch, then forwards one authenticated batch per relayed destination. Profile 7 input replies carry the submitting peer's seat mask so partial older frames remain useful; FETCH can return the combined mask of all known seats. Each proven direct destination receives the same frame history with its pair-specific key. Route failure, relay recovery and UART polling retain their existing behavior. Four-frame packets are 72 bytes of UDP payload, versus 48 without redundancy; IPv4/UDP adds another 28 bytes, excluding link-layer overhead. Fixed seat slots keep parsing uniform for one through four local seats.

Direction is 0 client-to-server or 1 server-to-client. Packets authenticate but do not encrypt public controller values. A 64-packet replay window accepts reordered packets once. MAC verification precedes replay mutation. Sequences are nonzero and never wrap; each direction has its own counter/key context. OpenSSL and the SDK's mbedTLS implement HMAC; there is no custom crypto primitive.

Client types 1..7: HELLO, CONFIRM, INPUT, FETCH, RELEASE, PING, LEAVE. Server types 81..87: CHALLENGE, BOUND, READY, FRAME, ERROR, END, RELEASED. HELLO/CONFIRM use a fresh eight-byte challenge in the pad field. Binding requires an authenticated echo from the candidate address within two seconds. Unbound clients cannot relay input, and replay from a different source cannot consume a bound packet's sequence. A silent path triggers another binding attempt after one second; fifteen seconds without an authenticated response fails the client. A waiting lobby expires after two minutes; an active match expires after one hour or fifteen seconds of peer inactivity.

INPUT must own exactly its assigned seat mask. Server FRAME replies include only confirmed inputs; repeated identical inputs are safe, conflicting inputs are errors. FETCH requests missing records, RELEASE acknowledges retained history, and PING refreshes readiness/liveness. The client emits at most one fresh upload per millisecond; recovery/control uploads retain a 5 ms minimum spacing. Server per-peer authenticated processing is limited to a 32-packet burst plus 250 packets/second; packets without a valid key receive no amplification beyond the fixed authenticated return-path challenge. Maximum four-way fanout occurs only after binding. Input history, room slots and match lifetime are bounded. These measures are not a substitute for deployment-level DDoS protection.

## Direct peer paths (Room profiles 6 and 7)

The AVR messages and frame numbering are unchanged. The ESP automatically asks Room for each peer after UDP binding, using two TLS bytes `7b, target_peer8`. A 68-byte TLS-only `UNCP` record contains:

| Offset | Field |
| --- | --- |
| 0 | `UNCP` (4 bytes) |
| 4 | offer version8=1 |
| 5 | status8: 0 available, 1 unavailable/denied |
| 6 | target physical peer8 |
| 7 | requesting physical peer8 |
| 8 | match ID (8 bytes) |
| 16 | target's seat mask8 |
| 17 | input width8 |
| 18 | target public IPv4[4], little-endian port16 |
| 24 | reserved zero[6] |
| 30 | target endpoint generation32 |
| 34 | pair-specific key[32] |
| 66 | reserved zero[2] |

Room derives each pair's key with HMAC-SHA256 using a random per-match secret and `UNP1 || match_id[8] || min(peerA,peerB)8 || max(peerA,peerB)8`. Only the two participants receive that key, over their certificate-authenticated TLS connections. A third participant lacks the key for their path. There is no key material in UDP packets or AVR replies. Keys remain stable within a match; changing a UDP endpoint increments its generation. Denied/unavailable offers contain a zero key. Offers do not expose peers from another match.

Pair discovery runs once per 250 ms across the other peer indices during the first five seconds, then once per two seconds. It does not delay relay gameplay. One bounded TLS request is outstanding; the existing secret-record filter also consumes `UNCP`, including all partial-record EXIT cases. If TLS is lost, established peer keys/routes and the relay continue; learning new candidates may require reconnect/reset as described above.

Direct UDP uses the same packet shape: 48 bytes for control/single input, up to 72 bytes for profile 7 redundant input. Byte 5 identifies the **sender**, and the HMAC direction domain is `2 + sender_peer_index`. Types are 40 PUNCH, 41 PONG, 42 INPUT, 43 PACE and 44 PACE_REPLY. PUNCH/PONG have zero seat mask and use frame32 as a challenge token; INPUT owns exactly the sender's assigned seat mask. Each pair has a separate send sequence/replay window. Match and direction binding prevent reflection and cross-pair/cross-match reuse.

Both sides send PUNCH from the same unconnected UDP socket used for Room. They echo authenticated PUNCH tokens in PONG replies and independently prove the reverse route before accepting input from an address. A changed source can request a new check but cannot consume valid input sequence numbers or send accepted inputs before proof. Probes repeat at 100 ms intervals, with tokens expiring after 300 ms. A PONG must echo the current token from the candidate endpoint. After 300 ms without fresh round-trip proof, that pair uses relay delivery; probing continues to allow automatic restoration. All four-player pairs are evaluated independently. Only public IPv4 candidates are currently exchanged, so unsupported router/hairpin paths remain relayed rather than receiving a special LAN shortcut.

Each local input is sent directly to proven peers and uploaded to Room for recovery. Upload type 08 (`INPUT_DIRECT`) has its seat ownership mask in the low four bits of byte 22 and direct **physical peer** destinations in the high four bits. Room acknowledges the uploader and suppresses its immediate broadcast to those proven destinations; other peers receive normal relay delivery. FETCH still returns retained actual input to any authorized participant. Unproven or expired paths use ordinary INPUT type 03 and relay fanout. Sender hints never change seat ownership, immutable data checks or server retention requirements.

The ESP gives fresh samples priority over recovery traffic. One fresh relay upload can be produced per millisecond (maintenance every 5 ms), plus up to three direct copies; peer control work is also bounded per worker iteration. Inputs lost on direct paths can be repaired by the next redundant packet or recovered through FETCH, and failed paths resume relay broadcast without a new game session or match epoch. Room remains necessary: the 64-frame recovery window eventually backpressures play if uploads cannot be acknowledged, and the existing session timeout still applies. This design reduces delivery latency and relay fanout, not relay upload bandwidth. No ESP prediction, game snapshots, rollback, or independent offline LAN membership is implemented.

## Validation scope

Reliable queued OOB messages, polling and credit-limited input push are implemented above; the ESP network worker operates autonomously. Continuous uncredited push and serverless LAN setup remain unimplemented.

`test_wire.c` checks 6400 combinations of lengths and byte values, standard CRC check value f4 for `123456789`, every single-bit corruption in a representative input packet, each missing byte, oversized bodies, malformed escapes and recovery. Losing only a closing delimiter can delay an otherwise intact frame until the next delimiter; application frame IDs handle delayed/duplicate delivery. CRC-8 is not a guarantee against arbitrary multi-bit corruption. Complete protocol acknowledgment and recovery tests are required before using this framing in gameplay.
