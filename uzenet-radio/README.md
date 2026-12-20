# uzenet-radio

UzeNet internet-radio sidecar for `uzenet-room`. The service connects to
`/run/uzenet/room.sock`, receives authenticated tunnel-1 commands, and returns
adaptive audio, station metadata, lists, and diagnostics over the same room
connection. It does not expose a second network listener.

The legacy Nectarine preset URL `https://scenestream.io/necta64.mp3` is
normalized to `http://scenestream.io/necta64.mp3`. The legacy HTTPS endpoint
repeatedly truncated after a few seconds in independent PC/server probes.
This exact alias also applies to saved presets; other HTTPS streams and URLs
with custom queries retain their original transport. The console's authenticated
TLS connection to UzeNet is unaffected.


## Native47 session profile (Radio33)

`Link 298295/PCM128` followed by `Audio47` selects fixed four-bit ADPCM at
47,203 samples/second. This overrides the rate and quality for that session;
saved account settings and older link profiles are preserved. The client
outputs three samples per NTSC line, approximately 47,202.79 Hz.

Native47 audio format is `A, count, 0x44, predictor, slope, packed nibbles,
CRC16 low, CRC16 high`. CRC-16/CCITT-FALSE starts at 0xffff and covers every
preceding byte. Up to 240 samples occupy 127 bytes, with optional nine-byte
inline spectrum framing. Both the AVR and server reject corrupt packets.
Credit endpoints and buffer telemetry count native47 samples, matching the
client's decoded SPI-RAM reserve. Status JSON identifies its buffer clock as
47,203 Hz.

Refill remains bounded to 110% decoded playback and 28,000 framed audio
bytes/second, with the existing reserve/credit backpressure. Room's compact TLS
batch opt-in also recognizes this 298295 link; its behavior for gameplay and
other tunnels is unchanged. A finite stream now drains the resampler tail at
EOF, avoiding discarded final samples when its source rate differs.

## PCM8 playback (build 31)

Hardware validation reached unsigned PCM8 and recorded more than seven minutes
on the final connection without a new underrun, dropped packet or UART fault.
A four-minute analyzer capture contained 61,355 CRC-valid PCM8 packets and no
reconnect command. Two earlier TLS delivery stalls remain unresolved; this is
throughput qualification, not a claim that every reconnect or audible-noise
issue is fixed. Server DSP bypass remains enabled only for the diagnostic UID.

The highest automatic quality is unsigned 8-bit PCM at 31.47 kHz. It sends the
sample bytes directly, without ADPCM. The AVR outputs two samples per 1,820-cycle
scanline (31,468.527 Hz); the server resamples to 31,469 Hz. The player labels this
`8PCM @31.47KHZ`. Lower adaptive qualities remain 1–7-bit ADPCM; the normal
promotion path advances from four bits directly to PCM8 and falls back to four
bits if reserve drops.

The fast link requests 447,443 baud (`Link 447443/PCM128`). Its compact packets
carry 123 raw samples, with CRC-16/CCITT-FALSE in header bytes 3/4. CRC covers the
format/count and sample bytes; failed blocks are discarded before writing SPI
RAM and do not clear the existing listening reserve. Inline spectrum plus audio
fits a 137-byte tunnel payload. PCM refill is limited to 120% of playback, with a
40,000-byte/s serial budget. Startup retains the 98,304-byte prebuffer.

Every 16 audio packets, the server sends a CRC-protected cumulative credit
marker. It repairs accounting after lost whole packets without adding samples
to the buffer. A missing or corrupt marker is harmless; the next valid one can
repair credit. This prevents lost packets from permanently consuming the refill
allowance. The client uses a 928-byte receive ring and a 144-byte maximum payload.
Older clients retain their negotiated packet sizes and do not receive markers.

The renderer receives a byte during column 14 and publishes it during right
blanking. All 256 pixel intervals retain their 5/6-cycle cadence. Blank lines
receive at the audio midpoint; vertical-sync half-lines receive after their fixed
sync/audio edges. No foreground interrupt masking is used. The padded
`UN_RADIO.UZE` is the only deployment file; its catalog metadata is concatenated
using packrom `dependency=`.


## Build and install

Required packages include libcurl and the FFmpeg development libraries listed
in `dependencies.txt`.

```sh
cd uzenet-radio
make test
make
sudo ./install-uzenet-radio.sh
```

The installer uses the same runtime user/group as `uzenet-room` and creates:

```text
/var/lib/uzenet-radio/favorites/       per-UID favorites
/var/lib/uzenet-radio/state/           per-UID last/recent station state
/var/lib/uzenet-radio/tracks/          per-UID recent track titles
/var/lib/uzenet/preferences/            centralized namespaced account settings
/var/lib/uzenet-radio/station-health.json
/var/lib/uzenet-radio/station-health.tsv
/etc/uzenet-radio/stations.tsv         curated station manifest
```

It also enables `uzenet-radio-health.timer`, which probes the curated endpoints
once every six hours. The manifest is installed only when absent, so local
edits survive upgrades.

Useful commands:

```sh
make status
journalctl -u uzenet-radio -f
systemctl status uzenet-radio-health.timer
sudo ./remove-uzenet-radio.sh
```

Use `remove-uzenet-radio.sh --purge` only when favorites, history, health data,
and the curated manifest should also be deleted.

## Resilient playback

A station source can contain up to four ordered HTTP(S) endpoints separated by
`|`:

```text
https://primary.example/live.m3u|https://backup.example/live.mp3
```

Each endpoint may be a direct stream, ordinary M3U/PLS/XSPF playlist, or HLS
manifest. Ordinary station playlists are resolved server-side. HLS remains
intact for FFmpeg. Local protocols such as `file:`, `pipe:`, and `concat:` are
not accepted.

Before any playlist request or FFmpeg open, Radio parses the URL, resolves its
host, and requires every resolved IPv4/IPv6 address to be globally routable. It
rejects loopback, private, carrier-grade NAT, link-local, multicast, reserved,
documentation, single-label, `.local`, and localhost destinations. Direct audio
URLs are preflighted too. libcurl's socket-open hook rejects non-public
destinations at the actual connect point, including redirects and changed DNS
answers. Redirect and playlist-derived URLs are revalidated before FFmpeg starts.

The worker cycles through all endpoints after open, decode, read, or room-send
failure. Reconnect delay backs off from 500 ms to five seconds. The client keeps
playing its decoded SPI-RAM reserve while the server reconnects. A replacement
`Play`, `Stop`, or another station selection increments the session generation,
which immediately retires obsolete workers and prevents old audio from leaking
into a new station.

`Restart` reconnects the current source specification without losing the saved
station identity. `ResumeLast` restores the latest per-user station after a
client/network restart. The server stores eight deduplicated recent stations.

## Curated stations and health checking

`stations.tsv` uses this format:

```text
stable-id<TAB>genre<TAB>display name<TAB>primary URL[|fallback URL...]
```

`Curated` lists the complete manifest; `Curated <genre>` filters it. The shipped starter manifest uses stable IDs and currently contains ZZAP Radio,
CRASH Radio, ericade.radio, SLAY Radio, Nectarine, RadioSEGA, and Kohina.

`validate-stations.py` follows redirects, probes direct streams, resolves the
first HTTP(S) entry in ordinary playlists, tests each fallback endpoint, and
atomically writes a detailed JSON report plus a compact TSV runtime snapshot.
The Curated reply labels each station as healthy, unhealthy, or unknown/stale and
shows endpoint count, codec, and probe latency when available. Playback reorders
the station's source specification so the preferred healthy endpoint is tried
first. The check remains observational: it does not rewrite user favorites or
the manifest, and runtime playback still performs its own endpoint failover.

## Search, favorites, and recent stations

Radio Browser search is server-side and uses the JSON station-search response.
Station-name and tag/genre result sets are vote-sorted, interleaved, deduplicated,
converted to printable ASCII, and capped at 32 entries. Search labels include
last-check health, HTTP/HTTPS, HLS, codec, and source bitrate. Equivalent results
prefer healthy HTTPS and then the lower nonzero bitrate. Full URLs stay on the
server; the AVR sends only result indexes.

Each UID may store 16 favorites. A new UID receives seven defaults only when its
favorites file does not exist. An existing empty file remains empty.
`FavoriteRestore Missing` adds only absent starter stations; `FavoriteRestore
All` replaces the list with the starter set. The client can add a search/curated
result, delete or rename a favorite, and move favorites up or down.

Each UID also has six persistent Radio Buttons. Their factory assignments are
ZZAP, CRASH, ERICADE, SLAY, Nectarine, and RadioSEGA. Buttons store a stable
station ID plus the full playback name/source; canonical built-in IDs follow
server-maintained URL changes, while user reassignments remain independent.
Existing Favorites are never rewritten when button state is first created.

The latest station and eight recent stations are saved independently of the
favorites list. `ResumeLast`, `Recent`, and `PlayRecent N` provide startup resume
and history without consuming AVR EEPROM.

## Protocol contract

Protocol v5 begins with mandatory `Hello 5 03FF` and an eight-byte `V` capability
reply. Version 5 is the only accepted pre-release protocol. The reply identifies
the server version, required client version, maximum payload, current features,
and supported ADPCM depth range. Commands and telemetry received before a valid
handshake are rejected. See `PROTOCOL.md`.

## Client commands

```text
Hello 5 03FF
Search <text>
PlayIndex N
Curated [genre]
Favorites
FavoriteAdd N
FavoriteDelete N
FavoriteMove N U|D
FavoriteRename N <name>
FavoriteRestore [Missing|All]
PlayFavorite N
Buttons
ButtonPlay 1..6
ButtonSetCurrent 1..6
ButtonSetIndex <slot> <index>
ButtonSetFavorite <slot> <index>
ButtonSetRecent <slot> <index>
ButtonReset
Recent
PlayRecent N
ResumeLast
Tracks
TrackClear
Startup
Settings
Stream <url[|fallback-url...]>
Restart
Pause
Resume
Stop
Info
Diag
Ping
Quality
SetQuality Auto
SetQuality 1..4
SetPolicy Balanced|Reliable|Quality|1|2|3|4
SetSampleRate Auto|15720|31440
SetVolume 0..150
SetTone Flat|Warm|Bright
SetNormalize On|Off
SetAutoResume On|Off
SetFrameSamples N
```

See `PROTOCOL.md` for binary report/reply layouts.

### Recovery probe

`Ping` returns an OK status containing `PONG`. The Uzebox client uses this before
`Restart`: a prompt PONG proves the ESP/TLS/Room/Radio-sidecar path is alive, so
only the station source worker is restarted. If PONG is not received, the client
reopens the ESP's already-saved UzeNet SSL link instead. This keeps ordinary
stream-source failures from needlessly rebuilding the network connection.

## Synchronized playback preferences and track history

`Startup` returns the account settings and then applies the saved auto-resume
policy. `Settings` refreshes the seven-byte Radio settings message (including its tag). The quality
policy may be Balanced, Reliable, Quality, or fixed at 1-4 bits. Volume, tone,
normalization, auto-resume, and sample-rate policy are synchronized by UID.

The server keeps eight deduplicated, cleaned track titles per UID. `Tracks`
returns the history and `TrackClear` removes it. Station-name prefixes and
common malformed metadata are cleaned before display and history insertion.

Before ADPCM encoding, the PCM path applies a DC blocker, optional Warm/Bright
tone shaping, slow loudness normalization, account volume, and a conservative
soft limiter. Settings changes take effect on the active session without
restarting the source.

## Adaptive audio and clock correction

Radio build 12 also requests wall-clock time with `Time` every 30 seconds,
independent of playback. The response is `C`, UTC Unix seconds (LE32), signed
UTC-offset minutes (LE16), and local hour/minute/second: ten bytes total.
Requests are limited to one per UID per two seconds. This clock packet goes
directly to the display, not through the buffered audio/spectrum timeline.

The account page stores a named timezone as `account.timezone` in the shared
preferences directory; missing settings default to UTC. ICU (`libicu-dev` for
building) resolves each user's daylight-saving offset without changing the
server process's timezone. Changes apply on the next refresh, including while
the radio is paused or stopped. Keep the server's ICU timezone data updated.

FFmpeg resamples to the selected 15,720 or 31,440 Hz mono signed 16-bit PCM rate. The server emits independently
synchronized 1–7-bit adaptive-delta packets. Every packet carries
the active depth, sample-rate flag, initial predictor/accumulator, and initial slope, so a depth
transition or lost packet cannot corrupt the next packet.

Current Radio negotiates HIGH_DEPTH (0x1000, `Hello 5 1FFF`) and
reports its verified link rate. At 15,720 Hz, fast links can reach seven bits
with a 17,000-byte/s wire ceiling on 223460 or 23,000 bytes/s on 298295;
115200 stays at four bits and 10,000 bytes/s.
At 31,440 Hz, depth is capped at three bits on fast links or two on 115200.
High-rate delivery at every depth, and low-rate delivery at depths 2–7, is
capped at 1.03 times the selected source rate on older links. The 298295
profile allows up to 1.20 times at 31,440 Hz when credits request refill.
Packet pacing owns the source clock; a second FFmpeg frame timer must not
cancel this refill. Packets never repay scheduler lateness with an immediate
catch-up packet. The current client requires
the matching server capability response.

Radio build 7 supports 128 KiB–4 MiB compatible SPI RAM. One sixteenth holds
spectrum records and 2,816 bytes hold UI/cache data. PCM capacity is 120,064
bytes at the baseline and 3,929,344 bytes at 4 MiB. Startup remains 48,096 samples (3.06 seconds). Build 7 negotiates 0x0800
(`Hello 5 0FFF`) for a 75%-capacity target and up to 2x catch-up delivery,
capped by a 10KB/sec wire budget including spectrum.
One-bit transport does not increase the rate of source audio generation.
Quality thresholds are fractions of min(reported PCM capacity, 128,256), so
expanded RAM does not impose minutes of prebuffering or delay quality promotion.
Clock correction remains smoothed and limited to +/-5000 ppm.

Native47 (2026-12-18): auto depth steps down by audio left, not by fraction
of capacity, because the decoded capacity grows several-fold at low depth.
Under one second left (at most a quarter of capacity) or an underrun goes
straight to 1-bit; under two seconds (at most half) steps down one depth.
After any change, other step-downs wait 45 reports (about 3 s at 15 Hz) to see
whether the new depth catches up; healthy reports during that wait still count
toward the next promotion (45 at 13/16 of capacity). The per-report fall-rate
rule is off for native47: at 15 Hz it measured packet jitter. The old levels
were 3/4 and 1/2 of capacity, so a 9.6 s ring stepped down with 7 s left. A
radio `Restart` of the same station keeps its depth; other stream starts
begin at 1-bit. Every change is logged to the journal with its cause and
buffer level, e.g. `journalctl -u uzenet-radio | grep quality`.

After a depth change, two feedback reports allow delivery to settle before
a further trend-only downgrade. Low reserve, packet drops and underruns bypass
this delay. This prevents a single delayed recovery from forcing 3 -> 2 -> 1
while the newly selected two-bit packets are still in transit.

Optional spectrum feature 0x0400 is negotiated using `Hello 5 07FF`; legacy
`Hello 5 03FF` clients remain supported and receive the original capability mask.
Client binary `G,rate` requests 0–60 updates/sec. The server caps it to
60/30/15/0 Hz for 4/3/2/1-bit audio, respectively. A 512-point Hann-window FFT
produces 16 logarithmic power bands. Server `G` frames contain eight packed
bytes (low-frequency band in the low nibble first), immediately preceding the
associated PCM packet. The client attaches its local sample position and queues
these alongside the audio so the spectrum does not lead buffered playback.
At 60 Hz this adds 480 bytes/sec of levels, plus tunnel framing.

Station identity and dynamic ICY `StreamTitle` text use `N` and `M` frames on
the same tunnel. `Info` refreshes both. `Diag` reports server correction ppm,
active fallback endpoint, reconnect count, and age of the last sent audio.

## Shared upstream streams

Multiple listeners tuned to the same station (including factory defaults such as
ZZAP Radio) share a single upstream HTTP(S) connection, playlist resolution, and
FFmpeg decoder via a reference-counted stream hub:

- Hubs are keyed by canonicalized source specification (trimming whitespace,
  lowercasing scheme/host, stripping default `:80`/`:443`, and normalizing exact
  aliases such as Nectarine HTTP/HTTPS).
- Direct stream URLs also match an active hub's resolved playlist target, and a
  playlist URL that resolves to an already-open direct stream redirects
  subscribers to the existing hub and caches the playlist URL as an alias
  without opening a second upstream audio feed.
- Each active hub decodes once into a shared 47,203 Hz mono S16 ring buffer
  (~11.1 s / 1 MiB). Native47 clients consume directly with zero per-client
  resampling; legacy 15,720 Hz and 31,469 Hz clients resample locally.
- Every listener keeps independent per-UID DSP (volume, tone, normalization,
  limiter), quality adaptation, clock correction, spectrum FFT, credit pacing,
  and pause/resume. Late joiners start up to 3 s behind the live head for fast
  prebuffering; paused or stalled listeners never block other listeners and jump
  forward to the live edge if they fall behind the ring window.
- When the last listener stops or switches stations, the hub closes the upstream
  connection immediately. `MAX_STREAM_WORKERS` (16) bounds unique active
  upstream hubs rather than total shared listeners, and `radio-status.json`
  reports both `stream_workers` (active listeners) and `upstream_streams`
  (active upstream hubs).

## Limits

- 64 radio session slots; inactive slots reclaimed after 60 seconds when full
- 16 simultaneous unique upstream station hubs globally (shared by up to 64 listeners), at most 2 draining/replacement subscriber workers per UID
- 8 simultaneous Radio Browser search workers globally, at most 2 per UID
- 32 search/curated results per session
- 16 favorites per UID
- 8 recent stations per UID
- 4 fallback endpoints per station source
- 80-byte maximum server-to-client v5 message
- HTTP(S) streams/playlists only
- a 12-byte, 24-bit-capacity buffer report, extended to 16 bytes with negotiated credit

`make test` runs codec, clock, JSON/M3U search parsing and result ranking,
favorites/reordering/default restoration, playlist, state, manifest, local HTTP
resolution, daemon/session, adaptation, resilience, station-health, URL-policy,
capability-negotiation, and worker-limit regressions. `make test-live-search` is
the optional real-network Radio Browser test.

## Centralized account preferences

Radio settings no longer live in a Radio-only record. They are stored as
namespaced keys in the shared per-user UzeNet preference file:

```text
/var/lib/uzenet/preferences/00123.prefs
```

Radio currently owns these keys:

```text
radio.auto_resume
radio.normalize
radio.quality_policy
radio.tone
radio.volume_percent
```

The common implementation is in `../uzenet-common/uzenet-preferences.c` and the
format is documented in `../uzenet-common/PREFERENCES.md`. Existing `UZRP1`
files under `/var/lib/uzenet-radio/settings` are imported automatically the
first time that UID loads settings. Unrelated application namespaces are
preserved on every Radio update.

## Admin operations socket

The daemon writes `/run/uzenet/radio-status.json` once per second for the web
admin operations dashboard.  It also owns `/run/uzenet/radio-control.sock`
(mode 0660).  `RESTART <uid>` restarts that user's existing source
worker without revealing the source URL or permitting arbitrary client
commands.  The public API never exposes the socket directly; `/admin` uses a
CSRF-protected, audited endpoint.

Local maintainers can use `RAW <uid> ON` and `RAW <uid> OFF` for a live DSP
comparison. At most one UID has this temporary bypass; the default is off.
It bypasses volume, tone, normalization, DC filtering, and limiting, while
retaining source-rate conversion, clock correction, and ADPCM encoding.
It leaves stored preferences unchanged and is not exposed by the web API.
Audio already buffered at the client must play before a switch becomes audible.
Switching back resets DSP history to avoid reusing stale filter state.

Numeric debug page 11 carries client audio-bank timing counters every ten
seconds; pages 0-10 remain the retained ESP diagnostics. All share the existing
per-UID rate limit and bounded numeric log files.

Status JSON separates source production from downstream delivery using
`source_attempts`, `source_exits`, `source_read_packets`, `audio_packets`,
`source_read_age_ms`, `source_exit_age_ms`, `source_transport` (1 HTTP, 2 HTTPS),
`feedback_age_ms`, `inflight_samples`, and `credit_waiting`/`credit_wait_ms`.
`source_exit_generation`, `source_exit_phase`, and the signed FFmpeg
`source_exit_error` identify the current source's last exit. Phases are
1 resolve, 2 allocate, 3 open, 4 probe, 5 stream selection, 6 decoder,
7 resample, 8 read, and 9 output. A canceled worker cannot replace a newer
generation's exit reason. Counters are cumulative within a session; compare
generation/session changes before calculating deltas. An absent timestamp is
reported as the maximum unsigned 64-bit value. Credit waiting can be normal
backpressure and is not itself a source failure.

### Credit reports (feature 0x0800)

Current build 24 uses 119,680 PCM bytes on the physical 128 KiB board, after
8 KiB for spectrum records and 3,200 bytes for UI/cache storage. Startup and
rebuffer reserve is 98,304 bytes (3.13 seconds at 31,440 ticks/s), below the
104,720-byte credit ceiling. A server-side transport queue is independent of
this reported client capacity; increasing the server queue does not create
additional AVR RAM. The deployed Radio-to-Room socket reports a 212,992-byte
send buffer (208 KiB). This is socket buffering, not a separate decoded-PCM queue.

Build 7 appends received PCM samples as a cumulative little-endian u32 to B.
Sent/acknowledged counters reset on Hello and persist across station changes.
Reported occupancy plus sent-but-unacknowledged PCM must fit below 7/8 of the
reported capacity. Until the first report, only 3,584 samples of startup credit
are available. Stale telemetry cannot release more credit. A worker waiting
for credit checks cancellation every 20ms; this does not block the command loop.
The 75% target does not wait for full prebuffering or manufacture future live
audio. Legacy feature masks retain their original pacing and reserve target.
`tests/test_credit.c` checks initial credit, target crossing, in-flight bytes,
32-bit counter wrap, cancellation and legacy behavior.
`tests/test_source_pacing.py` runs real FFmpeg decoding and the packet sender
with a deterministic pacing clock. It verifies real-time legacy delivery,
3% refill on 223460, and 20% refill on 298295 through the complete source loop.


Catch-up now scales linearly with fill: multiplier = 1 + max(0, (target - occupied) / target), where target is 75% of capacity and occupied includes in-flight PCM. At about 48KB buffered, a 128KiB client requests about 1.47x while a 4MiB client requests about 1.98x; both remain limited by the UART wire budget. Quality promotion uses the existing baseline reserve thresholds, independently of this multiplier.


## Runtime sample rate

`SetSampleRate 15720`, `SetSampleRate 31440`, and `SetSampleRate Auto` update the
active stream and persist `radio.sample_rate` as `15720`, `31440`, or `auto`.
The default is 15,720 Hz. There is no additional capability negotiation: update
server and client together. Bit 7 of each audio packet's format byte selects
31,440 Hz; zero selects 15,720 Hz. Bits 0..2 still hold ADPCM depth 1..7.

The resampler drains its old-rate tail and pending packet before changing rate.
The source stays open, packet pacing uses the packet's actual rate, and source
time accumulates seconds across changes. The AVR normalizes decoded PCM to
31,440 ticks/s: a low-rate sample occupies two equal consecutive ticks, a
high-rate sample one. Buffer reports, capacity and cumulative credit use these
normalized ticks, so queued rate boundaries preserve their duration without
flushing audio. Spectrum timing uses the same playback timeline.

Auto starts low and promotes after five healthy feedback reports with at least
two-bit quality. Underruns, drops, a low/falling reserve or feedback timeout
return it to low rate. At high rate, the current serial budgets cap depth at two
bits on 115200 or three bits on 223460/298295, including fixed quality requests. At low
rate the existing four-/seven-bit link limits apply. All high-rate depths and
low-rate depths two and above retain a decoded delivery ceiling of 1.03 times
their selected sample rate, except that 298295/high-rate refill permits 1.20
times (37,728 samples/s). The 23,000-byte/s wire limit and client credits still
apply; normal playback rate remains unchanged. Diagnostics JSON includes the selected rate, policy, and
`buffer_sample_rate: 31440` for interpreting occupancy.
