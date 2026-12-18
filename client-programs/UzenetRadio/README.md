# UzeNet Radio Uzebox client

## Universal firmware feature policy (build49)

Radio requests `AT+F=3FFE` in its nonblocking command-mode bootstrap, before
baud/tunnel setup. This independently selects packet filters and disables IPv6,
mDNS discovery, gratuitous ARP, SoftAP, WPS/SmartConfig and explicit scans.
The ESP firmware has no application detection and defaults to mask zero.
This ROM requires the matching feature-policy firmware; a rejected or timed-out
request reports the ESP feature-flags stage. `AT+F=0000` restores normal permissions
before a handoff, or the next application can reset the ESP.

Build49 and its matching firmware are built/host-tested but have not been
flashed or hardware-tested. Isolated artifacts are under
`build/feature-policy-20261129/` in the repository root. The previous default
Radio48 artifacts remain available. Distribution still requires only the padded
`UN_RADIO.UZE`, with metadata appended through packrom `dependency=`.

## 447443-baud native47 transport (build48)

Build47 restores 447,443 baud (AVR U2X/UBRR=7, actual 447,443.125),
using `Link 447443/PCM128` followed by `Audio47`. The UI graphics did not
require the earlier slowdown: the native47 renderer had only two UART
receive opportunities per visible line. It now has three: HSync and two
inline captures. Fixed non-overlay row bookkeeping pays for safe publication
of both inline bytes without changing the 256-pixel 5/6 cadence, sync edges,
47,202.79-Hz audio positions or interrupt availability.

Build 48 additionally checks the UART backlog once at the first visible line.
At 512 queued bytes it keeps that field at one rendered line, freeing foreground
cycles to drain a clustered network delivery. Normal frames keep their full
height. This guard costs 32 fixed cycles, compensated before pixel output; it
never masks interrupts. Live Radio47 testing confirmed 447443 but exposed a
software-ring overflow after network delivery gaps, motivating this guard.

The server retains the selected link's 40,000-byte/s wire allowance through
`Audio47`; the older 298295 profile retains 28,000. Decoded refill stays bounded
at 110% for four bits. The 1152-byte RX ring, 128KiB encoded audio FIFO, four-second
startup reserve, 112-line player and current graphics are retained. Distribute
only the padded `UN_RADIO.UZE` with its concatenated `dependency=` payload.

Internet-radio client for Uzebox using the UzeNet room tunnel, an ESP8266 running the custom Uzenet firmware, Bootlib, and 128 KiB SPI RAM. Larger chips currently use the same checked 128 KiB layout.

## Player rendering (build 46)

The player renders 112 lines. The separate title row is removed; the account
clock sits beside PRESETS. The EQ remains 32 bands across three tile rows.
One-bit fallback now explicitly requests a five-Hz spectrum; higher depths
retain their existing caps. This needs the matching server spectrum cap.

Static/held text performs no SPI reads or row formatting until its content,
scroll offset or page changes. Presets, transport, tooltips and the buffer
readout skip unchanged work. Clock updates occur on Time replies and minute
boundaries, and stay outside modal editors. Full page clears happen once.
The EQ reads only the latest due level payload and writes changed tiles;
identical composite tiles share ROM storage without changing their pixels.

Completing bounded audio/UART work during a Hyperkin mouse wait publishes
frame readiness even when RX still has data. A stalled work batch retains
the one-line frame guard. In the independent 959-cycle serial replay, three-bit
half-second bursts dropped from 104 short fields per 600 (build45) to two;
four-bit bursts had none. Both retained every packet without audio underruns,
missed banks or overlapping refills. These controlled tests do not establish
Wi-Fi delivery stability.

## Transient audio diagnostics (build 43)

The status bar briefly shows `RX OVERFLOW` when it first detects a software
UART ring overflow on a link, or `AUDIO UNDERFLOW` whenever active playback
runs out of decoded PCM. Each notice lasts about three seconds, then restores
the normal scrolling status. Connection and source errors keep priority.
The RX fault remains latched for server diagnostics until UART reset; it does
not continuously retrigger the notice. Packet drops alone do not imply an
overflow, since CRC rejection and other causes also increment that counter.
Notices run in the foreground and do not change interrupt timing.

## Local throughput replay

`RADIO_THROUGHPUT_BENCH=1` builds a separate raw-serial diagnostic program.
It does not connect to Wi-Fi or Room. It retains the real renderer, UART ring,
ADPCM decoder, SPI RAM writes and PCM mixer, and starts with one second of
valid encoded audio. Do not deploy this diagnostic in place of the network player.
Normal builds compile out its counters.

`radio_probe` separates format, encoded-capacity, CRC, spectrum-wrapper and credit
resynchronization rejection. It also records accepted packets, sampled RX
high water, first observed RX fault, and maximum/total packet-processing time
in scanlines. Processing time includes video/audio preemption. Define
`RADIO_THROUGHPUT_NO_MEASURE=1` to remove the hot-path timing/queue probes for
a control run. `radio_bench_static_ui` stops foreground repainting while
preserving the same rendered height and interrupt timing.

`tests/test_throughput_replay.py` sends identical packet bytes at different
release cadences and checks that the entire wire stream reached the AVR.
The ordinary emulator raw-serial model spaces bytes from software reads;
it is unsuitable for full-speed burst qualification. The isolated continuous
serial-clock test build, patch, replay evidence and limitations are retained
under `build/radio-throughput-investigation-20261126` at the repository root.
This test emulator does not replace the normal emulator.


## Current buffer profile (build 45)

The 128 KiB board retains CRC-checked compressed packets in its 122,752-byte
SPI audio ring. A record is its one-byte length followed by a full native47
packet. The matching server emits exactly 240 samples per native47 packet;
its final partial packet is padded with unsigned PCM silence before encoding.
Other server audio profiles keep their existing packet sizes.

A four-bit record occupies 128 bytes, providing up to 229,920 samples (about
4.87 seconds). One-bit records can retain about 16.4 seconds. Playback starts
or resumes after 188,812 samples (four seconds). A 127-byte SRAM cache lets the
assembly decoder fill the existing three 264-sample mixer banks directly,
without a per-sample SPI write. The UART ring is 1,152 bytes. Both arrival and
playback validate the stored packet; corrupt RAM data clears the reserve and
silences the destination bank. Video/audio interrupts stay enabled.

Buffer counts, spectrum positions and acknowledgements remain decoded samples;
head/tail addresses are physical encoded bytes. Each feedback report advertises
`buffered_samples + floor(free_encoded_bytes / 128) * 240`, capped at four million
samples for the existing server limits. One ring byte remains unused, and a
partially decoded front record stays occupied until its final sample. This
reserves every in-flight packet at its worst-case physical size, including
bit-depth changes. Reports remain four video frames apart. Server targets stay
15/16 with a 31/32 ceiling, including unacknowledged samples.

A PONG during a delivery pause preserves useful retained audio; source restart
waits for a critical reserve or an explicit source failure. New audio cancels
the probe. An ordered CONNECTING marker clears late packets from a previous
station before buffering its replacement. The playback status follows the
depth actually being decoded, while spectrum requests follow incoming depth.

Distribute only the padded `UN_RADIO.UZE`, with metadata concatenated using
packrom `dependency=`. The build checks flash/SRAM limits before packaging.
Emulator tests cover a 3.5-second delivery gap without underrun/source restart,
a two-second silent link, dead-link recovery, preset waveforms and the stack
reserve. Physical listening and capture results are separate from these tests.

## Native47 listening test (build 34)

Build34 requests fixed four-bit ADPCM at 47,202.79 samples/second
(three samples per 1,820-cycle scanline). The server resamples to 47,203 Hz.
This session profile uses `Link 298295/PCM128` followed by `Audio47`; saved
account quality and rate preferences stay intact. Each packet retains its
predictor/slope and appends a CRC-16/CCITT-FALSE covering the full header and
encoded audio. Corrupt packets are rejected before publishing any PCM.

The native assembly decoder processes bounded 32-sample blocks while video,
audio and UART interrupts remain active. Three 264-byte PCM banks and a
1,280-byte UART ring fit the ATmega644. Foreground checks a single-byte bank
epoch, takes a stable pointer snapshot, and refills only released banks. Mouse
waits can decode multiple native47 packets without shortening Hyperkin timing.

The interface is 256×128 with the same alternating 5/6-cycle pixels, a two-row
analyzer, scrolling preset labels, sprite cursor, mouse controls and combined
controller ports. Compact one-row presets and footer leave more scanlines for
stream service. Both extra samples are emitted inline during rendered lines;
non-rendered and vertical-sync lines use scheduled timer slots without moving
sync edges. The 98,304-byte startup reserve is about 2.08 seconds at this rate.

The server allows up to 110% decoded refill, capped at 28,000 framed audio
bytes/second. Room enables its existing bounded TLS batching for this compact
298295 profile as well. Other ROMs and UDP gameplay keep their existing paths.
Only the padded `UN_RADIO.UZE` is required on SD; metadata is concatenated using
packrom `dependency=`. Hardware listening remains necessary to assess the
reported static and router-specific disconnects.

Build34 reports buffer/credit every15 frames (about250ms), while metadata and
firmware reports retain their roughly10-second cadence. Recovery suppresses
probes above three quarters of the actual PCM ring; the former native47 limit
exceeded the entire128KiB board's ring. A Ping now has a fixed twelve-second
nonblocking reply budget independent of remaining audio. New audio cancels it.
Private emulator tests cover steady native47 playback, a six-second silent
transport delay without reset, source-only restart, and dead-link recovery.
These tests do not establish uninterrupted physical listening.

## PCM8 playback (build 32)

Build32 removes the duplicate quality line and uses a 256x160 visible area
(20 tile rows). Controls and mouse hit regions move up with the content. This
returns 14,560 render cycles per field to foreground work and frees 32 SRAM bytes.
The new physical 128 KiB RAM test passed with zero full-range, paired, byte and
native PCM errors while video/audio interrupts ran. 47.2kHz remains experimental
planning; this build retains the existing 15.7/31.47kHz audio protocol.

Build 32 removes the duplicated quality row below the title and renders 20 tile
rows (256 by 160 pixels). All body controls and hit areas move up one row. This
returns eight scanlines, 14,560 CPU cycles per field, to foreground work. Audio
remains at the existing 15.7/31.47 kHz rates.

Hardware validation reached unsigned PCM8 and recorded more than seven minutes
on the final connection without a new underrun, dropped packet or UART fault.
A four-minute analyzer capture contained 61,355 CRC-valid PCM8 packets and no
reconnect command. Two earlier TLS delivery stalls remain unresolved; this is
throughput qualification, not a claim that every reconnect or audible-noise
issue is fixed. Server DSP bypass remains enabled only for the diagnostic UID.

The renderer also receives inline during the first-render alignment line, where the
midpoint interrupt cannot run. Its 65-cycle receive call replaces existing wait
cycles and preserves the audio write and first pixel. Mouse clock waits can
complete combined spectrum/audio packets; raw PCM may complete one packet per
bounded wait, while ADPCM keeps its limit of one per controller transaction.
This prevents those waits from leaving the receive ring undrained at high baud.

The initial status is `BUFFERING AUDIO` until the 98,304-byte reserve starts
playing. A source `CONNECTING` reply preserves an outstanding recovery deadline;
only accepted audio counts as progress. A source restart that never produces
audio can therefore advance to transport recovery instead of restarting forever.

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

## Official UzeNet ROM catalog

The stable Room ROM identity for this client is `UZRADIO1`. The built release
file is `UN_RADIO.UZE`. These values are also recorded in `official-rom.json` so
a server administrator can publish or replace the current official build without
changing the Room identity. Release versions may change while `UZRADIO1` stays
stable. `official-rom.json` is also the release-build source: the normal Makefile
reads its 32-bit `build` value and injects `UZENET_RADIO_BUILD` into the AVR
compile. Changing the JSON therefore changes the build reported by the running
client and forces `UzenetRadio.o` to rebuild.

Radio embeds a 20-byte `UZROMID1` release marker containing `UZRADIO1` and that
build number. The official UzeNet upload API verifies this marker when present,
so an administrator cannot accidentally publish a Radio binary under a
different Room ROM ID or build number. Older UZE files without the marker are
still supported by the catalog.


## Requirements

- Uzebox / ATmega644
- ESP8266 with custom Uzenet UART v4 firmware, provisioned by UNTool
- compatible SPI RAM with at least 128 KiB; 64 KiB/aliased hardware is rejected; the layout uses 128 KiB
- current kernel with extended Mode 3, UART, SPI RAM, custom mixer support, and Bootlib
- `UN_TOOL.UZE` in the SD root for provisioning/recovery
- `UN_RADIO.UZE` in the SD root to reload after completing UNTool setup
- `UZESPY.UZE` in the SD root for one-step handoff to the official ROM updater

With 128 KiB SPI RAM, the decoded-audio ring is 119,680 bytes, approximately
3.81 seconds on the fixed 31,468.527-Hz PCM timeline. Low-rate packets are
duplicated before queuing and occupy the same number of bytes per second. An 8 KiB spectrum queue follows, then a 640-byte
display slab and five cache/handoff pages.
The cache pages are packed to make
the browser more useful: two pages hold 16 full-width Search/Curated labels, one
page holds 16 compact Favorites labels, one page is split between eight Recent
stations and eight Tracks, and the final page is the reserved transient
UI save area.

## Build

The active working copy is `~/dev/uzenet-master/client-programs/UzenetRadio/`.
The build uses the sibling `~/dev/uzebox-master` kernel and tools; override
`UZEBOX_ROOT` for a different layout. UNTool owns Wi-Fi, the preferred server,
TLS certificate, and persistent 9600-baud ESP default. `radio_config.h` contains
only Radio-specific defaults. On Linux:

```sh
cd ~/dev/uzenet-master/client-programs/UzenetRadio/default
make UZEBOX_ROOT="$HOME/dev/uzebox-master"
```

The Makefile creates the normal packed ROM and an uppercase `UN_RADIO.UZE` alias
as the standard SD filename.

Important configuration is intentionally small:

```c
#define UZENET_RADIO_DEFAULT_STREAM ""
#define UZENET_RADIO_DEFAULT_SEARCH "chiptune"
#define UZENET_RADIO_AUTO_RESUME 1
#define UZENET_RADIO_ROM_ID "UZRADIO1"
```

At startup Radio assumes the ESP persistent UART default is 9600 baud. The ESP
automatically joins Wi-Fi and opens SSL to the preferred UzeNet server. Radio
probes the saved transparent TLS stream with LINK_PING/PONG, sends its
14-byte certificate-authenticated ROM probe, performs the strict
`Hello 5 1FFF` Radio handshake, then raises only the live UART with
a guarded escape, `AT+UART_CUR=298295,8,1,0,0`, verification at the new speed,
and `AT+CIPSEND` to resume the same
transparent connection. Radio tunnel frames are sent directly without
`AT+CIPSEND=<length>` or `+IPD` envelopes. It never writes `UART_DEF`, reads a device code, or builds
a hostname/TLS connection itself.

After authentication Radio sends a compact update query on Room tunnel 5 with
`UZRADIO1` and its compiled 32-bit build. The updater sidecar replies only with
missing/current/update/local-newer status plus the official build. Radio keeps
just the one-byte status in AVR SRAM; an available release adds `UPDATE` to the
footer and an actionable update row to diagnostics. Radio deliberately does not
contain updater logic: SR, keyboard `U`, or clicking the ROM RELEASE row Bootlib-
loads `UZESPY.UZE`, whose Settings page owns the official updater. Failure of the
check is non-fatal and does not affect streaming.

A non-empty `UZENET_RADIO_DEFAULT_STREAM` overrides server-side last-station
resume. `UZENET_RADIO_DEFAULT_SEARCH` supplies the initial Radio Browser query;
the Search list and interactive editor remain available when it is empty.

## Run on Linux with the developer certificate

From `~/dev/uzenet-master/client-programs/UzenetRadio/`, run `./run-radio.sh`. This launches the compiled ROM in
CUzebox with the existing developer identity from
`~/.local/share/joust-dev/live-uzenet/player-4.cfg`, using the tested
`build/cuex-radio-pcm/cuzebox` executable. It boots at
9600 baud and connects to uzenet.us:34567 with server verification enabled.
The original configuration and certificate files are preserved. Emulator writes
and a temporary config stay in a private directory removed after exit.

Use `./run-radio.sh --check` to validate the setup without launching a window.
Override paths with `--config`, `--emulator`, or `--rom` (or set
`RADIO_LIVE_CONFIG` and `RADIO_EMULATOR`). Extra emulator arguments follow `--`.
The shell launcher calls `run-radio.py` in the same client directory.

## Emulator audio cadence

The mixer emits `EMU_HINT_AUDIO_RATE=RADIO_AUDIO_SAMPLES_PER_LINE` from its
`.init6` initialization, before the kernel enables interrupts. The current
native47 assembly fixes this cadence at three samples per scanline (47.2 kHz),
including pause, silence and reconnects. Network quality/settings messages do
not change that DAC clock.
The launcher build captures all three DAC updates per scanline and retains the
existing output-rate, resampler, filter and volume settings. Its local UART
fixes remain in place. The emulator also accepts values 1 and 2 for programs
with 15.7 and 31.4 kHz mixers. Radio reasserts its hint once per field so an
emulator state restore reacquires the cadence; hardware executes only a
two-cycle jump over each marker.

## Mode 3 player and input

The running ROM uses extended Mode 3 at 256x168 pixels (32x21 tiles), with
alternating six/five-cycle pixels. Window edges occupy tile columns 0 and 31.
The Uze2A03-derived font and sprite cursor are ROM assets, not a mockup.
The main screen has scrolling station/track titles, play/pause, volume controls,
a spectrum, a buffer meter, and six presets arranged in two columns. Preset
numbers remain fixed while the focused preset's full name scrolls after a pause.
Known short factory labels are expanded locally; custom labels retain up to
63 characters in SPI RAM. Only the focused preset scrolls.

Stations and settings have their own pages. The station browser displays eight
rows and scrolls the selected name. Starting a station returns to the player.
Settings contains quality policy, tone, sample rate, normalization, auto resume,
drop/underrun counts, and the UzeSpy update handoff. Account Setup opens the
SD-bundled UN_TOOL for normal browser pairing; no separate CA/data files are needed. The footer offers Stations,
Search, and Settings. A 32-byte staging row commits text changes between audio
and UART service calls. Four RAM tiles composite the sprite cursor.

Build 35 copies UzeMOD's original font/background, beveled window, cursor and
normal/dark 16x16 button pixels (the Uze2A03 source set is byte-identical).
Previous/next wrap through assigned presets, skipping empty slots; Pause and
Play have separate compact buttons. Stop, station browsing, volume down/up and
skin down/up complete the contiguous transport row. BUFFER and X.YSEC share
its two rows at the right. Buttons use the darker original art only while held;
hovering or active playback does not make a button look pressed. Hovering shows the action beside the
preset heading. Mouse and either controller port use the same hit regions;
existing shortcuts remain available. The window edges stay on columns 0/31.

Seven runtime color skins use the same DDRC output mask as UzeMOD/Uze2A03;
changing colors adds no work to the renderer and does not write EEPROM during
playback. The current font and sprite cursor remain ROM assets. Text controls
use the original normal/inverted font tiles. The analyzer is three tiles
(24 pixels) tall and spans 28 tile columns, using ROM bar-height tiles. The rendered area remains
256x128 with the alternating 6/5 pixel cadence.

`tests/test_playback_emulator.py` captures the running player, browser, settings
and search editor while checking playback and cursor operation. Its private
`RADIO_TEST_GUI=1` fixture also tests sparse preset cycling, skin changes, and
live account timezone updates through actual Time packets.
To rebuild tiles, run `python3 tools/make_mode3_tiles.py`. The checked-in
`data/uzemod_gui_tiles.inc` is UzeMOD's deduplicated RGB332 tile source;
`data/uzemod_gui.png` retains its original atlas for reference.

If the SPI RAM initialization check fails, the ROM displays the error for four
seconds while continuing video, audio interrupts and input polling, then uses
the kernel watchdog reset to retry startup. It requires no SD payload file.

Input is intentionally independent of the kernel `SNES_MOUSE` option:

- Both controller ports accept SNES joypads or SNES mice. Their standard and
  extended words are sampled simultaneously from the two data pins under one
  latch, always reading all 32 bits. Joypad buttons and mouse click states are
  ORed across ports; decoded mouse axes are added with saturation. Joypad cursor
  movement and shortcuts remain usable while a mouse is attached. Unknown
  packet signatures are ignored instead of becoming mouse motion/buttons.
- The dual-port reader uses Hyperkin M07208-compatible timing: 12 us latch,
  6 us initial settling, 12 us clock-high, and 16 us across every byte boundary.
  These exceed the 160/210/450-cycle preparation times measured at 28.636 MHz
  in https://uzebox.org/forums/viewtopic.php?p=41898. Both mouse words share
  one latch; keyboard polling never interrupts that bus transaction.
  HSync/audio interrupts remain enabled.
  The 12 us clock-high floor also covers the loop overhead in UzeVBP's slower
  mouse reader. The explicit minimums total 450 us per 32-bit mouse packet,
  before instruction/interrupt overhead. Physical Hyperkin verification is still needed.
- The GPIO sample pulse and cooperative wait loop are AVR assembly in
  `radio_controller.s`. Waits read the existing unprescaled audio PWM counter
  without reconfiguring it. Each long wait services a due PCM bank and processes
  up to eight safe UART framing/payload bytes. At most one completed AUDIO
  packet is decoded during the entire controller transaction. All other message
  callbacks, controller access, and network-state transitions stay deferred. PCM/SPI work and
  interrupts may extend a wait freely; its minimum is still enforced. Full
  timer wraps are conservatively undercounted, only extending a pause.
  An eight-cycle foreground floor guarantees conservative progress when an
  emulator leaves the PWM timer counter stationary; no timer writes are needed.
  `make -C default host-test test-controller-cycles test-uart-cycles` checks the
  host timing model, linked controller instructions and scanline mixer timing.
- Radio performs the mouse-safe 16-bit standard read followed immediately by
  the 16-bit extended movement read on both ports. Both ports are dedicated to
  SNES devices by default. Uzebus keyboard probing is disabled because its extra
  latch/clock sequence can consume mouse movement or claim port 2. An optional
  `RADIO_ENABLE_UZEBUS_KEYBOARD=1` build restores keyboard polling outside the
  controller transaction when no mouse is present, dedicating port 2 to that
  keyboard instead.
- A hardware sprite cursor follows mouse movement, including motion within a tile. Hover selects visible
  browser rows; clicking a selected row plays it. The boxed control labels are
  clickable. Ctrl+Arrow on a physical keyboard moves the same pointer; Shift
  accelerates it five cells at a time.
- With the optional keyboard build and no mouse attached, port 2 supports the Uzebox keyboard library. Arrow keys navigate, Enter/Space
  selects, Enter/Space plays or pauses, Tab/F1 opens settings, F5 refreshes,
  Esc backs out/stops, and `/` opens station search.

Favorite rename and Radio Browser search share a UzeSpy-style popup editor. The
32x12 covered tile rectangle is saved in the otherwise reserved transient
page and restored on close, so opening an editor no longer clears/redraws the
whole player screen. It accepts physical keyboard, mouse, or joypad input and
adds Shift, Caps, Space, Backspace, OK, Cancel, shoulder-button text-cursor
movement, and joypad key-repeat. The editor reuses the existing station text
buffer rather than allocating another large SRAM string. The normal status and
track-metadata strings now live in the SPI-RAM display slab instead of AVR SRAM.

## Controls

Main player controls stay consistent while browsing and playing:

- D-pad: move the sprite cursor continuously, just like the mouse
- A: left-click the control under the cursor
- Start: pause/resume; play the selection when stopped
- B: stop; back out of settings or cancel the text editor
- X: search (music continues while entering a query and browsing results)
- Y: cycle Favorites, Recent, Tracks, Curated, Search
- Select: settings/tools
- L: toggle the player and station browser
- R while stopped: add/rename a favorite, restore an empty Favorites list, or clear Tracks
- R while playing: preset assignment popup; click a numbered slot or use its shortcut

The text editor uses the same D-pad cursor and A click, X to backspace, Y for Shift, Start to accept,
and B/Select to cancel. The browser Save button adds/renames/restores entries as appropriate. Ctrl+D
deletes a favorite; preset assignment is available from the browser and R while playing.

In the web emulator, S/A/W/Q are the controller's A/B/X/Y buttons respectively.
Enter is Start, Tab is Select, and the Shift keys are L/R. Physical keyboards
also support arrows to move the cursor, Enter/Space to click, Esc for stop/back, `/` for search,
F1 for tools, and F5/Ctrl+R to refresh. Keyboard 1-6 or clicking a Radio Button
tunes a preset; Ctrl+1-6 or right-click assigns it. Ctrl+S saves/renames,
Ctrl+D deletes a favorite, Ctrl+P plays/pauses, and Ctrl+T opens tools.
Ctrl+Arrow moves the mouse pointer. Ctrl+F and Ctrl+L select Favorites and
cycle lists while stopped.

While diagnostics are open:

- Click Policy to cycle Balanced, Reliable, Quality, and fixed 1-4-bit policies
- Click the volume minus/plus controls for 10% steps
- Y: cycle Flat/Warm/Bright tone
- Click Normalize to toggle loudness normalization
- Start: toggle automatic last-station resume
- Select, X, or B: close diagnostics
- When `ROM RELEASE` reports an update: SR, keyboard `U`, or click that row to Bootlib-load `UZESPY.UZE`

The active bit-depth labels include `@15.7KHZ` or `@31.4KHZ` in the header,
Settings, and scrolling status messages that name a bit depth. This is the rate
from accepted audio packets, so Auto mode reports the current stream rather than
its requested policy or the fixed 31.44 kHz PWM engine clock.

Station and now-playing rows scroll independently. The compact status line shows
current bit depth, buffer time, underruns, drops, and local reconnects.

After room login, the client sends `Hello 5 0FFF`. The server must reply with the
protocol-v5 capability record containing the complete current feature set, an
80-byte payload limit, and ADPCM depths 1 through 4. There is no pre-release
protocol fallback. A missing or incompatible reply is treated as a client/server version error. The preferred server remains ESP-owned; Radio does not carry fallback hostnames.

## Recovery and source switching

A user station switch fades the old audio out, clears stale decoded data,
waits for the new stream to prefill, and fades in. The same prefill/fade path is
used after a hard underrun.

Radio34 checks a stalled stream after 30 frames (about 500 ms) without audio
when the PCM ring is below three quarters full. It sends a Radio-service `Ping`
through the active SSL link. The PONG deadline is twelve seconds after that
probe; a shrinking reserve does not shorten it. New audio cancels the check.
A prompt `PONG` keeps the link open: only the station worker is restarted if
audio remains absent for one second or the reserve falls below 250 ms. New
station connections get their 20-second startup allowance immediately when
the play/resume command is sent, including before `CONNECTING` arrives.

If the service probe receives no reply, automatic recovery starts a fresh
500 ms hardware reset immediately. It skips the old guarded AT/baud-restore
attempt against an unresponsive ESP. The reset restores the saved 9600-baud
profile, then Radio verifies the actual saved SSL stream, authenticates again,
and sends `ResumeLast`. The stream watchdog is disabled while network recovery is active, preventing
an expired probe from queuing a duplicate reconnect in the same main-loop
iteration. It resumes if the network task returns to buffered playback, so
a failed attempt can retry. PCM and input service continue during recovery. TLS
startup can exceed the remaining reserve, so this shortens recovery pauses
without guaranteeing uninterrupted playback or fixing the underlying link stall.

Startup first pings the saved SSL link for two seconds without a reset. A
Radio loaded from UN_TOOL inherits UN_TOOL's verified link this way and skips
the Wi-Fi rejoin and TLS handshake. If nothing answers, Radio hardware-resets
the ESP using UNTool's PD3 reset / PA7 GPIO0 wiring, holds reset low for 30
frames (about 500 ms), then waits up to 25 seconds for the saved link. The
link timeout covers boot and Wi-Fi/TLS startup without a separate fixed boot
delay.

If the link still does not answer, Radio escapes to command mode and asks
`AT+CIPSTATUS` and `AT+CIPMODE?` before resuming:

| ESP reports | Radio shows | Then |
|---|---|---|
| `STATUS:0`, `1` or `5` (no IP) | WI-FI NOT CONNECTED | retries; A opens Wi-Fi setup in UN_TOOL |
| IP, `+CIPMODE:0` (no saved link) | UZENET CERTIFICATE NOT SET UP | waits; A opens certificate setup in UN_TOOL |
| IP and a saved link, or no clear answer | UZENET SERVER NOT ANSWERING (after up to 30 more seconds) | retries; A opens UN_TOOL |

A saved link (`SAVETRANSLINK`) boots the ESP in passthrough, so `CIPMODE`
stays 1 after the escape; 0 means there is no saved link. Before loading
UN_TOOL, Radio writes a 32-byte return record (`uzenet_boot_handoff.h`) to
SPI RAM bank 1 at 0xD1C0 with that step and the file `UN_RADIO.UZE`. UN_TOOL
opens the step if its own check agrees, then offers **(A) Back to UzeNet
Radio** once setup is verified; copy `UN_RADIO.UZE` (the `RETURN_UZE` build
output) to the SD root for that return. Both pins use low or high impedance;
Radio never drives the ESP pins high. Audio and interrupts remain active during
the wait. Automatic playback recovery uses the same reset and saved-link reconnect task.
The on-screen Restart/Retry action starts a fresh 500 ms reset, including when
pressed during a baud change. Opening an SD utility also resets the ESP so the
next ROM receives the saved default baud and a fresh connection.
If the initial raw link check times out, Radio performs a guarded escape and
requires an AT reply before using `AT+CIPSEND` to resume the existing saved
socket, then repeats the link/identity check. It does not change saved settings.
Failure after switching to the audio baud has a separate error message.
Build 24 requests 298295 by default and retains 115200
as the verified fallback. Define `RADIO_ENABLE_EXPERIMENTAL_BAUD=0` for a
115200-only diagnostic build. The error page marks disabled speeds as not
attempted and preserves a diagnostic line for each attempted speed,
identifying escape/AT, UART setup, AT at the new speed, CIPSEND, or
the SSL response. It distinguishes rejection from timeout and includes the
number of UART bytes received in the failed phase. Explicit CIPSEND rejections
while changing baud receive the same bounded saved-socket retry as startup;
a missing prompt never triggers blind command retries into a possible tunnel. At the new speed, AT verification makes
up to three attempts at the same baud. Before the first attempt and each retry,
Radio discards transitional bytes until RX has stayed quiet for 100 ms, with a
two-second limit on each quiet wait. AT replies must occupy a complete line;
unrelated text containing `ERROR` or `FAIL` does not reject the command.
If AT verification or the quiet wait still fails at the fallback speed,
the top error line displays `RX TAIL:` and the last 16 response bytes in hex;
the second line retains the failing step and RX count. Long
status and explanation lines continue scrolling during bootstrap, network
recovery, and SD error acknowledgement waits.

Reset, link probing, escape guards, AT replies, ROM identification, capability
negotiation, baud changes, and recovery prompts run as a cooperative state
machine in the main loop. Each bootstrap poll sends at most one UART byte and
parses at most 16 received bytes. Frame deadlines replace blocking sleeps, so
mouse/controller polling, the sprite cursor, scrolling text, and audio servicing
continue throughout. The controller's idle work respects bootstrap UART
ownership. Recovery offers clickable UN_TOOL and Retry buttons. Bootlib FAT/SD
operations still use its synchronous API with interrupts enabled; error prompts
return to the main loop.

Startup distinguishes certificate/login failure, Radio protocol mismatch, an unavailable saved SSL link, and an unresponsive UzeNet ESP bootstrap. Start/A Bootlib-loads `UN_TOOL.UZE`; B retries Radio once. UNTool owns persistent Wi-Fi/server/certificate repair. Reload Radio after setup; UNTool does not consume the legacy ESPSETUP automatic-return record.

## Lists and persistence

Favorites, six Radio Buttons, the latest station, and eight recent stations are
stored on the server by authenticated UID. New button state starts as ZZAP,
CRASH, ERICADE, SLAY, Nectarine, and RadioSEGA; reassignment never rewrites the
Favorites list. The AVR now retains up to 16 Favorites and 16
Search/Curated rows in SPI RAM while drawing a nine-row scrolling viewport;
Recent and Tracks remain eight rows each. Two-digit indexes are transmitted
properly for entries 10 through 16.
On normal startup it sends `ResumeLast`; if no prior station exists, it opens
Favorites. The Curated list is server-maintained and can be updated without rebuilding
the client. Health prefixes show the last server probe result: `+` healthy, `!`
unhealthy, and `?` unknown or stale. Curated playback starts with the preferred
healthy fallback endpoint when the health snapshot identifies one.

Radio Browser search rows use compact prefixes such as `[+ HTTPS MP3 128K]`.
The visible row reports last-check health, transport security, HLS when present,
codec, and source bitrate. Full station URLs remain server-side.

## Synchronized account preferences and track history

The server sends Radio settings after login and stores them by authenticated UID
in the centralized UzeNet preference file. The client does not consume EEPROM
for quality policy, volume, tone, normalization, or auto-resume. Changes made
from the diagnostics screen follow the account to another Uzebox.

The Tracks list contains the latest eight cleaned, deduplicated now-playing
titles. It is display-only; X clears it. Metadata cleanup removes repeated
station prefixes and unsupported control characters before scrolling.

## Adaptive audio

The server begins at 1-bit ADPCM and can promote through 2, 3, 4, 5, and 6 bits on a confirmed fast link. Every
packet carries bit depth, predictor/accumulator, and slope, so every packet is a
resynchronization point.

The client reports 24-bit fill/capacity, underruns, drops, and playback state.
Build 24 starts and rebuffers with 98,304 decoded bytes (3.13 seconds on the
31,468.527-Hz PCM timeline), up from build 22's 81,920 bytes (2.61 seconds). This
fits the 128 KiB board and stays below the server's 104,720-byte credit ceiling
for that board, so startup can complete without relaxing overflow protection.
Build 7 requests paced catch-up toward 75% of detected usable PCM capacity.
Delivery can run up to 2x, limited to a 10,000-byte/sec wire budget including
spectrum traffic. An upstream live station may not supply audio ahead of real
time; a larger buffer is a target, not a guarantee. One-bit transport reduces
wire bytes, but decoded PCM still occupies one byte per sample. Playback does
not wait for 75%. The client stretches below 16,032 samples and only decimates
above 7/8 of its actual PCM capacity.

The client uses a checked 128 KiB layout, reserving 8 KiB for synchronized
spectrum records and 3,200 bytes for UI/cache storage. This leaves 119,680 PCM
bytes (3.81 seconds on the 31,440-Hz timeline). Low-rate audio duplicates each
sample in RAM, so either sample-rate setting has the same buffer duration.

The server applies slow correction up to +/-5000 ppm. The client uses rare
one-sample stretch below the low guard and one-sample decimation above the high
guard.

## Spectrum display

Build 12 adds a server-synchronized 24-hour clock in the status header,
including its UTC offset. Set the named timezone on the UzeNet account page;
UTC is the default, including for guests. The hardware must be paired to the
same account whose timezone was saved; an independently enrolled guest has its
own preferences, even when a developer emulator uses the main account. Radio
never copies another account's timezone based on IP address. The server handles daylight-saving
rules. The player requests a refresh every 30 seconds, ticks locally while
playing, paused, or stopped, and blanks stale time after 90 seconds without
an update. Clock messages bypass the buffered audio queue.

The ASCII `Time` command returns ten bytes on tunnel 1: `C`, four little-endian
Unix UTC seconds, two little-endian signed UTC-offset minutes, then local hour,
minute, and second. The AVR uses the precomputed local fields, avoiding a
timezone database and Unix-time conversion. Clock state consumes eight bytes. The current display renders 16 rows / 128
scanlines; the 928-byte UART ring has 927 usable bytes. Linked-instruction tests
cover every wire phase over rendered, blanking and vertical-sync intervals.

Sixteen four-bit band levels use nine Mode 3 strip tiles, stacked into 24-pixel
bars across sixteen columns. The analyzer has no caption; the space goes to
bar height. PLAYING, the filled Pause button, and minus/volume/plus controls
share one horizontal row. Presets and footer controls have filled button faces.
No FFT or bitmap redraw runs on the AVR. Spectrum messages are queued in SPI
RAM at the corresponding PCM sample position, then applied as audio is consumed.

The client maximum defaults to 60 Hz. In Tools, press **SL** (left shoulder;
left Shift in the browser) to cycle **60 / 30 / 15 / Off**. This is a local
session preference. Actual traffic is also capped at 60 Hz for 4–7-bit audio,
30 Hz for 3-bit, 15 Hz for 2-bit, and disabled at 1-bit. Audio takes priority;
a full spectrum queue discards visual updates, never PCM.

The server negotiates optional feature 0x0400 with `Hello 5 0FFF`. Client `G`
messages contain one rate byte (0–60). Server `G` messages contain eight bytes,
low nibble first, ordered immediately before the associated audio packet.
Legacy build 5 clients negotiate `03FF` and receive no spectrum traffic.

## Diagnostics

Build 22 includes sticky AVR UART faults in the existing buffer flags byte.
The server status JSON exposes `uart_faults`: `0x08` software ring overflow,
`0x20` parity, `0x40` hardware overrun, and `0x80` framing. This adds no bytes
to a buffer report and does not mask interrupts. The sampling-rate labels
remain visible; automatic playback/quality notices omit the policy name.
Search and curated results show station names without source-format badges.

The main stream footer shows the adaptive depth (`Q1` through `Q7`) and decoded
PCM buffered as `X.YKB` (decimal KB), alongside buffered seconds. The maximum
transport depth is 7 bits per sample on a confirmed fast link at 15,720 samples/second; the server starts
lower and promotes quality as the receive reserve becomes healthy.

Build 5 allows 20 seconds for a station connection, 10 seconds of playback
silence before probing, and 3 seconds for the probe response. Browser transport
recovery retries transient disconnects up to three times and restarts the ROM
after reconnecting. A fresh guest connection may require selecting a station
again. The emulator must include the continuous UART receive clock and reset
its transmit clock when restarting the cartridge.

The diagnostics page shows:

- decoded buffer KiB
- active ADPCM depth
- server correction ppm
- active fallback endpoint and endpoint count
- server and local reconnect counters
- age of the server's last audio packet
- local decimate/stretch counts
- negotiated Radio protocol version

The client refreshes `Info` and `Diag` periodically over the existing tunnel;
no second ESP connection is used.

## Tests

Host regressions cover all four depths, 80-byte packets, packet-loss
resynchronization, capability-frame reconstruction, room/IPD reconstruction,
128 KiB ring arithmetic, custom SNES mouse sign-magnitude decoding, text-editor
insert/delete behavior, the legacy return-record checksum, and
the certificate/autolink bootstrap, Ping-first recovery source guards, and an optional server/client protocol-contract checker. A real AVR link and physical Bootloader/ESP handoff are still required before release hardware validation.


### Shared official ROM identity

The client uses `uzenet_rom_identity.h` plus `tools/uzenet_rom_metadata.py`.
`official-rom.json` supplies the build number and the compiled UZE carries the
canonical 20-byte `UZROMID1 + Room ID + little-endian build` marker verified by
the server uploader.

## Current working-copy validation

Saved-link recovery first observes guard time, sends `+++`, waits again and
requires an `AT` reply before requesting `AT+CIPSEND`. An explicit `ERROR`
from `CIPSEND` now permits a retry once per second for up to 30 seconds from
the start of recovery, allowing the ESP's saved TLS reconnect to finish.
A missing prompt remains ambiguous and does not trigger blind AT retries.
The host regression covers twelve initial rejections followed by success,
frame-counter wrap and persistent rejection reaching the bounded deadline.
The AVR build, host suite and linked controller/UART/stack checks pass.
This recovery change has not yet been verified on physical hardware and does
not establish the cause of client-side TLS handshake aborts.

The November 3 controls/timing pass removes foreground interrupt masking from
the UART and SD paths. UART uses two tail-pointer slots with an 8-bit publication
selector, stable head snapshots, and bounded payload copies; packet completion
and callbacks stay in the normal parser. Up to 15 consumed bytes may remain
unpublished between short reads. `radio_stack.s` implements the compiler's shared
stack ABI with interruptible PUSH/POP operations instead of CLI/SP writes.
SD handoff has a dedicated 512-byte sector buffer, leaving the PCM mixer live.
Kernel initialization/reset/EEPROM hardware primitives retain their protected
sequences; the normal Radio playback/UI paths do not call those primitives.

`make -C default all host-test test-controller-cycles test-uart-cycles test-stack-interrupts`
checks packet/codec behavior, every UART wire phase, publication interrupted at
every linked instruction, every bulk-reader ring position, and 476 stack-helper
frame/register/page combinations with an interrupt at every instruction. The
emulator playback test also captures real sync edges and checks 136-cycle normal
HSync pulses and 1820-cycle line periods (with the expected VSync gap).

The final isolated run in `build/playback/20261103-000927/` passed all 1–7-bit
audio depths over 37.8 seconds with zero malformed frames, dropped packets,
underruns, or UART faults. The logic capture recorded 2,529 ordinary 136-cycle
HSync pulses with exact 1,820-cycle line periods. Joypad-driven cursor clicks
passed pause/resume, volume, station/player navigation, settings, and editor
cancellation. The stack watermark left 309 bytes untouched. This is emulator
validation, not a physical display/mouse measurement.

The current linked size is 54,498 bytes flash and 3,594 bytes static SRAM, leaving
502 bytes before the stack. Set `RADIO_TEST_POINTER=1` on the isolated playback
fixture to exercise cursor navigation/clicks, volume changes, and settings without
competing with an open GUI session for the same live developer identity.
Physical Hyperkin timing and display sync still need hardware verification.


Builds generate `.su` compiler stack reports and require at least 256 bytes of
linked stack headroom. This threshold replaces the inherited, unmeasured
640-byte reserve; runtime stack measurements are recorded by
`tests/test_playback_emulator.py`. For a live account test, set
`RADIO_LIVE_CONFIG=/absolute/path/to/player.cfg` when invoking the script with
an emulator executable and its source directory. This uses the configuration's
existing developer certificate and CA, copies startup settings into the evidence
directory, and tests station playback, pause, resume, and stop. It does not edit
favorites or publish a ROM. The original configuration and private key stay in
place; keep the evidence configuration private too.

The default private Room/Identity/Radio setup uses
FFmpeg, a local tone station, and a local station-directory fixture. It exercises
the ROM through controller input and checks the decoded PCM and stack watermark.

The November 2 Mode 3 build uses 53,510 bytes of application flash and 3,041
bytes of static SRAM (1,055 bytes linked headroom). The live developer-certificate
run exercised every audio depth from 1 to 7 bits for 36.8 seconds with no packet
drops, underruns, malformed packets, or silent PCM windows. Player/browser/settings
navigation, pause/resume/stop, and search-editor cancellation passed through
controller input. Its stack watermark left 874 bytes untouched. Screenshots
and the result are in `build/playback/20261102-231550/`. The cursor screenshot uses
the keyboard-pointer state; physical Hyperkin timing still needs hardware testing.

The pre-Mode-3 November 2, 2026 live developer-certificate run passed with the assembly
controller waits enabled. It sampled 36.8 seconds of decoded PCM while adaptive
audio traversed all seven bit depths, with zero packet drops, underruns, or
malformed packets. Controller pause, resume, and stop passed. The stack watermark
left 123 bytes untouched (152 bytes sampled stack use). Evidence is in
`build/playback/20261102-222839/result.json`. This run used the existing
`cuex-70a80ad5-ssl` emulator build; the separate `cuzebox-ex/cuzebox` binary
closed its TLS link before the Radio handshake. Physical mouse timing remains
unverified.

Custom UART v4 gameplay mode is deliberately not entered: radio uses the
transparent TCP/TLS path retained by that same firmware. No firmware update
or production server deployment is performed by these tests.

The Mode 3 conversion retains the packet decoder, UART mixer and cooperative
controller timing. Linked tests cover 200 rendered scanlines. The earlier
Mode 80 validation below is historical and does not describe the new layout.

### Build 6 validation (2026-10-24)

59,716 bytes flash; 3,657 bytes static SRAM; 439 bytes linked stack headroom.
Host tests cover 128 KiB through 4 MiB ring boundaries, protocol compatibility,
spectrum silence/tone analysis, and rate caps. Browser playback tests exercise
both 128 KiB and 4 MiB with the same 48,096-byte startup reserve, 4-bit audio,
and synchronized 60 Hz spectrum. Physical 4 MiB hardware is not yet validated.

The nine bar tiles replace glyphs 224–232 in the local Mode 80 tile set.
To regenerate `data/radio_tiles.s`, copy `data/radio_tileset.h` to `tileset.h`
beside the kernel's `videoMode80/generators/tilegen.c`, compile that generator,
and redirect its output. The default kernel font is not modified.

### Build 7 buffer credit and UI

`gameinfo.properties` now requests `spiram=32` (32 x 64KiB = 2MiB) in the
emulator. Hardware detection still selects the actual 128KiB–4MiB capacity.
Optional feature 0x0800 extends the binary B report from 12 to 16 bytes: append
a little-endian u32 cumulative received PCM sample count. Reset that count only
on Hello, not on station changes, pause, jitter resets, or underruns. The server
subtracts unacknowledged samples from free capacity, stops at 7/8 capacity, and
waits for new credit rather than estimating consumption from wall time. A report
acknowledges valid audio packet sample headers even if local decoding drops them.
Legacy 03FF/07FF clients keep the original 12-byte report and three-second target.

The UI formats status, list, header, diagnostics and footer rows in an 80-byte
scratch row before committing changed cells. Unchanged lists and controls are
skipped. Removing one VRAM row pays for the scratch row and releases eight
scanlines per frame. Cross-source keyboard/joypad duplicates are coalesced.
The build checks the 60KiB application flash limit as well as SRAM headroom.

### Completed control rows and audio timing (build 27)

The player composes its status, volume, PAUSE, minus, and plus controls in one
staged row before publishing changed tiles. Previously it published a cleared
row before repainting the buttons, which could make stable labels flicker.

Numeric client timing reports use debug page 11 every ten seconds. Six words
contain `AUD1`, video/service frame counters, missed banks, refills crossing a
bank boundary, stretch/decimation counts, and current rate/depth/gain/pause.
These counters observe the existing mixer; its ISR and pixel timing are unchanged.
Reports contain no PCM. Full-gain playback already skips the AVR gain loop.

Build 27 uses 60,218 bytes of flash and 3,664 bytes of static SRAM, leaving 432
bytes of linked stack space. Full emulator control/rate/recovery tests left 187
stack bytes untouched; the steady four-bit window had zero missed or overlapping
refills. Physical timing evidence and the DSP A/B comparison are recorded in
`build/radio-ui-audio-20261124/` at the repository root.

### Combined analyzer/audio delivery (build 26 history)

`Link 298295/144` enables an `X` message containing eight analyzer bytes followed
by the complete, unchanged ADPCM `A` packet. A full four-bit message is 134 bytes;
the receiver permits 144. Analyzer updates stay at 30 Hz without sending a
separate TLS message for each update. Spectrum timestamps remain immediately
before the corresponding audio on the PCM timeline. Older Link profiles retain
their existing audio framing and spectrum limits.

The interrupt receive ring grows from 704 to 832 bytes. C and the timed assembly
producer share `radio_uart_config.h`; linked tests check both readers and the
producer against that size. Program size is 59,710 bytes, static SRAM is 3,659
bytes, and linked stack space is 437 bytes. Interrupt and pixel timing remain
unchanged. This remains one padded `UN_RADIO.UZE`, including its dependency data.
Validation and current hardware status are recorded in the repository's
`build/radio-inline-spectrum-20261124/` directory.

### Wider audio packets (build 25 history)

After verifying 298295 baud, build 25 sends `Link 298295/128`. This profile
accepts up to 128 payload bytes and permits four-bit 31.4 kHz audio. A full
four-bit packet holds 240 samples in 125 bytes, compared with 150 samples in
80 bytes previously. This reduces audio frames from about 210 to 131 per
second. High-rate spectrum delivery is capped at 15 Hz to reduce separate TLS
messages; the display can continue redrawing at 30 Hz.
The server retains 80-byte packets for older Link profiles.

The wire ceiling remains 23,000 bytes/sec. Four-bit high-rate refill is limited
to 110% of nominal playback; depths 1–3 retain the 120% refill ceiling. Buffer
credits, adaptive fallback, and the 98,304-byte startup reserve remain active.
The fixed 128 KiB board has 119,680 PCM bytes after UI and spectrum storage.
The ROM remains one padded `UN_RADIO.UZE` with its dependency payload appended.

Measured hardware consumption is approximately 31,465–31,469 normalized samples
per second versus the protocol's nominal 31,440. This roughly 0.08–0.09% offset
fits within the existing ±0.5% rate correction; it does not explain buffer
losses of thousands of samples per second. Clock evidence is recorded in
`build/radio-fourbit-20261124/hardware-clock278.json` at the repository root.

The extended decoder passes host codec, linked UART/video/PCM timing, stack,
and real FFmpeg pacing tests. Fixed four-bit high-rate emulator validation uses
a private UART deadline correction to allow two pending receive character slots;
the older single-slot schedule can impose an artificial throughput ceiling.
That comparison is not physical-board qualification. Capture evidence and the
hardware qualification status are kept in the same build directory.

### Faster UART (build 24 history)

Radio requests 298295 baud after login. AVR U2X/UBRR=11 gives 298,295.42 baud;
the expected ESP8266 80MHz integer divider gives 298,507.46, a 0.0711% mismatch.
The matching server accepts `Link 298295` with a 23,000-byte/s wire ceiling,
while retaining the previous 223460 and 115200 profiles. High-rate audio
remains capped at three bits, with the existing decoded-sample pacing limit.
If live-rate verification fails, Radio attempts 115200 before normal recovery.
The persistent boot baud remains 9600. Older web emulators reject the new AT
command and use that fallback; the updated browser overlay accepts it.

Build 23 history: it was programmed and fully read back on the 128 KiB SPI-RAM board.
The logic analyzer measured about 223,700 baud from the AVR and 223,400 baud
from the ESP (2 MHz capture, 0.5 microsecond sampling grid). The linked-kernel
timing test covered all 1,280 UART arrival phases at that speed, including
visible rendering and mid-scanline audio. Four minutes of Auto playback
delivered both sample rates, including 3-bit 31.4 kHz packets, with no reported
UART faults, dropped audio, or buffer underruns. A separate five-minute capture
with explicit 31.4 kHz selected recorded 280 seconds of continuous post-startup
31.4 kHz audio, adapting between one and three bits, with the same zero-error
result. This does not establish that every Wi-Fi link can sustain every quality
setting.

The mixer checks RXC and drains at most two bytes per normal scanline, using
62-cycle receive slots. One replaces existing HSync padding, the other runs
after the sync edge; neither interrupts visible pixels. Equalization phases
also get two reads per audio update. Sync edges and PCM output position are
unchanged; AUDIO_OUT_HSYNC_CYCLES is 199 and VSYNC is 194. Mode 80 retains
82 cycles of horizontal-blanking padding at the 80-column width.

The dedicated 640-byte ring has 639 usable slots, enough for the approximately
272 bytes arriving during 192 rendered lines, provided foreground processing
keeps the starting backlog below the remaining capacity. It preserves unread
data on overflow and latches a diagnostic. Pointer snapshots/publication use
short interrupt-state-preserving atomic sections; no 16-bit atomicity is assumed.
The stock kernel's unused RX allocation is reduced to two bytes.

The display uses 80 columns instead of 86, retaining all nine station rows.
This recovers 156 bytes from VRAM and row staging, allowing the larger UART
ring; build 10 also shares one border row and retains 267 bytes of static SRAM headroom. Main-loop and UI-row
servicing drain a bounded ring-sized quantum, with audio service every 32 bytes.

Settings shows UART ERR as a sticky bitmask since the last UART reset:
1=software-ring overflow, 4=parity, 8=hardware overrun, 16=framing error.
`make test-uart-cycles` executes linked instructions over empty/data/wrap/full
paths and checks all 1280 wire-phase alignments against the rendered interval.
Physical ESP8266/video validation remains necessary; browser tests do not
prove oscillator tolerance or electrical timing. Server pacing is unchanged.



### Build 11 history: seven-bit audio and larger spectrum

Build 11 introduced 1–7-bit ADPCM. Adaptive quality reaches
seven bits after verified fast UART negotiation; 115200 fallback remains capped
at four bits. The output is still 15,720 Hz mono eight-bit PCM. Seven-bit audio
uses 13,755 payload bytes/s, plus packet and spectrum framing.

The fast-link wire ceiling is 17,000 bytes/s. Decoded delivery is separately
limited to 16,200 samples/s for depths 3–7.
Packet scheduling does not repay lateness with back-to-back catch-up packets.
Buffer credits and the 75% target remain active. These are matching client/server
builds; compatibility with previous unreleased Radio binaries is not required.

The spectrum is now 32 tiles wide and four high at the top right, reusing the
existing nine fill tiles, drawing at 30 Hz while consuming timestamped spectrum
records each audio bank. Flash is 60,288/61,440 bytes; static SRAM is 3,829 bytes,
leaving 267 bytes of headroom. Physical hardware timing validation is pending.

### Build 10 history: negotiated 5/6-bit audio

The client decodes 1 through 6-bit ADPCM at the existing 15,720 Hz mono
sample rate. Adaptive quality can now advance through 5 to 6 bits when its
buffer feedback remains healthy. Fixed-quality presets still cover 1–4 bits;
use an adaptive policy to reach the higher depths.

Protocol v5 adds feature 0x1000 (HIGH_DEPTH), making the new client feature
mask 0x1fff. After verifying the 223460 live baud switch, the client sends
`Link 223460`. A 115200 fallback sends `Link 115200`. Until the fast link is
confirmed, the server caps quality at four bits and retains its 10,000-byte/s
budget. A confirmed fast client receives a 14,000-byte/s budget including
Radio tunnel framing and spectrum messages. Buffer credits still prevent
SPI-RAM overflow, and the wire ceiling applies to every audio packet.

Legacy feature masks 0x03ff, 0x07ff and 0x0fff retain their four-bit capability
reply and delivery limits. New clients require the matching updated server.
Six-bit audio carries 100 samples per 80-byte packet (five-bit: 120 samples).
This uses 11,790 audio payload bytes/s at six bits, plus packet/spectrum
framing. The output sample rate and eight-bit PCM DAC resolution are unchanged.

Build 10 shares the browser/controls border to render 24 tile rows (192
scanlines) while retaining all nine station rows. The recovered VRAM and
CPU time support a 640-byte UART RX ring with 639 usable bytes. Final static
SRAM is 3,829 bytes, leaving 267 bytes for stack; flash is 59,464/61,440 bytes.

For depths 3–6 the server additionally limits decoded delivery to 17,000
samples/s. The UART byte ceiling alone would permit excessive four-bit
catch-up decoding; the separate sample ceiling reserves CPU for video and
controls. Initial low-depth prefill remains faster. Wire and sample ceilings
both apply, and the slower one wins.

## Runtime 15.7 / 31.4 kHz playback

In Settings, click **RATE** to cycle **15.7 KHZ**, **31.4 KHZ**, and **AUTO**.
The server persists the choice and changes its resampler at a packet boundary;
the station stays open. This requires the matching server update, with no new
capability negotiation. Rate lives in bit 7 of every audio packet's format
byte. The client repeats each low-rate sample twice when writing SPI RAM;
high-rate samples occupy one tick. This preserves playback timing when rates
are mixed in the queue. Buffer and credit counters always use 31,440 ticks/s.

The matching server permits up to 20% extra delivery during 298295/high-rate
refill (37,728 decoded samples/s), retaining the 23,000-byte/s wire ceiling and
client credit limit. Older link profiles retain their 3% decoded-rate allowance.
Packet pacing handles the source rate as well as refill; a second source-frame
clock no longer cancels catch-up. Playback still consumes at its normal rate.
Quality changes also get two feedback reports to settle before another
trend-only downgrade; low buffers, drops and underruns still act immediately.

The saved sample-rate policy is independent of UART baud. The default policy
for an account without a saved RATE setting is 15.7 kHz; enabling the faster
UART alone does not select 31.4 kHz. AUTO can fall back as the buffer drains.
Selecting 31.4 KHZ keeps that sample rate while automatic bit-depth adaptation
continues. Fast-link quality is capped at three bits at 31.4 kHz and seven bits
at 15.7 kHz; the 115200 fallback caps those at two and four bits respectively.

The display is shortened to 256x168 pixels to reserve CPU time for high-rate
decoding and input. It retains all six presets and the two-row analyzer; the
station browser shows eight rows.

Radio's private kernel fork produces two PWM updates per normal scanline and
one per vertical-sync half-line: 524 updates per field. The first update fetches
both samples; the second uses its prefetched sample from GPIOR2. Visible lines
write that sample directly inside the unrolled pixel code, with no midpoint
interrupt or black column. Column 14's eight pixels are cached during blanking
so both ROM glyphs and RAM cursor tiles retain the exact 6/5 pixel cadence.
The full 256-pixel row is displayed without the former one-tile displacement.
Blanking lines retain the second PCM interrupt; vertical sync keeps its existing
half-line schedule. Both rate choices use the same timing. HSync and vertical-
sync pulse widths remain unchanged.

The two PCM banks now hold 524 bytes each. The 704-byte UART ring is retained.
For an SD utility handoff, UART RX is stopped and its ring temporarily becomes
the 512-byte SD sector scratch area. Audio/video interrupts and the PCM buffers
remain live, with unsigned 0x80 silence. Recoverable SD errors reset the RX
cursor and restore the saved UART control register. Only **UN_RADIO.UZE** is
distributed: packrom's `dependency=` appends the release identity manifest after
the padded 60-KiB application area. Fonts and other graphics remain in ROM.

Verification commands (from this client directory):

```sh
make -C default all host-test test-controller-cycles test-uart-cycles test-stack-interrupts
python3 tests/test_audio_rate_clock_emulator.py EMULATOR EMULATOR_SOURCE
RADIO_TEST_POINTER=1 RADIO_TEST_RATES=1 python3 tests/test_playback_emulator.py EMULATOR EMULATOR_SOURCE
python3 tests/test_idle_audio_emulator.py EMULATOR EMULATOR_SOURCE
```

The clock regression exercises a four-RAM-tile cursor alignment and checks
524 writes per field, 908..912-cycle sample spacing, 0x80 silence, and original
sync widths/line periods. Playback tests switch rates through the actual
Settings control and wait for each boundary to reach the playback head.
Hardware verification remains necessary; emulator DAC-write traces establish
scheduling, rather than analog output quality.

Radio targets the standard **128 KiB** SPI RAM board. Startup explicitly sets
and reads back sequential mode, then checks the 128 KiB address range. Audio,
spectrum and UI caches stay within that range. The earlier automatic size
probe reported 256/512 KiB on the user's 128 KiB board and is no longer used
to expand the layout. Emulator playback fixtures use `SpiRamPagesMode=3`
(two 64 KiB pages); mode 8 would expose 4 MiB.

The paired PCM assembly writer now leaves at least 21 CPU cycles between SPI
data-register writes. The previous 17-cycle duplicate slot corrupted the
second copy to 0xFF on the physical board, although emulator/native checks
accepted it. The hardware RAM diagnostic compares this path against byte
writes and checks both duplicated low-rate and native high-rate blocks.
The corrected writer passed the complete 128 KiB hardware test with zero errors,
and the user confirmed that Radio16 removed the loud whine. Intermittent
network buffer stalls remain under investigation.

Set `RADIO_TEST_PCM_TRACE=1` on the playback test to check the actual decoded
low-rate sample pairs and every PWM-register write interval, including SPI
refills and bank changes. `tests/test_mixer_sequence_emulator.py` additionally
checks an aperiodic full-ring pattern using an offline bench ROM. The emulator
speaker path samples once per scanline, so listening to it alone does not
qualify 31.4 kHz hardware output.

`tools/prepare_hardware_test.py --ram-test` builds an offline, destructive
RAM-only diagnostic as one padded `UN_RADIO.UZE`. It holds the ESP in reset,
keeps interrupts and 0x80 audio silence running, and reports full-range and
immediate read/write comparisons on AVR TX. EEPROM and SD are untouched.
This diagnostic needs a checked backup and restoration before normal use.

## Shared hardware test setup

The offline scope/logic-analyzer/ISP handoff is in
[hardware/TESTING.txt](hardware/TESTING.txt), with the user-supplied probe map in
[hardware/handoff.json](hardware/handoff.json). The current instrument handoff is archived in
[hardware/bench-agent-handoff.txt](hardware/bench-agent-handoff.txt). Check the
shared live-state record and active marker before taking ownership. Preparation
tools do not connect to instruments; `tools/run_hardware_sync.py` is the explicit
supervised hardware runner and temporarily programs/restores AVR applications.

`python3 tools/prepare_hardware_test.py` builds separate silence/low/high bench
ROMs under `build/hardware-test/`, each distributed as one padded `UN_RADIO.UZE`.
The normal ROM is unchanged. `tools/analyze_hardware_capture.py` checks exported
SYNC/PWM CSV; `--profile sync` works with the current CH1 sync probe alone.
The handoff explains PWM carrier quantization, required capture resolution,
linked symbol hooks, emulator verification, and the later live-playback phase.

## Saved SSL recovery and reset fault tests

Transient link, identification, timeout and baud failures now retry automatically
with 5/10/15-second backoff, including a normal 500-ms ESP reset that restores the
saved UART baud. Mouse/UI work and unsigned 0x80 silence continue during waits.
An explicit incompatible capability response remains a protocol error. Saved-TLS
resume tolerates up to 90 seconds of rejected CIPSEND attempts; initial raw
link probing waits 30 seconds, and escape AT/ROM-identify/Hello replies get
15 seconds. A silent AT command causes a full reset/retry instead of a blind
second AT line in a possibly reopened raw tunnel. An explicit AT rejection may
be retried because it confirms command mode; a missing prompt
leads to an actual link probe, never another AT line inside a possible raw stream.
Connection readiness still requires ROM identification and a matching Radio
capability reply, not merely receipt of an arbitrary 0x38 byte.

`tools/prepare_hardware_test.py --ssl-faults --output build/hardware-ssl` creates
isolated test ROMs that reset the ESP during link detection, ROM identification,
Hello, the live baud change, or a 45-second reset hold. This differs from the
offline fixed-PCM bench: these are real Radio clients that contact the saved
server. Normal builds contain none of the fault hook. A test-only seven-byte
UART marker is emitted while ESP reset is asserted; it cannot enter the ESP AT
parser or TLS socket. Audio/video interrupts remain enabled.

`tools/run_hardware_ssl.py` uses the existing checked ISP session, scope transport
and 2-MS/s FX2 acquisition after an explicit bench handoff. Every acquisition must
have its full requested sample count. `tools/analyze_ssl_wire.py` requires the
exact injected-fault marker, then an ordered ROM identify, complete RSVP, Hello
and matching capability exchange after the reset hold. It rejects cached traffic
from before the fault. Scope and AVR restoration are mandatory. PD7 remains
unprobed, so hardware audio timing is not claimed by these tests.

`tools/prepare_hardware_test.py --stream-diagnostics` builds a temporary live
Radio diagnostic. After a complete AT/OK reply it reads `AT+UNSSL?` and
`AT+UNDIAG?` before changing baud, without editing saved settings. During
playback it observes PA7 without driving it; bit 2 of buffer-report flags
latches an observed low until the next connection. This helps check unexpected
custom UART ownership using the existing UART analyzer leads. These hooks
compile out of the normal ROM. Restore the checked production ROM after testing.

Set `RADIO_TEST_STALLS=1` on `tests/test_playback_emulator.py` for private fault
tests: a brief gap with PONG, a persistent source-only stall, a six-second
silent transport delay without reset, and a dead Room
link followed by a deliberately delayed `ResumeLast` response. Only the private fixture gains a source hold gate; production servers are
unchanged. Tests check the full twelve-second PONG budget and saved-link
recovery resumes playback. Native recovery tests also replay the captured
35,540-byte reserve across the 16-bit frame-counter wrap.

### Firmware failure reports

Off in the normal ROM since 2026-12-18: its 772 bytes of flash now hold the
setup diagnosis and UN_TOOL return above. Build with
`RADIO_EXTRA_CFLAGS=-DRADIO_FIRMWARE_DEBUG=1` for a diagnostic build only after
freeing that space; UN_TOOL and the bench tools read `AT+UNDIAG?` directly.

Build21 captures numeric `AT+UNDIAG?` pages during cooperative startup and forwards
them through the existing Radio tunnel after the saved TLS link is ready. This
uses six bytes of AVR parser state and the existing external scratch area; no
extra ESP connection, SD file or per-sample work is introduced. A rejected query
allows normal startup to continue. The server receiver must be installed before
using this build on hardware. This path forwards retained failure reports after
reconnect, rather than querying command mode during playback.

The receiver stores bounded numeric JSONL logs in `/var/lib/uzenet-radio/debug`.
Use `custom-firmware/tools/read_radio_debug.py` to assemble retained RTC1/RTC2
reports. RTC2 includes free heap, lifetime and streaming low-water marks, Wi-Fi
event timestamps and sampler gaps. These measurements do not establish the last
received beacon time or exclude heap fragmentation.

Build 35 also fixes the server command classifier: the 12-byte ASCII command
`ButtonPlay N` must reach the preset parser rather than the 12-byte binary
buffer-report handler. A regression test covers both binary formats and the
ASCII collision; the private emulator GUI test confirms distinct preset names
and actual decoded 440/880/1320-Hz waveforms after switching.

## Build 36 footer and EQ layout

The player EQ is a separate 32-column, three-tile-high strip above the window.
The framed player starts at row 3; title/clock row 4, station row 5, track row 6,
transport/buffer rows 7-8, presets heading row 9, presets rows 10-12, navigation
row 13 and status row 14. The rendered screen remains 256x128. Browsers,
settings and connection/error screens retain their full-height windows.

STATIONS/PLAYER, SEARCH and SETTINGS/BACK use their actual text lengths for
hover and click regions. The footer is staged once, preserves border columns
0 and 31, and is repainted only after its page or hovered label changes.
Inter-label whitespace does not activate another page.

Radio requests 32 real frequency bands with the binary `G, rate, 32` request.
The server retains the original two-byte `G, rate` request for 16-band clients;
Hello clears the 32-band opt-in on every transport. The 32-band path uses a
1024-sample FFT and four-bit packed levels, with a 17-byte spectrum prefix.
Combined `Y` frames contain that prefix followed by the unchanged audio packet;
standalone `g` frames contain the 16 packed spectrum bytes. Legacy `X` audio is
still accepted during reconnect setup, without displaying duplicated bands.

At native 47.2 kHz the maximum combined payload is exactly 144 bytes:
17 spectrum bytes plus the 127-byte CRC-protected, 240-sample audio packet.
The server includes the larger spectrum overhead in its wire pacing budget.
The native update cap remains 30 Hz. Each SPI spectrum record is now 20 bytes;
the PCM reserve stays 119680 bytes on the 128 KiB board. UART decimal output
also correctly formats three-digit volume values, including 100-109.


### Search during playback (build 37)

Search and Curated requests are independent of the server audio worker. Starting
or stopping a station does not cancel a pending catalogue reply; a new catalogue
request or transport login replaces the previous search. The client continues
PCM service and buffer-credit acknowledgements in both the text editor and
preset-assignment popup. Now-playing station text, including incoming Info
updates, uses the unused tail of the existing SPI-RAM modal overlay while its
SRAM field holds the query. No PCM capacity is taken for this backup.

Inline text buttons have one-row hover and click regions. The browser action
regions agree at the SAVE/SET PRESET boundary. Background link recovery retains
the normal player and reports progress in its status bar; a preset clicked during
bootstrap is queued until the verified connection is ready. A delayed PONG gets
15 frames for queued audio to arrive before source restart is considered.

`RADIO_TEST_SEARCH=1` in `tests/test_playback_emulator.py` exercises an eight-second
live editor, search completion, exact browser hover tiles and a subsequent preset
change through the actual AVR, UART, local services and PCM mixer. Combine with
`RADIO_TEST_STALLS=1` for transient/dead-link recovery and queued preset checks.


### Rebuffer recovery (build 38)

A stopped PCM player must probe missing audio even when its reserve exceeds the
normal 75% playing target. Capture338 found 89,808 samples held below the 98,304
resume threshold, with no received audio for twenty seconds and continuing UART
feedback. The server had not received the later acknowledgements. Build37's
high-buffer exemption suppressed the link probe indefinitely. Build38 applies
that exemption only while PCM is playing, retaining the new-source grace and
normal paused behavior. The normal Ping/source-restart/link-reset state machine
then handles this case without discarding the user's selected station.

`RADIO_TEST_BUFFER_DEADLOCK=1` replays the captured 89,808-sample state with its TLS
peer suspended. The old ROM fails the bounded recovery check; build38 resets the
link and resumes PCM automatically. Existing search-during-playback and timing
checks remain enabled independently.

### Frame catch-up guard (build 44)

Each VSync initially limits rendering to one scanline. Draining a foreground
UART batch, including an empty read during a controller wait, marks the frame
ready. At the first visible line the video kernel latches either the requested
120/128-line display or the one-line fallback for that entire field. Foreground
code never increases the active height after rendering has started. The choice
takes seven cycles on either branch, compensated in the renderer entry delay.
Interrupts, sync and all three PCM samples per line continue in shortened fields.

The continuous-clock UART replay accepts all 295 packets of the previously
failing one-bit burst, with RX occupancy peaking at 305 bytes instead of 1,278.
Normal paced one- and four-bit replays need no shortened fields. A forced
three-field foreground stall shortens two fields, preserves the 47.2 kHz PCM
cadence and sync timing, and restores the full display afterward. These are
emulator measurements; router disconnects require separate hardware diagnosis.
`RADIO_FRAME_GUARD=0` disables the guard for comparisons.

### TCP retry grace (2026-11-30)

Physical traces showed TCP retransmission backoff exceeding the former three-second
PONG deadline. A silent link now gets twelve seconds after its early probe before
the client resets the ESP. Rendering, mouse input and buffered playback continue
during this cooperative wait; incoming audio cancels the probe. An answered PONG
still permits source-only recovery, and a permanently silent link still resets.
The fixed deadline is compared directly as a 16-bit frame interval, avoiding both
8-bit truncation and an unnecessary cached SRAM field.

### AUD2 receive-ring diagnostics

Sparse debug page11 now carries AUD2 (`0x32445541`). The first five words retain
the frame clocks, missed/overlapped audio-bank counts and stretch/decimation
counts. Word5 contains the foreground sampled UART ring peak in its low16 bits
and sticky raw UART faults in bits16..23. The peak resets when the UART ring is
reset. Sampling reuses coherent producer-head snapshots; the receive ISR has no
new instructions. It is a sampled lower bound on the true instantaneous peak.
The fixed-size timing packet is serialized from AVR little-endian words to avoid
variable32-bit shifts and recover enough flash space for these measurements.
