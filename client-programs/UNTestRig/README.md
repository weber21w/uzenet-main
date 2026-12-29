# UNTestRig

An AVR hardware test runner with a LAN control API. It reuses the Wi-Fi saved
by UNTool, stages and flashes experimental ESP8266 firmware, updates its own
AVR ROM, and exports measurements for comparison with CUzeboxEX.

The first target is an ATmega644 Uzebox with an ESP8266, an SD card, and
128 KiB SPI RAM. GPIO0 connects to PA7; ESP RESET connects to PD3. Both signals
are driven low or released, using the board's external 3.3 V pull-ups. ESP32-C3
ROM flashing is deliberately excluded from this build.

The source and built ROM are in this directory and `default/`, respectively.
Host tests cover parsing, image checks, interrupted writes, and the flash
driver. Physical electrical/timing validation remains necessary.

## Start

1. Provision Wi-Fi with UNTool. Keep the ESP's normal saved configuration.
2. Copy the complete `default/UN_TEST.UZE` to the SD root and launch it.
3. Read the displayed address, or run `python tools/rigctl.py discover` on a PC
   on the same LAN. The control API listens on TCP 8080.
4. Run commands below. The display blanks after five seconds. B shows status;
   completed tests show their results briefly before blanking again.

LAN updates are enabled whenever the API is running. No controller confirmation
or arming timeout is required for ROM updates, ESP firmware uploads or retries.
Status reports `writes_enabled: 1`. SELECT stops the API locally.

The AVR escapes an existing transparent tunnel before issuing AT commands.
Only runtime UART/socket settings change (`SYSSTORE=0`, `UART_CUR=115200`).
SELECT stops the API and resets the ESP to restore its saved configuration.
A retries connection. UNTestRig does not enroll devices or install credentials.

```sh
python tools/rigctl.py discover
python tools/rigctl.py auto status
python tools/rigctl.py 192.168.1.50 test at
python tools/rigctl.py 192.168.1.50 --output spi.json test spi
python tools/rigctl.py 192.168.1.50 --output sd.json test sd
```

`auto` requires exactly one discovered rig. Otherwise, select an explicit IP.
Use `discover --broadcast 192.168.1.255` to select a subnet broadcast address.
Discovery uses UDP 33333: a 16-hex-digit nonce in `UNTESTRIG? <nonce>` and a
unicast JSON reply with the matching nonce, MAC ID, API version, build and port.
Replies are rate limited. No credentials or test commands travel over discovery.
Discovery is an address hint, not authentication. VLANs, AP client isolation
and host firewalls can prevent discovery; an explicit IP remains supported.

## Measurements

The control plane keeps sync/UART interrupts running with just one blank text
row rendered while idle. The kernel needs that row for frame/UART housekeeping;
setting its render count to zero would stop frame-based waits. Benchmarks disable global interrupts, including the video
interrupt, and temporarily use Timer1 as a free-running counter. AT testing uses
polled USART registers rather than the scanline UART service. Video/audio/timer
register state and the previous interrupt-enable state are restored afterward.
LAN requests and controller scanning pause during each benchmark.

| Test | Measurement |
| --- | --- |
| `at` | Sixteen `AT`/`OK` round trips at runtime 115200 baud; min/max ticks, total ticks, samples and UART framing/overrun/parity flags |
| `spi` | One-second write/read comparison in bank 1 at `0xD000..0xD03F`; original bytes restored and checked |
| `sd` | Sequential reads of the 61,952-byte active ROM, including CRC computation; returns byte count and CRC32 |

AT and SPI use Timer1 divided by 8 (about 0.279 microseconds per tick at
28,636,363 Hz). SD uses division by 1024 (about 35.76 microseconds per tick),
allowing longer blocking card accesses. The timer is polled between operations;
multiple unobserved counter wraps cannot be recovered. SD driver waits are
bounded, but an external fault that stalls the CPU needs external recovery.
SPI byte counts include both writes and reads. SD timing includes CRC work,
not just raw SPI transfers. The SD CRC can be compared across repeated runs or
against `zlib.crc32(rom_bytes[:61952])` on the PC.

JSON reports raw timer ticks, divisor and CPU frequency. `rigctl.py` also derives
seconds, microseconds and throughput. Its `wall_seconds` is host-observed API
time and is separate from the AVR measurement. There are no emulator speed hints
in timing paths. Changing video settings or adding a debugger can affect results;
keep the same test/firmware/build when comparing hardware and emulation.

Controller X starts AT, L starts SPI, and R starts SD. Benchmarks are bounded;
controller input is unavailable while interrupts are disabled.

## Flash experimental ESP8266 firmware

Flashing is an asynchronous job. The AVR stays running while the ESP is in its
permanent ROM loader. LAN service disappears until the candidate boots, responds
to the required AT commands, joins Wi-Fi, and starts the API again.

Run:

```sh
python tools/rigctl.py 192.168.1.50 --output firmware-run.json flash factory.bin --offset 0
```

The image can be an arbitrary binary at a specified flash address; the offset
must be 4 KiB aligned and the erased range must fit the detected chip capacity.
Use a merged factory image when bootloader, partitions and application all need
changing. Images up to 4 MiB can be staged; ROM chip identification rejects a
different chip family before erase. A 1/2/4 MiB module is checked against its
actual capacity, independently of the staging capacity.

The upload and SD readback must match the supplied CRC32. Only then is a pending
job journal committed. The driver checks the staged CRC again, enters ROM mode,
identifies flash capacity, erases the requested range and sends acknowledged
1 KiB blocks at 115200 baud. It hardware-resets after the final ACK. The bare
ROM does not provide the stub's flash readback API: successful writing means
ROM ACKs, followed by AT/Wi-Fi/API recovery, not byte-for-byte flash readback.
This command does not install an esptool RAM stub.

A factory image may erase Wi-Fi settings and certificates. To keep LAN control
available after such an image, provide Wi-Fi for this AVR session:

```sh
python tools/rigctl.py 192.168.1.50 flash factory.bin --offset 0 --ssid MyNetwork
```

The PC asks for the password without echoing it. Open APs use `--open-network`.
Credentials are held in volatile SPI RAM, reapplied through AT after flashing,
and never returned by the API or included in result JSON. They do not survive
a power cycle. This initial profile accepts printable ASCII SSIDs/passwords.
An app-only update can retain the module's existing saved Wi-Fi instead.
Changing networks may require `--return-host NEW_IP`; the client also tries UDP
rediscovery by the original MAC ID while waiting for the API to return.

Candidates need the ESP-AT commands used in `network.c`: command-mode escape,
`SYSSTORE`, `UART_CUR`, `CIPMODE`, `CIPMUX`, passive receive, `CIFSR`, TCP server
and sending/closing sockets. Boot probing tries 9600, 115200, 57600, 38400, 19200
and 230400 baud. A candidate without those commands can still be written, but
it cannot restore this LAN control path. A retries AT/Wi-Fi locally. For an
interrupted write, press START to retry the staged image, or use
`retry-flash` if LAN control is available. Preserve the card and pending journal.
To replace a rejected candidate while LAN control still works,
run `discard-flash`; this clears its job metadata without changing ESP flash.
Use UNTool's ROM-loader recovery for firmware that cannot bring back the API.
An ISP remains an independent way to restore the AVR or its bootloader.

No known-good ESP firmware is embedded or automatically restored by this build.
It does not back up or restore erased NVS/certificate partitions. Those are
separate from temporary Wi-Fi settings and may need UNTool setup afterward.

## Update the rig

With Bootloader 5.0.6+ installed, run:

```sh
python tools/rigctl.py 192.168.1.50 update default/UN_TEST.UZE
```

The PC validates the complete package and sends only its active 61,952 bytes.
The AVR verifies target ID, AVR CRC, layout and transfer CRC before recording a
journal. It copies the staged AVR image in place, checks it again, clears the
journal and chainloads itself. The old AVR program continues running until
chainload. An interrupted installation is retried at startup from the intact
staging copy; it must finish before another job runs.

Every card image is exactly **4,319,232 bytes**:

| Absolute offset | Bytes | Use |
| --- | --- | --- |
| 0 | 61,952 | UZE header and fixed AVR program slot |
| 61,952 | 61,952 | Self-update staging |
| 123,904 | 512 | Self-update journal |
| 124,416 | 4,194,304 | Experimental firmware staging |
| 4,318,720 | 512 | Firmware job metadata/journal |

Both update paths overwrite allocated sectors and retain the file size/FAT
chain. Neither creates or resizes files. The UZE header declares the whole
reserved tail. Published packages have erased (`0xff`) staging areas. A build
refuses to overwrite an existing file with a journal present. Keep a clean PC
release separately from the card's working file, which accumulates test data.

## API v1

| Request | Result |
| --- | --- |
| `GET /v1/status` | Build, MAC/IP, write availability and last/current job |
| `GET /v1/results` | Same structured result, suitable for polling |
| `POST /v1/tests/at`, `/spi`, `/sd` | Queue one test; empty body, HTTP 202 |
| `POST /v1/update` | Self-update; 61,952-byte body and `X-Image-CRC32` |
| `POST /v1/firmware` | Raw firmware upload; body length, `X-Image-CRC32`, decimal `X-Flash-Offset` |
| `POST /v1/firmware/retry` | Retry a pending firmware job; empty body |
| `POST /v1/firmware/discard` | Forget a staged candidate; ESP flash is unchanged |
| `POST /v1/wifi` | Session settings: SSID length byte, password length byte, then both byte strings |

Mutating requests require an exact Content-Length; chunked bodies and Expect
are rejected. Headers are bounded to 1 KiB, individual lines to 95 characters.
Only one HTTP client/request is handled at a time. Tests return HTTP 202 before
execution. Do not interpret that as PASS; wait for the matching completed run.
Normal headers time out in ten seconds; uploads time out after 30 seconds without
data. Firmware uploads may take several minutes. The PC waits through the expected
offline period. If restoration fails, the AVR's local display remains the fallback.

`link_step` identifies baud probing (1), runtime settings/Wi-Fi (2), socket mode
(3), runtime baud (4), station IP (5), TCP server (6), or online (7).
`flash_phase` identifies staging verification (1), ROM sync (2), flash ID (3),
capacity (4), erase (5), data (6), completion journal (7), candidate boot (8),
or successful API restoration (9). These phases help distinguish a written
image from a candidate that can actually rejoin the control network.

This is a trusted-LAN development interface using HTTP. It has no remote login,
TLS, generic shell, or arbitrary memory endpoint. Browser Origin requests are
rejected. Do not forward its ports to the Internet. LAN clients can submit write
jobs without physical confirmation; only one job runs at a time. Discovery/status
reads do not expose Wi-Fi credentials.

## Build and checks

```sh
cd client-programs/UNTestRig/default
make UZEBOX_ROOT=/path/to/uzebox-master
make host-test
```

Uses the existing UNTool UART, SD bus adapter, mode-80 font and ESP ROM protocol;
there is no separate ESP firmware build. AVR GCC 7.3 is the validated compiler.
Python 3 prepares the fixed-size package and runs the PC tool/tests; no additional
Python packages are needed. Run `make clean` after changing kernel build flags.
Build guards check the 60 KiB AVR application limit, a 640-byte static SRAM
reserve and the linked SPI RAM timing guard. Runtime stack testing on physical
hardware remains necessary.

The optional emulator check runs the actual AVR ROM through the same HTTP API:

```sh
python tests/test_emulator.py --emulator /path/to/cuzebox.exe \
  --api-tools /path/to/cuzebox-ex/tools --output /path/to/evidence
```

It uses an isolated copied SD file and needs TCP 8080 free. It does not flash a
physical ESP. It checks functionality, not timing equivalence.

The default CUzeboxEX Timer1 implementation counts CPU cycles for any nonzero
clock selector instead of applying the selected prescaler (`cu_avr.c`, Timer1
hardware execution and TCNT1 reads). Consequently, `/8` and `/1024` converted
emulator times are incorrect; the SD case makes this especially visible. The
rig uses the actual hardware register settings and does not compensate for that
emulator behavior. For prescaled timing tests, build CUzeboxEX with
`FLAG_AVR_TIMER1_CLOCK=1`; `FLAG_AVR_GPIO=1` also enables the more complete digital
pin model. Both options default to zero. The enabled model passes the actual
AVR ROM's LAN API, AT/SPI/SD and video restoration checks, with divider timing
covered separately by emulator regressions. Absolute timing parity still needs
measurements on physical hardware.

Future parity cases can add bounded AT/custom UART scripts, richer
register/state observations and waveform comparisons while retaining this API
and raw tick format. JTAG/controller-port instrumentation is a separate adapter;
it is not required by this first LAN control path.

## Custom firmware measurements (build 3)

With the matching new custom firmware installed:

```sh
python tools/rigctl.py auto --output esp-before.json diagnostics
python tools/rigctl.py auto --output uart.json test uart
python tools/rigctl.py auto --output esp-after.json diagnostics
```

`diagnostics` queues binary page queries and exports decoded reset reason, retained fault,
UART error counters, microsecond worker/PA7 observations and Wi-Fi health. Missing
support or incomplete pages fail the job. GET /v1/diagnostics returns cached raw
pages; POST /v1/tests/diagnostics refreshes them. Unknown radio readings are null,
not zero. The report contains no credentials or SSIDs.

`test uart` enters binary mode through PA7, exchanges sixteen escaped echo frames,
pauses PA7 during each reply, checks the advertised tail bound, then exits to AT.
LAN polling pauses during the test. Timer1 /8 and polled UART run with IRQs off,
using the same restoration as the AT benchmark. min/max/sample_ticks cover only
round trips (including each deliberate 1 ms pause); total ticks also include
entry/exit. uart_tail is the largest received tail after pausing and uart_bound
is the limit advertised by the firmware. Framing/parity/overrun flags on the AVR
fail the test. Failure attempts EXIT and then resets/reconnects the ESP if needed,
with GPIO0 released. That reset clears the ESP's volatile diagnostic counters.

The emulator must implement these new AT/control operations to run the new jobs;
older emulator builds can continue running the existing AT/SPI/SD jobs. Timer1
prescaling and GPIO modeling must be enabled for valid timing comparisons.

Private fault firmware adds:

```sh
python tools/rigctl.py auto faults --seed 23 --every 10 --mask 9 --delay-ms 20
python tools/rigctl.py auto diagnostics
python tools/rigctl.py auto faults --every 0 --mask 0
```

Mask 1=drop, 2=duplicate, 4=corrupt authentication tag, 8=delay. These affect outgoing
custom UDP game traffic, not the LAN API or UART. Configure before launching a
match; these jobs do not launch games themselves. Settings survive a game-mode
exit but not an ESP reset. Diagnostic reports include fault counters when present.
Production firmware leaves out fault injection and rejects configuration. See
../../custom-firmware/HARDWARE_DIAGNOSTICS.md for wire layouts and limits.

## Physical SPI comparison (build 4)

The L-button SPI test now reports the original cycle-timed initialization and
independent SPIF-polled checks at CPU/2 (about 14.3 MHz) and CPU/4 (about 7.2 MHz).
Numbers are 1=pass, 0=mismatch, 2=transfer timeout. A failure in any check still
fails the test; the reference path never bypasses the original acceptance check.
The reference probes 34 locations including the same offset in both 64 KiB
banks, and restores sampled contents in reverse order. It is a sampled presence
and alias test, not an exhaustive RAM test. Timed failures show the original
bank/address, expected/read bytes and SPCR; polled mismatches show their address
and byte values. A later bulk-transfer benchmark can still fail after all three
initialization checks pass.

LAN startup now shows the active connection stage and baud search. Transparent
mode escape waits 65 frames before as well as after `+++`. These diagnostic
changes require updating only UN_TEST.UZE, not reflashing the ESP8266.

## Build 5 startup fixes

Both chip selects become inactive outputs before SD initialization, matching
MegaBomber. Baud switching consumes the ESP-AT SDK's old-speed OK before
reopening the AVR at 115200, then permits three AT verification attempts.
A failed baud transition now distinguishes a missing old-speed acknowledgment
from missing replies at the new speed. These fixes and the build 4 SPI diagnostics
have passed host regressions; hardware verification remains pending.

## Current hardware-emulator test profile

On this workspace, run `powershell -File tools/test_hardware_emulator.ps1`.
It selects `C:/cuzebox-dev-green-led/cuzebox-ex-main/cuzebox-hardware.exe`,
which is the separate native API build prepared with the optional Timer1-clock
and GPIO models (`FLAG_AVR_TIMER1_CLOCK=1`, `FLAG_AVR_GPIO=1`). The ordinary
`cuzebox.exe` and its defaults are not replaced. Override `-EmulatorRoot` to
point at another checkout containing this separately named build and API tools.

Each run saves the executable path, executable SHA-256, ROM SHA-256, API results
and a screenshot in a fresh evidence directory. Build 5 passes LAN startup,
discovery, AT, SPI and SD with this emulator. This remains functional emulation
evidence: it has not reproduced the physical all-FF RAM reads or the earlier
baud transition failure. It does not establish electrical/timing parity, and
new firmware-diagnostics/binary-echo jobs still require matching ESP emulation.

## UART baud comparison (build 6)

The normal LAN control rate stays 115200. The binary UART job now verifies 1024
sequence-tagged, escaped echo frames per run, with CRC/payload checks, hardware
UART error counting, timeouts and the existing PA7 pause/tail check. Temporary
baud changes use an old-speed acknowledgment; normal control baud is restored
afterward, with reset/reconnect recovery on failure. Existing test IDs remain
unchanged; the new matched/nominal jobs are 9 and 10.

Controller shortcuts: LEFT = 115200, Y = 223722, RIGHT = nominal 230400.
Alternatively run:

```
python tools/rigctl.py auto --output uart115200.json test uart --timeout 120
python tools/rigctl.py auto --output uart223722.json test uart223722 --timeout 120
python tools/rigctl.py auto --output uart230400.json test uart230400 --timeout 120
```

The 28,636,363 Hz AVR clock with U2X gives 115469.206 baud at UBRR=30,
and 223721.586 baud at UBRR=15. Therefore 223722 is the matched high-speed ESP
request; requesting 230400 gives the same AVR rate with -2.8986% error relative
to that ESP request. The PC result records requested/actual AVR rates, divisor,
and the requested echo count.

These jobs poll the UART with IRQs disabled; passing them does not validate
normal scanline-buffered reception or ROM flashing at the higher rate. The
current UART=2 mixer consumes at most one RX byte per scanline (~15.7k bytes/s),
while 223722 8N1 can deliver ~22.4k bytes/s. Faster defaults remain unapproved
until actual application transfers and repeated physical stress runs pass.

The PC client leaves 100 ms between consecutive HTTP connections to let the AVR
finish AT+CIPCLOSE before the ESP reuses that link ID. The tighter integration
run exposed a new connection being closed by the preceding request's delayed
close. This host pacing is outside the measured UART test intervals.

## Buffered high-speed UART (build 7)

The tools now select opt-in kernel UART=3: a fixed 66-cycle service drains up to
two hardware RX bytes per scanline, or services two TX slots while RX is idle.
The existing UART=1 and UART=2 instruction bodies are unchanged. The inline
mixer can use this service where its scanline budget allows; the silent tools
use the null mixer, which preserves sync edges and calls the same service after
the edge (73 additional cycles including CALL/RET). Other games are not changed.

Both tools now have a 256-byte RX ring (255 usable bytes). Hardware framing,
parity and overrun flags are sticky; software-ring overflow drops the newest
byte and sets bit 7 rather than making a full ring appear empty. The byte is
exported as uart_rx_faults and cleared by InitUartRxBuffer. A finite ring still
requires foreground draining or PA7 backpressure; UART=3 is half duplex and
continuous RX can defer TX.

Controller LEFT now runs the interrupt-enabled buffered 115200 test; Y runs
buffered 223722; RIGHT runs buffered nominal 230400. Each requests 1024 framed
echoes. Equivalent jobs are `uartbuffered`, `uartbuffered223722`, and
`uartbuffered230400` (IDs 11, 12, 13). Keep `--timeout 120` for these tests.
The older `uart`, `uart223722`, and `uart230400` jobs still test IRQ-off polling.
Buffered jobs use a coarse VSYNC clock without changing the kernel timer and
report irq_off=0; their timing is suitable for reliability/progress, not precise
microsecond RTT comparisons. Entry guards include an extra frame of margin.

The ESP's 80 MHz integer divider turns the 223722 request into about 224089.636
baud, approximately 0.1645% above the AVR's 223721.586 baud. Neither normal LAN
control nor UNTool flashing defaults have been raised from 115200.

The larger ring exposed LTO inlining that kept a 417-byte main frame allocated
while handling LAN requests. Keeping RigRunTest and RigNetwork out of line
reduced that frame to 50 bytes. The bootloader handoff also reuses the existing
sector workspace instead of placing another 512-byte sector on the stack.
Physical high-speed tests remain pending. The current emulator runs the normal
AT/SPI/SD regression but needs the firmware ECHO control to run new echo jobs.

Long UART tests stop the ESP TCP listener before entering binary mode and
restart the LAN connection afterward. This prevents result-polling connections
from filling the firmware's deferred AT-notification queue during the test.
Large HTTP/discovery routines are also kept out of line so their local buffers
do not accumulate in the permanent main/network stack frames.

## Build 9 physical-test follow-up

The physical build 7 fast test received its capability frame but rejected the
larger high-baud PA7 tail advertisement before sending an echo. UART tests now
reserve up to a complete encoded frame plus the shifter (55 bytes), which fits
the 256-byte ring, and validate the actual advertised bound during testing.
The subsequent physical baseline did not restore the API. Reconnect now runs
from the main loop after releasing the 224-byte test frame; its temporary Wi-Fi
configuration helper alone uses about 320 stack bytes. That helper is skipped
entirely when no temporary credentials were supplied. No physical high-baud
success is claimed until this corrected build has been tested.

## Automatic LAN reconnect (build 10)

Offline startup and connection failures retry automatically after 5, 10, 20,
then at most 30 seconds between completed attempts. Success resets the delay.
A requests an immediate attempt. SELECT disables automatic retries until A is
pressed. The scheduler does not reconnect while a test, firmware flash, ROM
install, or upload body is active. A test also respects an explicitly stopped
LAN connection when it finishes. The module is not repeatedly hardware-reset
by the retry loop.

Three failed AT polling commands or an observed WIFI DISCONNECT event clear
the stale online state and schedule recovery. The retry clock handles the
16-bit VSYNC counter wrap. Failed connection stages remain visible.


## Verified control-baud fallback (build 11)

LAN setup tries 115200, then 57600, then 9600, verifying AT replies at each
rate. Explicit UART stress jobs still fail when their requested rate fails;
recovering a slower control link never counts as a successful stress test.
The status screen shows the selected control baud. Tests restore that control
rate rather than assuming 115200.

Before changing socket mode, startup stops the old listener and closes all
multi-connection sockets (including discovery UDP link 4), then attempts the
single-connection cleanup. This handles sockets retained across ROM reloads.
Socket failures identify CIPMODE (31), CIPMUX (32), CIPDINFO (33), or
CIPRECVMODE (34). Build 10 automatic retry remains enabled.

An explicit UART command rejection leaves the current UART intact. When the
new rate does not answer, recovery probes the previous verified rate; if it
cannot recover that link, it returns to the attempted rate so the next lower
baud command can reach a module that changed speed despite losing replies.

Host regression covers stale sockets, warm reconnect, command rejection,
lost target replies, fallback to both slower rates, and explicit-test failure.
The AVR build and hardware-emulator functional checks pass. Physical baud
reliability remains to be measured on the console.


## ESP-AT socket-mode ordering (build 12)

The bundled ESP8266 AT core rejects every CIPMODE set when g_at_ipmux is
nonzero, including CIPMODE=0. After closing retained sockets, select CIPMUX=0,
set CIPMODE=0, then select CIPMUX=1 for the LAN server. Failure to enter single
connection mode is stage 35; stage 31 remains CIPMODE. The host model now
rejects CIPMODE in multiplexed mode and covers retained single and multiple
connection contexts. This fixes the physical build 11 stage-31 failure.


### Physical baseline, 2026-10-28

Build 12 completed buffered UART test 11 at requested 115200 baud (AVR actual
115469), interrupts enabled: 1024/1024 echoes, 34850 received bytes, zero data
errors and zero UART fault flags. Maximum observed PA7 tail was 8 bytes against
the firmware's advertised bound of 13. The LAN API returned at link stage 7.
This validates the echo/pause workload; it does not measure an uninterrupted
bulk receive stream. Evidence: build/socket-mode-order-20261028/
hardware-uartbuffered115200.json.

The subsequent buffered UART test 12 at requested 223722 baud also completed
1024/1024 echoes, 34850 bytes, zero data errors and zero UART fault flags.
Maximum observed PA7 tail was 19 bytes against the advertised bound of 24.
The LAN API returned at stage 7. Evidence:
build/socket-mode-order-20261028/hardware-uartbuffered223722.json.
The frame-clock pause workload quantizes each echo to about one frame and
therefore does not demonstrate a throughput speedup or sustained bulk transfer.


## Bulk buffered UART test

`tools/bulk_uart.py 192.168.0.11 --baud 223722 --output build/bulk223722.json`
sends a deterministic 256 KiB pattern over a retained PC-to-console TCP
connection. Use `--baud 115200` for the baseline. No inbound PC port or firmware
update is required. The POST `/v1/tests/bulk` or `/v1/tests/bulk223722` has an
empty body; after HTTP 202, send the raw pattern on that same socket.

Test IDs 14 and 15 use IRQ-on scanline UART reception with the full 128-line status display active, so the receiver must also tolerate the foreground drain gaps caused by rendering. Control request processing pauses while the accepted data socket and listener stay open. The PC sender avoids extra HTTP requests while sending. The AVR performs passive reads of
up to 1024 bytes, checks every byte, computes CRC32, checks sticky hardware and
ring overflow flags, restores the control baud and reconnects. A pass requires
262144 bytes, CRC32 `0f4ef0f6`, and zero errors. Reported throughput includes
AT command gaps between receive bursts and uses the frame clock. This measures
large continuous bursts, not one uninterrupted 256 KiB serial transmission.

Host tests cover socket retention, the complete stream/CRC, corruption,
truncation, oversized lengths, a stalled sender and sticky RX overflow.
The existing emulator regression covers startup/API/AT/SPI/SD; physical bulk
results are recorded separately under build/bulk-uart-20261028/.

The eMeet Nova camera can be captured once with `tools/capture_screen.ps1`.
Press B to show the rig's status before capture when it has blanked.


Build 15 removes the 80-byte local message buffer from the HTTP reply path,
writing directly to the shared response workspace. The nested upload/POST
acknowledgment path uses less stack. `tests/test_emulator.py --upload` also
exercises a complete ROM upload and its final acknowledgment. The physical
build-14 upload stalled on build 13; this was not a UART bulk-test result.

The build-15 complete-upload emulator check passes with the fixture paced at
256 bytes per 150 ms. An unpaced host send overfills this emulator's passive
TCP queue and loses the HTTP prefix (the first AVR data read contains ROM
body bytes). This is recorded as an emulator limitation, not a physical UART
failure. The physical bulk benchmark intentionally remains unpaced.


## HTTP reliability diagnostics (build 16)

Build 16 preserves unsolicited socket events, including partial lines that
span AT commands. It parses events ahead of passive-read data instead of
blindly flushing them. Connection generations prevent a delayed CIPCLOSE from
closing a replacement connection using the same link ID. Closed/replaced
incomplete requests are retired before parsing a new request.

Status adds persistent `net_poll_failures`, `net_read_failures`, and
`net_uart_faults`. These distinguish failed CIPRECVLEN polling, malformed or
timed-out passive reads, and sticky UART framing/overrun/ring overflow flags.
Counters survive automatic reconnects within the same run.

Host regression includes peer-close/reconnect before SEND OK and a CONNECT
notification split across an AT-command boundary. A full emulator upload with
free-SRAM canaries is used to validate stack clearance. In the earlier build14
upload the first free byte above globals was touched; build15's direct-to-
workspace reply formatter left 107 bytes untouched in the matching check.
Physical HTTP timeouts remained on build15, so that stack fix alone was not
reported as a complete reliability fix.


Build 17 adds `/v1/bulk-error` with `stage`, `offset`, `expected`, and `actual`.
For a failed bulk job, min/max timing slots hold the failure offset/encoding;
use the explicit endpoint rather than interpreting those slots as timings.
The physical prefix timeout at byte 95040 had CRC `5511d651`, exactly matching
all 95040 expected bytes. It was not classified as UART data corruption.
Build 18 polls passive receive availability before each large read and waits
for temporary TCP-window gaps instead of immediately requesting empty data.
The host model includes empty-window-then-refill and stuck-empty cases.

The major control-LAN reliability change is runtime `AT+SLEEP=0` during setup.
On the physical ESP, RSSI stayed -65 dBm and its boot count stayed 1 while
power_save changed from 1 to 0. Before: 90-100% ping loss and frequent HTTP
timeouts. After: 10/10 pings at 2-8 ms and 5/5 API replies at 133-147 ms, with
zero AVR poll/read/UART error counters. This does not require an ESP reflash.


Build 21 captures the four bytes after a mismatch in `/v1/bulk-error` as
`after_hex`. For stage 6 only, the raw result CRC slot contains those four
capture bytes; successful tests still use the ordinary payload CRC32. A bulk
data failure preserves the ESP if its AT link and control baud were recovered,
so firmware Wi-Fi diagnostics survive the test.

Physical control reliability is improved: final build21 API sequence passed
20/20 requests with zero AVR poll/read/UART fault counters, and several normal
self-updates completed in approximately 20 seconds without manual resets.
Sustained bulk reception is NOT validated: tests still produced Wi-Fi
reconnects and timeouts, plus an earlier transient mismatch. The ESP boot count
stayed unchanged across a failed build21 trial while Wi-Fi disconnects rose
5 to 7 and connections 2 to 3. An idle follow-up added no disconnects and
passed 15/15 pings. The cause of these load-related disconnects remains open.
Evidence and the next RF comparison are in build/http-reliability-20261028/.

Moving the console closer improved RSSI from approximately -65 to -35 dBm.
The same build21/115200 test still stopped at 138240 valid bytes; ESP Wi-Fi
disconnects increased from 3 to 4 with reason 200 (beacon timeout), while the
boot count remained 1 and UART fault counters remained zero. A paced 6000 B/s
repeat with no result connections until 60 seconds also failed: 184320 valid
bytes, stage 9. Strong signal and reduced source rate did not resolve it.
The SDK UART write implementation waits on RTOS queues/semaphores; inspection
did not establish a long interrupt-disabled transmit loop as the cause.

The bulk host tool supports `--rate` for load isolation and defaults to a
60-second `--poll-delay`, keeping HTTP queries out of the measured transfer.
One earlier mismatch captured `GET /`: after a connection drops, a reused
socket ID can make build21 consume a new HTTP request as bulk data. This is
a test-diagnostic limitation; the isolated run above still timed out without
such control traffic. ESP firmware and the installed AVR image are unchanged.

Build 22 adds retryable firmware staging for links that cannot sustain a whole
image upload. `tools/flash_chunked.py HOST APP.bin --offset 0x10000 --output
REPORT.json` uses verified 4 KiB chunks. Use the application's packaged flash
offset. The descriptor and contiguous progress live in the SD metadata sector;
there is no added static AVR RAM. Lost acknowledgements can replay a chunk,
and an AVR restart can resume the same size/destination/CRC image. A partial
stage cannot be flashed. Commit rereads and verifies the entire image before
creating the existing pending-flash journal. The original single-request API
and its retry/discard operations remain available.

The staging API uses POST `/v1/firmware/begin` with three little-endian uint32
values (size, destination, image CRC32), POST `/v1/firmware/chunk` with
`X-Image-CRC32` for that chunk and `X-Flash-Offset` for its byte offset in the
staged image, GET `/v1/firmware/stage`, and an empty POST
`/v1/firmware/commit`. Chunk offsets are sector aligned; only the final chunk
may have a partial sector. Begin/chunk acknowledgements do not erase ESP flash.
Host regressions cover CRC rejection, restart/resume, lost-ACK replay, gaps,
whole-image corruption and the commit gate. Build 22 uses 58,612 flash bytes
and 3,451 static SRAM bytes, leaving the same 645-byte linked headroom.

Physical experiment results: build22 staged all 868384 candidate bytes in 213
chunks, automatically recovered one connection reset, and completed flashing
with phase 9 and no UART errors. ESP build 805b233a then booted with the latest
workspace services preserved. Its protected clock produced bounded service
measurements, but the lifetime awake policy did not fix continuous reception:
the 115200 test stopped at 156960 valid bytes with Wi-Fi disconnects and zero
UART faults. Maximum measured worker gap was 11893 us. Five final API requests
passed. The official package was not replaced; evidence and rollback images
are in ../../custom-firmware/build/lan-reliability-20261028/.

Build 23 records exact AT reply bytes and per-byte Timer1 timestamps. Run
`py tools/at_profile.py 192.168.0.11 --output build/my-profile --samples 32
--sleep 0 1` (one shell command). Repeat with `--echo 1` to include command
echo. Use `--command AT` to select individual supported commands. The tool
stages a validated capture plan in the firmware SD staging area, discards
its flash eligibility, runs the capture, and retrieves raw sectors through
GET `/v1/capture/<sector>`. Do not stage a firmware update concurrently.
Every capture restores echo off, sleep off, and the LAN listener.

Capture timing runs with interrupts off and polled UART at the verified
115200 control baud. Raw replies and timestamps go to SPI RAM; SD writes
occur after timing ends. JSON retains raw hex, escaped strings, first-byte
and completion latency, inter-byte gaps, and observed minimum/maximum and
percentiles. Echo bytes are retained but excluded from first-reply latency.
Timeout, truncation, UART fault, and unsolicited-input flags exclude samples
from the valid summary. These are UART-register observations with polling
quantization, not logic-analyzer edges or guaranteed worst-case bounds.
Sleep 1 means modem/RF sleep; CPU light sleep 2 is not tested.

The physical 2026-10-28 reference is in `build/at-profile-20261028/`:
512 main captures plus 32 echo captures, ESP build 805b233a. Build 23 uses
61,172 flash bytes and 3,451 static SRAM bytes (645 bytes linked headroom).
The emulator test fixture must use `SpiRamPagesMode=3` for 128 KiB; mode 2
silently aliases capture storage. Its SPI probe now checks address 1 too.

`tools/compare_at_profiles.py HARDWARE_DIR EMULATOR_DIR --output REPORT.json`
compares exact strings and timing ranges, keeping echo modes separate. It
also compares every byte timestamp with the closest matching physical trace;
`nearest_observed_timeline` reports the maximum absolute timestamp difference
for each native sample. This detects wrong internal pauses even when the
first byte and reply bytes match. A close trace fit does not establish that
the model covers every physical delay. Independent validation captures are
kept separate from the calibration input.

The startup-query extension captures SYSSTORE?, CWMODE?, CWSTATE?, UART_DEF?,
CIPMODE?, CIPDINFO?, CIPRECVLEN? and CIPSERVERMAXCONN? in both sleep modes.
The calibration generator accepts additional complete capture directories
with `--additional PATH`. The startup fixture contains 800 physical
observations across 36 command/sleep/echo cases; the baud/TCP extension
contains 948 observations across 56 cases. Query responses keep their
command-specific formatting: CIPDINFO? uses textual booleans with one CRLF
before OK, and RTOS CIPRECVLEN? includes explicit zero fields. The comparison
report separates raw-byte equality from comparisons that normalize variable
SSID or ping RTT fields; it retains the original bytes.

Build 24 supports `at_profile.py --baud` at 9600, 57600, 115200, 223722 or
230400. It verifies the selected rate before capture and restores control
to 115200 afterward. The capture plan stores requested baud at byte 20;
legacy all-FF plans use the existing control rate. No static RAM was added.
It also accepts link-0 TCP CIPSTART commands and closes each test connection,
including after a capture timeout. `tools/at_tcp_peer.py` provides a local
listener that sends no data and holds sockets until the module closes them.
`tools/at_matrix.py` runs sequential baud or TCP groups. Do not run two
hardware capture jobs concurrently. Baud-change ACK timing, cold boot and
CPU light sleep still require separate instrumentation.

Results in `build/at-network-20261029/` include 144 valid primary hardware
captures at 9600/57600/223722, plus short TCP setup/refusal checks. The
230400 attempt lost the LAN API; it is not a passing result. UART capture
results must be distinguished from restoration of the control connection.
The native trial fixed Winsock connection-failure notification handling and
removes synthetic 50–249 ms connection delay in capture-profile builds;
actual host connection completion is still required. Windows refusal timing
remains much slower than the measured ESP loopback refusal.

Build 27 adds short-reply capture using the existing 512-byte AVR workspace
when SPI RAM is unavailable. It keeps up to 64 reply bytes and every received
byte timestamp, plus the first transmit-write and TX-complete observations.
`UNATREC2` headers record one TX observation at offset 16; host JSON explicitly
reports `capture_backend=avr_workspace` and `tx_observation_count=1`. No
unobserved TX byte times are fabricated. The original 400-byte SPI capture
and its full TX timestamps remain available when RAM passes initialization.
Both formats retain the same five-sector record stride; workspace records
write only the header and first timing sector. Overflow is flagged.

GET `/v1/spi` exposes cached timed/fast/slow probe results and the polled
failure address/expected/actual values. The polled test now attempts the
SRAM's reset-I/O command before probing; on the current physical console it
still reads 0xFF at both speeds. That issue remains unresolved, while UART
capture can proceed using the workspace. The reset did restore the LAN API;
the retained SD record was the earlier 223722 GMR capture, with no completed
230400 record recovered.

Fixed progress messages were moved to program memory to make room while
preserving the existing features. Build 27 uses 61,424/61,440 flash bytes and
3,191 static SRAM bytes, leaving 905 linked bytes. Current firmware capture
results and this recovery follow-up are documented in
`build/at-network-20261029/RECOVERY.md`.

The TCP profile now anchors internal response pauses to the actual first
reply frame, rather than letting them expire while a host connection is
still pending. The existing serialized delay queue holds these relative
entries. Comparison reports separate absolute observation-time error from
`worst_relative_shape_us`, which removes only the first-byte offset to check
byte pacing and internal gaps independently. This does not turn a slow host
connection or refusal into a passing absolute-latency comparison.


## Fixed-wiring ISP bench (2026-11-17)

`tools/build_isp_bench.py --uzebox /path/to/uzebox-master --cc /path/to/avr-gcc`
builds `bench-isp/UN_TEST.UZE`, a single padded package with its concatenated
staging dependency. The current ISP profile reports build 2811 and `writes_enabled: 0` (the archived initial baseline was build 2801).
It bypasses all SD storage operations, including recovery of old install/flash
journals, so transport measurements cannot resume an unrelated card update.
Normal builds retain the storage and update features. The bench file keeps the
normal layout but does not need to be installed on the card.

Use BootloaderUzenet's `tools/hardware/avr_session.py deploy ROM SESSION_DIR`
for this specific ATmega644 bench. It backs up and verifies the original AVR,
retains its bootloader in the temporary image, and changes only BOOTRST to run
the diagnostic. `restore SESSION_DIR` performs a normal ESP reset and restores
and verifies the original flash, EEPROM and fuses. Neither operation flashes
ESP firmware. The active-session marker and archived package identify what is
actually installed; do not treat a source rebuild as deployment.

LAN discovery now binds local UDP port 33333. The installed ESP answers the
configured remote port, even when the request originated from an ephemeral
port. Physical UART capture showed a valid nonce-matched response that the old
host socket never received; the fixed-port host listener discovers the rig.
Run one discovery listener per host at a time.

Current evidence is in BootloaderUzenet's
`default/hardware-20261117/lan-rig-1/`. Consult its results and session manifest
for completed tests and restoration state. Use the measured channel map in
`tools/hardware/remote-bench.txt`; the physical MCU has UART0 only, and PA7 is
not directly connected to an instrument.

The optional `--bulk-block 4096` builds `bench-isp-4k/UN_TEST.UZE` as build 2812 (the archived initial 4 KiB comparison was build 2802).
It requests up to 4096 bytes per passive TCP read, draining the same 256-byte
UART ring while the full display runs. Its status adds `bulk_block_max`, which
the bulk host tool records. This is a test parameter, not an extra AVR buffer.
Default builds continue to request 1024 bytes. Both limits run the corruption,
truncation, oversized-read, empty-window and overflow host regressions. The
storage-capable standard build still fits at 61,388 bytes with GCC 7.3.


## Measured CRC32 optimization (build 28)

The equivalent saved-low-bit CRC32 loop avoids GCC 7.3's 32-bit conditional
intermediates. On the physical ATmega644, the original loop overflowed the
256-byte receive ring at byte 1100 of a 298295-baud bulk test. Independent UART
capture verified all 4096 bytes sent by the ESP, isolating this as AVR receive
processing pressure. With the optimized loop, the same 128-line display and
4 KiB passive requests completed three 256 KiB transfers in 11.883, 10.767 and
11.100 seconds, CRC32 0f4ef0f6, no UART faults or added Wi-Fi disconnects.
Median throughput is 23.6 kB/s, compared with 15.3 kB/s for the original 1 KiB,
223722-baud baseline. This is not a qualification of longer game renderers,
audio mixing, or BL6's separate high-baud loading protocol.

The normal build now uses the faster CRC and reports build 28. It retains all
features and fits at 61,388 bytes with 907 bytes of linked SRAM headroom; the
whole-image size is unchanged because alignment absorbs the function saving.
RigCrc itself shrank from 116 to 66 bytes and saves six fewer registers.
Normal/bench CRC tests cover ROM identity, uploads, journals and flash staging.

The physically tested single-file experiment can be rebuilt using:

```
python3 tools/build_isp_bench.py --uzebox /path/to/uzebox-master --cc /path/to/avr-gcc --bulk-block 4096 --fast-baud --fast-crc
```

This produces `bench-isp-crc/UN_TEST.UZE`, build 2804. `bulk_uart.py --baud
298295` selects its extra endpoint. The `--fast-baud` variant without
`--fast-crc` deliberately retains the old checksum as build 2803 for comparison;
it is the failing baseline, not the preferred package. Ordinary bench profiles
now use the optimized CRC as builds 2811/2812. Archived 2801/2802 packages remain
unchanged in the measurement sessions. All deployable artifacts are one padded
UZE with concatenated dependencies; only that file is needed for deployment.

The two 115200 bulk trials still hit Wi-Fi disconnects with valid received
prefixes. Also, the ESP's final service-work diagnostic reported 4294966397 us
while uptime was only 496736 ms; retain this as an invalid duration / possible
clock-subtraction underflow, not a measured stall. AVR/wire throughput evidence
is independent. Source inspection found the pinned ESP8266 SDK's microsecond
clock reads a shared time base and cycle counter without a critical section;
causation and a physical clock fix remain follow-up work.


## Corrected null-mixer video timing (build 29)

New standard builds use `TIMING=corrected`: a 56-cycle initial null-mixer wait,
a 143-cycle equalization body, and a local assembly wrapper that preserves
four-cycle CALL instructions in the video core. Link relaxation remains enabled
elsewhere. The linked instruction check covers every UART path (66 cycles),
mixer phase budgets, sync edge offsets and video entry calls.

On the fixed ATmega644 bench, the previous rendered-line period was about
63.731 us versus 63.557 us in blank lines. The corrected GCC 7.3 image measured
63.557 us in rendered lines, and normal sync-low changed from 4.924 to 4.749 us.
The archived GCC 7.3 baseline reproduces byte-for-byte. Corrected/uncorrected
bench images are both 51,052 bytes; the standard storage-capable build remains
61,388 bytes with 3,189 bytes of static SRAM. There is no net flash growth.

Two 256 KiB GCC 7.3 corrected-bench transfers passed at 298295 baud: independent
wire rates 25,363 and 26,212 B/s, full CRC32 0f4ef0f6, no framing faults or added
ESP UART/Wi-Fi faults. Both simultaneous CH1/CH2 snapshots contain verified
payload and corrected sync. These bounded passes do not resolve the intermittent
Wi-Fi beacon failures in adjacent runs. Audio, picture pixels and full games
remain unqualified. See BootloaderUzenet/default/hardware-20261117/lan-timing-gcc7-1.

Use a clean build when switching timing/compiler settings. The standard target
now packages its reserved staging/journal payload through packrom `dependency=`;
only the complete padded `UN_TEST.UZE` is deployed. The new checked standard
artifact is in `bench-normal-timing/UN_TEST.UZE`; it was built and validated,
not installed on the physical SD card. Existing SD files remain unchanged.

The preferred storage-disabled timing experiment is:

```
python3 tools/build_isp_bench.py --uzebox /path/to/uzebox-master --cc /path/to/avr-gcc-7.3 --bulk-block 4096 --fast-baud --fast-crc --timing-guard
```

The builder records compiler/flags and ELF/UZE hashes in `build-manifest.json`.
`--build-dir bench-comparison-name` keeps compiler comparisons separate. Omitting
`--timing-guard` retains the historical bench timing for reproduction; its linked
mixer-body check intentionally fails (214 actual cycles versus 208 declared).
Standard builds must not use `TIMING=legacy` except for a deliberate comparison.

The Linux bulk host now records TCP_INFO queue/window/retransmission diagnostics.
The decoder is tested against the installed Linux C ABI and a live loopback
socket. Counters include HTTP setup; queued/sent bytes are not evidence of AVR
receipt. Use AVR CRC and independent wire capture for completed transfer claims.


## Buffered pause accounting and inline bench (build 30)

Build 30 fixes the buffered binary UART diagnostic: bytes present in the
software RX queue before PA7 is released are excluded from the pause-tail
count. The queue snapshot and PA7 edge are atomic. Buffered mode reserves two
additional AVR hardware FIFO bytes; polled mode retains its strict limit.
Without a PA7 probe this is a conservative receiver-side check, not a physical
measurement of the ESP's pause tail. Host tests still reject corruption,
timeouts and a real excessive tail. The normal storage build remains 61,388
program bytes with 3,189 bytes static SRAM (GCC 7.3), packaged as one padded
`UN_TEST.UZE`. The checked artifact is `bench-normal-build30/UN_TEST.UZE`;
it has not been installed on the physical SD card.

The ISP-only `--inline-mixer --video-control` profile exercises three wave
channels and one noise channel, and permits `/v1/video/224` in addition to
8/128. Mode 80 wraps its existing VRAM rows. Linked verification checks every
UART path and inline mixer branch; the five video CALLs remain four cycles.
PWM register variation is observed, but the bench has no audio or pixel probe.

On hardware, two 1,024-exchange tests at 223722 baud passed with 224 rendered
lines, active inline audio and zero AVR/ESP UART errors or Wi-Fi disconnects
within these trials. Independent capture validates all 2,048 escaped request/
reply pairs. Median physical transaction time is 4.703 ms including deliberate
PA7 pauses; this is not server RTT. Simultaneous scope records verify reply
CRC and normal sync (63.56 us line, 4.76 us low).

Continuous 4096-byte passive responses overflow the software receive ring at
224 lines, including at 115200 baud. Pacing TCP at 8000 B/s also fails because
it can accumulate a 2048-byte UART burst. This is a CRC-heavy diagnostic workload,
not a universal game baud limit. The separate 128-line inline test passes the
full 256 KiB at 298295 baud (26.2 kB/s payload), but the broader diagnostic
interval still contains Wi-Fi disconnects. Wi-Fi reliability remains unresolved.

To compare smaller bursts without changing the normal firmware:

```
python3 tools/build_isp_bench.py --uzebox /path/to/uzebox-master --cc /path/to/avr-gcc-7.3 --bulk-block 128 --fast-baud --fast-crc --timing-guard --video-control --inline-mixer --build-dir bench-inline-small
```

This is storage-disabled rig 2810; the 4096-byte inline variant is 2809.
Use their build manifests and full CRC/wire results, not baud alone, to compare
throughput. Hardware evidence and recovery checks are retained in
`BootloaderUzenet/default/hardware-20261117/lan-inline-*`.


## Cached passive-read experiment (ISP build 2814)

The `--cached-reads` option requires `--inline-mixer --video-control` and
the timing/CRC guards. The fixed profile uses `--bulk-block 128`; the separate
read-window profile below permits a maximum of 192. It remembers the
ESP's reported available-byte count and queries again once that count is spent.
The count is a lower bound while TCP continues receiving: subtraction saturates
at zero when a valid reply contains newer arrivals. Every response still has
the fixed 128-byte maximum, pattern comparison, CRC32 and overflow checks.
Normal storage firmware retains its existing transport defaults.

```
python3 tools/build_isp_bench.py --uzebox /path/to/uzebox-master --cc /path/to/avr-gcc-7.3 --bulk-block 128 --fast-baud --fast-crc --timing-guard --video-control --inline-mixer --cached-reads --build-dir bench-inline-cached-fixed
```

This produces one padded `UN_TEST.UZE`, program 52,980 bytes, static SRAM 3,088
bytes (two more than the uncached inline profile). Unchanged net program size
reflects this linked layout; it is not a universal zero-flash-cost guarantee.
The earlier archived build 2813 incorrectly treated the snapshot as an upper
bound and stopped on valid incoming data; it is retained as a negative control.
The host suite covers those arrivals, cache exhaustion, delayed data, corruption,
oversized replies, timeouts and RX overflow.

Hardware verification: two complete 256 KiB transfers at 298295 baud with
224 rendered lines and active inline mixing pass at 7483.84 / 7480.23 B/s,
versus 3842.82 / 3843.74 B/s without the cache (1.947x mean gain). AVR and
independent wire CRC32 match, with zero UART errors; simultaneous scope records
verify payload and clean sync. Read period drops from 33.307 to 16.654 ms.
No Wi-Fi disconnects were added in these two trials, but separate runs still
reproduce Wi-Fi failure. General game traffic, sustained push flow control and
BL6 specialized loading rates remain separate qualifications. Original AVR,
EEPROM/fuses and BL5 were restored and verified; no SD writes occurred.
See `BootloaderUzenet/default/hardware-20261117/inline-qualification/summary.txt`
and the retained per-session records for limits and source hashes.


## Read-window and tagged-client experiments (ISP builds 2815/2816)

`--read-window --bulk-block 192` adds a runtime choice of 128/160/192-byte
bounded passive reads to the cached inline profile. GET `/v1/bulk/window`
returns `maximum` and `requested`; an empty POST to `/v1/bulk/window/128`,
`/160` or `/192` selects the next job's window. Invalid inputs return 400 and
changes during a running job return 409. It retains short-final-block handling,
CRC/pattern verification, saturating cached counts and overflow rejection.

```
python3 tools/build_isp_bench.py --uzebox /path/to/uzebox-master --cc /path/to/avr-gcc-7.3 --bulk-block 192 --fast-baud --fast-crc --timing-guard --video-control --inline-mixer --cached-reads --read-window --build-dir bench-inline-window
```

The same-boot 128/160/192/128 comparison passed all four 256 KiB transfers
with 224 rendered lines and active inline mixing at 298295 baud. Payload
rates were 7.484/4.740/5.648/7.477 kB/s (decimal). The larger responses cost
an extra frame to process in this CRC-heavy workload. 128 is the fastest of
these tested sizes; the exact intermediate optimum remains unmeasured.

`--endpoint-client` instead exercises the actual native AVR minimal tagged
client (`un_minimal_avr.S`) with the HSYNC TX queue and buffered RX. Host tests
use its C counterpart. POST `/v1/tests/endpoint223722` with an empty body, or
`rigctl.py HOST test endpoint223722`, runs 1024 alternating SERVICE_INFO and
NET_STATUS transactions. Every 16th initial reply is validated then discarded;
`um_retry` must preserve the original tag/body and receive an identical cached
reply. This gives 64 retries and four tag wraps. It sends no START/JOIN and
changes no saved ESP profile. Host fault cases reject bad CRC/tag, changed
cached replies and timeouts, then exercise exit/release cleanup.

```
python3 tools/build_isp_bench.py --uzebox /path/to/uzebox-master --cc /path/to/avr-gcc-7.3 --bulk-block 128 --fast-baud --fast-crc --timing-guard --video-control --inline-mixer --cached-reads --endpoint-client --build-dir bench-inline-endpoint
```

Two physical runs passed all 2048 unique transactions and 128 deliberate
retries with independent request/reply decoding, zero CRC/framing/protocol
errors and eight tag wraps. Median local wire transaction times were about
1.58 ms for SERVICE_INFO and 2.76 ms for NET_STATUS. These are request-start
to reply-end UART times, not network RTT. Simultaneous scope captures verified
33/29 replies and zero unexpected sync periods; observed line jitter was
nonzero. Pixels and audible output are not measured. With only one small
reply outstanding, this does not qualify sustained push or PA7 pause latency.

Both opt-in profiles use 53,492 program bytes and 3,088 static SRAM with
GCC 7.3. Each produces one padded `UN_TEST.UZE` with its concatenated payload.
The normal build30 package remains byte-identical; no SD writes or standard
transport-default changes occurred. Both physical sessions restored and
verified original AVR flash, EEPROM, fuses and BL5, then reset the ESP normally.
No new Wi-Fi drops occurred in these six trials; the earlier reproduced
Wi-Fi disconnect remains unresolved. Host ASan/UBSan suites and 49 hardware-tool
tests pass. Captures, sources, hashes and limits are in
`BootloaderUzenet/default/hardware-20261117/window-endpoint-qualification/`.


## ISR PA7 backpressure experiment (ISP build 2817)

Add `--flow-control` to the `--endpoint-client` build command above, with
`--build-dir bench-inline-flow`. The single padded `UN_TEST.UZE` retains its
concatenated payload. This option enables `UART3_PA7_FLOW` and a 16-cycle
constant-time pause check after the two HSYNC RX slots. It adds 36 code bytes
and one threshold byte for the pause mechanism itself; the larger diagnostic
includes other test code. The four-channel inline mixer budgets become
226/226/225 cycles, and mode 80 allows 230 HSYNC cycles. Compile guards reject
incompatible budgets/mixers. Linked instruction checks cover every queue-wrap,
enable and pin state. Default builds omit this feature entirely.

`uart_rx_pause_level=0` disables pin changes. A nonzero value causes the ISR
to release PA7 once unread bytes reach the threshold; it never drives high or
resumes. Foreground must hold PORTA7 low, arm only after custom-mode entry,
resume after draining, and disarm before exit/reset. Allow one byte of threshold
overshoot for the two RX slots, in addition to negotiated ESP tail and AVR
hardware receive reserves. Ordinary stock AT traffic has no PA7 contract.

POST `/v1/tests/flow223722` (empty body), or `rigctl.py HOST test flow223722`,
exercises 128 escaped 24-byte ECHO payloads at 223722 baud with video and mixing
active. It keeps the physical 256-byte AT-control ring but enforces a logical
31-byte capacity with threshold four. The test accepts only an ESP tail bound
of at most 24, reserving two hardware bytes and the one-byte ISR overshoot.
Foreground waits two frames before draining each fragment and another frame
while still paused. The first fragment must be incomplete; resumption must
produce the exact remaining bytes and CRC. GET `/v1/flow` exposes peak queued
bytes after these stalls, stop count and armed state. Cleanup disarms the ISR.

The host suite rejects excess occupancy, a leaking pause, changed payload and
missing remainder. Hardware runner `lan_inline_check.py --profile flow`
retains all 128 request/reply pairs and requires a visible pause within each
reply, plus simultaneous scope sync checks. PA7 is unprobed: UART gaps are not
GPIO-edge or physical-tail latency measurements. This test is a prerequisite
for sustained push qualification, not proof of full game networking or maximum
throughput. Evidence and recovery records are under
`BootloaderUzenet/default/hardware-20261117/flow-qualification/`.


Local Room game workload (experimental rig 2820)
----------------------------------------------
The --game-client option extends --endpoint-client --flow-control and keeps
storage writes disabled. It uses one padded UN_TEST.UZE with dependency payload.
Build with GCC 7.3 and the existing cached, 128-byte inline profile:

  python3 tools/build_isp_bench.py --uzebox /home/datastream/dev/uzebox-master \
    --cc /home/datastream/.local/share/joust-dev/avr/bin/avr-gcc \
    --bulk-block 128 --fast-baud --fast-crc --timing-guard --video-control \
    --inline-mixer --cached-reads --endpoint-client --flow-control --game-client

POST /v1/tests/game223722 runs 600 deterministic two-seat frames; gamepush223722
also grants encoded-byte push credits and verifies asynchronous remote inputs.
GET /v1/game reports frames, pushes, WAITs, retries, stage/status, local seat and
remaining credit. Both use actual native tagged requests, HSYNC TX/RX, 224 lines
when selected, and ISR PA7 pause at 228 queued bytes. The physical ring is 256
bytes; reserve is 24 advertised ESP-tail + 2 AVR hardware + 1 overshoot byte.
No additional firmware support is required on installed ESP build c1cd6c33.

The bench opens a volatile TLS connection to 192.168.0.10:33334, presents the
ESP's existing client certificate, then STARTs HWNET001 room 0x2871, compatibility
1, two seats, width 2, zero input delay/rollback and redundant UDP. SYSSTORE=0
prevents setup writes; cleanup exits binary/transparent mode and returns to the
control server. No private key is read, no certificate is provisioned and no
ESP firmware flash occurs. The local Room substitutes the Identity test hook;
this is not a test of production Identity authentication or server trust.

BootloaderUzenet/tools/hardware/game_peer.py compiles the real Room and portable
endpoint backend, uses temporary host-only TLS certificates and restricts its
accept wrapper to the bench ESP and loopback. One software opponent exercises
real authenticated UDP relay traffic, without a direct pair offer. Its own
600-frame pad/hash check is separate from the AVR's checks. BARRIER then CANCEL
finish the match; automatic AVR/EEPROM/fuse restoration is owned by
lan_game_check.py through the established transient-service runner.

ASan/UBSan tests exercise WAIT, pushed input, identical-tag cached retry and
reject incorrect data/backend error. Independent analyzer checks validate all
600 inputs, tag order/wrap, credits, cancellation and CRC framing; scope checks
matching game replies alongside sync. Timing includes local relay, Wi-Fi, AVR
foreground/rendering and explicit per-frame waits; it is not isolated network
RTT or a maximum achievable game rate. Pixels/audio and the PA7 edge are not
probed. Hardware outcomes are recorded in measurement-plan.txt after the run.


Physical game-path qualification, 2026-11-17
------------------------------------------
ESP 121d1742 fixes a real timestamp-ordering bug: an incoming UDP packet could
be stamped after the worker's old timeout clock, immediately ending the match.
The prior firmware failed at frame 10; its bridge regression fails before the
fix and passes afterward. Application-only update, MD5/build and exact UART
command/data audit passed, retaining the verified c1cd6c33 rollback on SD.

lan-game-15 passes both 600-frame poll/push workloads at 223722 baud, 224 lines
and active inline mixing. Independent UART, AVR and host-peer hashes agree
(96ea0610), final barrier/CANCEL/EXIT pass, and there are zero CRC/framing
faults or transaction retries. Push mode independently verifies 599 input
notifications and all 48 credit grants. Both modes have a same-boot comparison
with zero new Wi-Fi disconnects/UART faults. The paired scope records contain
10 and 9 valid RUN replies and no unexpected HSYNC periods (63.56 us median).

The games take 18.135/18.150 seconds for 600 frames. This roughly 33-FPS
explicit-WAIT baseline is not the maximum game rate: AVR waits a full VSync on
WAIT, and the host peer retries on a 17-ms schedule. Next compare existing
UM_DEFER and bounded input delay, with exact delayed-input/hash validation.
UART transaction medians are 2.359/2.340 ms, including local endpoint/relay/
Wi-Fi/AVR scheduling; these are not isolated Internet RTTs.

lan-game-14 passed both full UART exchanges, but its scope snapshots caught
START/POLL only. The later-trigger repeat was required for the combined pass.
PA7 itself, pixels/audio, direct UDP and longer-term Wi-Fi reliability remain
open. The separate browser release/offline-return clock fix (7c204e68) passes
host/sanitizer/build checks but is not installed or physically qualified.

Original UZRADIO1 + BL5 5012, EEPROM, fuse/lock bytes restored after normal boot
at 2026-11-17T23:45:14.896098+00:00. ESP reset completed; firmware 121d1742
retained. Both completed services archived/stopped, no active AVR session,
scope AUTO/20 us/SP1 NP0 FP0. No rewiring. See BootloaderUzenet's
default/hardware-20261117/game-qualification/summary.txt and qualification.json;
plot_trace.py reproduces game-sync.png using /tmp/uzebox-measure-plot/bin/python.
Existing CUEX SBI/CBI timer-flag reminder remains; retain advancing RTOS ticks
between worker phases so emulation/tests can catch timestamp-ordering races.


Game policy comparison (rig 2820)
-------------------------------
Rig 2820 was archived as bench-inline-game-policy/UN_TEST.UZE; see the later credit-scheduling profile below for the current default.
Deploy that single padded UZE; its concatenated dependency stays inside it.
POST /v1/game/policy/1/2 selects deferred responses and two input-delay frames;
flags are 0/1 and delay is 0..8. The request must have an empty body and the rig
must be idle. GET /v1/game includes defer/delay. Settings are volatile. Normal
application build 30 excludes this API and remains byte-identical.

The verifier expects neutral inputs for the first delay frames, then the
original sample sequence shifted by that delay. It checks pushed future inputs
as well, including suffix wrap. Deferred exchanges must not emit WAIT replies.

Run tools/hardware/lan_game_check.py OUTPUT --firmware 121d1742 --matrix through
the established transient-service harness. Five trials compare the legacy host,
a host with 60-Hz simulation and 1-ms WAIT polling, AVR deferred replies, two
frames of delay, and credit-limited push with that policy. UART records are
60 seconds per trial; all ordinary backup/identity/timing/capture/restore checks
still apply. Host simulation does not catch up missed slots as a burst.
See game-policy-qualification for the recorded physical outcome; configuration
and host tests alone do not qualify its rate or reliability.


Physical cadence result, 2026-11-18 00:07 UTC
------------------------------------------
All seven 600-frame trials passed independent full UART/pad/hash/credit/tag/
barrier/CANCEL/EXIT checks and paired active-game/video-sync acquisitions.
Matrix16's five trials shared ESP boot 115; follow-up17 is a separate boot.
No retries, CRC/framing errors, or new same-boot Wi-Fi/UART fault counters.
Normal application build 30 remains byte-identical; all new configuration is
inside rig 2820's bench profile, distributed as one padded/dependency UZE.

Verified rates (first to last RUN, 599 intervals):
  legacy host + explicit WAIT:           33.709 FPS
  60-Hz host + explicit WAIT:            43.598 FPS
  60-Hz host + defer, delay0:            55.645 FPS
  60-Hz host + defer, delay1:            60.006 FPS
  60-Hz host + defer, delay2:            60.045 FPS
  60-Hz host + defer, delay1 + push:     57.108 FPS
  60-Hz host + defer, delay2 + push:     57.744 FPS
Measured sync cadence is about 60.053 Hz (16.65186 ms/frame). Thus one input-
delay frame reaches full video cadence in this bounded LAN workload. This
is not full-game CPU or WAN qualification; configured input delay is not a
controller-to-screen latency measurement. Push adds notifications on top of
the complete EXCHANGE inputs; this is deliberately more traffic.

credit_timing.py independently correlates the two-frame trace: 28 of 29 RUN
intervals over 25 ms contain a CREDIT request, versus 1 of 552 other intervals.
This association is a concrete optimization lead, not proof of causation.
NEXT SAFE EXPERIMENT: retain an initial credit grant before the game loop,
then move refills after a successful RUN and before WaitVsync, instead of
putting a refill in front of the next EXCHANGE. Retain 128-byte grants first
to isolate scheduling. Build a distinct 2821 UZE, rerun exact delayed/push
and retry/error tests plus linked timing, then compare one/two-frame modes
on hardware with complete captures and verified AVR restore.

lan-game-policy-17 verified original UZRADIO1 + BL5 5012, EEPROM and fuse/lock
state restored after normal boot at 2026-11-18T00:07:00.209037+00:00; ESP reset
completed. Services 16/17 archived/stopped, no active AVR session. Scope restored
AUTO/20 us/SP1 NP0 FP0. ESP 121d1742 remains installed; phase-clock 7c204e68 is
host-tested/built but unflashed. No rewiring.

Evidence: default/hardware-20261117/game-policy-qualification/summary.txt,
qualification.json, credit-timing.json, game-rates.png and their reproducing
scripts. Existing game/flow source archives and recovery packages retained.
Open: longer game soak, direct UDP, prior Wi-Fi failures, real game CPU load,
phase-clock hardware regression, SPI RAM and BL6 bulk path, pixels/audio/PA7
edge measurements, CUEX SBI/CBI timer flags and advancing-worker-clock tests.

Credit scheduling outcome and receive-channel limitation, 2026-11-18 00:26 UTC
----------------------------------------------------------------------------
Experimental rig2821 is bench-inline-game-credit/UN_TEST.UZE (the --game-client
builder default). SHA256 d06c6849283ba806eb2cf0dc1d850d025baab94ef124892a4592a30e80587796;
58632 program bytes,3153 SRAM. Initial grant before game loop, later refills
after validated RUN before WaitVsync. Grant128/threshold64/reserve27/pause228
and ESP121d1742 unchanged. Full rig ASan/UBSan, linked UART/mixer timing and56
hardware utility tests pass. Lost CREDIT reply retries exactly; credit errors
abort. Normal build30 remains byte-identical (ab1dfaf9612b8c29f2592e7225c8c91ca8bec074cdd9908026c55e1202880c44).

Run18 one-frame poll/push passed full600frame wire/hash/tag/credit/barrier/
CANCEL/EXIT and paired sync at60.021/56.830FPS, versus2820's60.006/57.108.
Moving the refill alone did NOT improve performance. Median credit start after
preceding RUN remains13.452ms, versus13.596ms; foreground code placement did
not remove the observed wire-to-next-command gap. This is a bench experiment,
not a production optimization. Ordinary lockstep needs no extra pushed inputs.

D1 stopped transitioning at11.126025s into run18 two-poll; D0 remained active.
Two-push then had no game replies on D1. Both AVR/host workloads and paired
scope CH2/sync passed, but those cases are explicitly NOT full-UART-qualified.
An analyzer USB reset plus new known-traffic run19 did not recover D1:8edges in
60s versus272468 on D0; scope independently verified17 RUN replies and stable
sync. No reported ESP/UART/Wi-Fi fault increments. Lead/input cause is unknown;
no rewiring attempted. Idle reset capture alone was inconclusive and is retained.

Original UZRADIO1/BL5,EEPROM/fuses/lock restored and verified after run18 and again
run19 at2026-11-18T00:26:04.593172+00:00. ESP121d1742 remains installed;7c204e68
still unflashed. Both services archived/stopped, no active AVR owner. Scope
AUTO,20us/div,7M memory,CH1-3 on,CH4 off. No active hardware jobs.

Evidence: default/hardware-20261117/game-credit-qualification/summary.txt,
qualification.json,channel-state.json,receive-followup.json,scope-final-state.json;
raw and source archives in lan-game-credit-18 and lan-game-receive-19. Historical
service exit0 is NOT pass: measurements.json all_passed=false. Future runner
now returns1 on incomplete qualification after completing verified restoration.
--credit-matrix runs four cases; --poll-only --defer --delay2 --host-cadence video
runs one600frame/60sec known-traffic check (spell --delay 2 on command line).

NEXT: pursue scope-only complete RX capture without moving leads. Scope currently
uses7M; test supported deeper memory/timebase with measured sampling resolution.
Offline downsampling of retained CH2:1us samples decoded all33 packets,2us samples
failed all CRCs with current decoder. Do not accept an insufficient sampling
rate or substitute sparse scope windows for full UART verification. D0 still
provides TX. Then test reduced/combined credit traffic if a real rollback/push
workload needs it; longer one-frame lockstep soak and actual game CPU load.
Existing Wi-Fi, phase-clock, SPI RAM, BL6 UART0/bulk and CUEX SBI/CBI timer-flag /
advancing-worker-clock follow-ups remain open. Broader hardware goal is active.

Long receive capture physically qualified — 2026-11-18

The scope and analyzer together verified all 600 game frames at 60.110 FPS.
CH2 supplied the complete receive trace; analyzer D0 supplied transmit. D1 still
fails to observe game replies. No wiring changes were needed.

The test used ESP firmware 121d1742, rig 2821, 223,722 baud, deferred replies and
two frames of input delay, with 224 rendered lines and inline mixing enabled.
The input hash was 66338170. START, every input and tag, CRCs, barrier, CANCEL
and EXIT passed. There were no WAIT replies, retries, framing/CRC errors, or new
same-boot ESP UART/Wi-Fi fault counters. Rate uses 599 first-to-last RUN intervals
(9.965124 seconds), excluding setup and teardown.

The receive acquisition contains 14 million unsparsed samples at 1 µs spacing,
covering 14 seconds. A fresh SINGLE acquisition was confirmed with INR 8193.
A separate idle record verified the full USB export in 13.666 seconds. The
60-second transmit capture contains 120 million samples. No missing receive
data was inferred from AVR or software-opponent counters.

The instrument clocks are independent. Tags and stream order establish logical
request/reply correctness; this method does not measure cross-instrument RTT.
CH1 was temporarily disabled to obtain 14M memory, so this long acquisition does
not simultaneously verify video sync. Earlier paired game/sync records use the
same ROM/kernel but remain separate evidence. One LAN trial does not establish
sustained reliability, WAN behavior or performance under a real game's CPU load.

Automation now handles this scope's deferred memory allocation: briefly run
acquisition to apply channel/memory settings, then stop before arming. All
changed settings restore exactly. The verifier rejects stale, truncated,
undersampled or corrupt records and ambiguous retry traces. All 61 hardware
tool tests pass. Offline fixtures passed both sampling phases and rejected four
invalid cases; all 25 phases of retained analog data downsampled to 1 µs matched.

Run 20 stopped safely on the old memory readback and restored the AVR. Runs 21
and 22 failed before any target writes during an AVRISP USB enumeration failure.
The programmer later returned; signature 1e9609 and complete baseline readback
passed before run 23. No hub power operation was performed. The earlier request
for a sudo hub query is no longer needed. Intermittent ISP USB reliability remains
an open bench issue.

Original UZRADIO1, BL5, EEPROM, fuses and lock state were restored and verified
at 2026-11-18T00:48:36.975372+00:00. ESP remains 121d1742. Services 20–23 are
archived/stopped; no hardware owner remains. Scope settings are restored to AUTO,
20 µs/div, 7M, CH1–3 enabled and CH4 disabled. Candidate 7c204e68 is still unflashed.

Next: an experimental decoder places the UART start edge halfway between the
last HIGH and first LOW sample. On retained physical captures it recovered every
packet at 2 µs spacing in all 52 sampling phases, with no framing/CRC errors.
The common decoder is unchanged. Test synthetic phase, baud and corruption cases,
then qualify a live 2 µs CH1+CH2 acquisition. This could provide full-duration UART
and video-sync verification without moving leads. See edge_center_lead.py/json.

References:
https://siglentna.com/download/17013/
https://www.siglenteu.com/wp-content/uploads/2020/04/SDS1000X-E_UserManual_UM0101E-E03C.pdf

The broader goal remains active: longer game runs, real game CPU load, direct
UDP, earlier Wi-Fi faults, the boot-phase clock regression, SPI RAM, BL6 UART0/
high-baud transfers, and CUEX timer-flag/advancing-clock follow-ups remain open.


2026-11-17: full paired game/sync capture qualified (run 28)

The fixed wiring now supports START-through-EXIT verification of a complete
600-frame game while measuring CH1 sync in the same 14-second acquisition.
CH1/CH2 each retain 7M samples at 2us. The optional midpoint UART decoder and
a test-server gate on the ESP Room ticket prevent sample-phase and startup
coverage errors. The historical decoder default and target firmware stay as
before; only measurement tooling changed. All 71 utility tests and the live
host ticket-gate test pass.

Run 28: 600 exact frames, hash 66338170, zero CRC/framing errors, WAITs or
retries, and zero unexpected sync periods across 169,200 edges. This run
averaged 58.301 updates/s, with a 73.848ms maximum reply interval. At that gap
the corresponding request interval was 16.780ms, indicating delay after AVR
transmission. ESP/Wi-Fi/AP/Room/host-opponent causes are not yet isolated.
Independent instrument clocks do not support absolute RTT; 2us sampling does
not establish cycle-level jitter, pixels or audio. This is not a long soak.

Runs 24–27 remain failed full-capture qualifications; none were promoted from
AVR counters alone. Original AVR/BL5/EEPROM/fuses/lock state restored and verified
at 2026-11-18T01:22:05.270411+00:00; all scope settings restored and services
24–28 archived/stopped. ESP remains 121d1742. D1 remains unavailable, but no
rewiring is required. Candidate 7c204e68 remains unflashed.

Evidence and plotted timing:
/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/default/hardware-20261117/scope-paired-qualification/summary.txt
/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/default/hardware-20261117/scope-paired-qualification/qualification.json
/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/default/hardware-20261117/scope-paired-qualification/paired-game-sync.png

Next: isolate the long reply gaps, compare one-frame delay and real game CPU
load, and extend duration. Prior Wi-Fi faults, direct UDP, boot-phase clock,
SPI RAM, BL6 UART0/high baud, and CUEX SBI/CBI timer flags/advancing RTOS-clock
follow-ups remain open. The broader hardware goal remains active.


2026-11-17: host timing and one-frame input delay (runs 29/30)

The optional --host-trace runner records bounded UDP metadata/kernel receive
timestamps in the temporary Room and in-memory opponent scheduling. No payload,
ticket or credential bytes are recorded. It preserves the existing ticket gate
and paired scope capture. 72 hardware-tool tests and the complete host-only
600-frame integration test pass; redundant prior-frame expansion is checked.

Both physical runs fully passed START through EXIT with 600 exact frames,
zero UART CRC/framing errors/WAIT replies/retries, and uninterrupted sync:
  Run 29, delay 2: 59.922 updates/s, hash 66338170, 164536 sync edges;
                  reply median/p99/max 16.532/22.624/47.228ms.
  Run 30, delay 1: 60.037 updates/s, hash c1233b91, 164056 sync edges;
                  reply median/p99/max 16.524/24.328/33.976ms.
These short sequential LAN trials are not a controlled firmware speed A/B or
soak. Same ESP 121d1742/rig 2821, 223722 baud, deferred polling, 224 lines/inline
mixer. One configured frame of delay was removed; absolute input latency was
not measured. No permanent target firmware changes were made.

At run 29's largest gap, AVR request/Room output intervals were 16.717/16.624ms;
Room forwarded in 23.050us. Run 30's largest gap at frame 534 had matching
16.843/16.789ms intervals and 23.537us forwarding. This points after server
kernel enqueue for those gaps, leaving PC Wi-Fi TX/AP/radio/ESP stages to
separate. It does not assign every stall one cause or measure absolute RTT.
Host queue max was 3.053/0.187ms; opponent loop max 3.011/3.152ms.

Installed config hash verified: 160MHz CPU and 1000Hz tick. Worker requests a
1ms timeout after service; work/locks/preemption add delay. Tick rounding is
not the cause. Post-test ESP service gap/work maxima were 19.691/19.397ms and
16.036/15.643ms. The SDK minimum-heap API sums per-region historical minima;
140/1968-byte readings are not simultaneous whole-device headroom and do not
identify TLS as the low-water phase. Audit live byte-addressable free/largest
block and stage peaks before allocating profiling buffers.

Original AVR/BL5/EEPROM/fuses/lock and ESP reset verified after both sessions;
latest 2026-11-18T01:50:40.058058+00:00. Scope settings restored, services archived/stopped,
no active hardware owner. ESP remains 121d1742; 7c204e68 remains unflashed.
Deployment remains one padded UN_TEST.UZE with dependency payload.

Next: device-stage timing and longer/CPU-loaded games. Updater still expects
failed analyzer D1: qualify CH2 capture of final MD5/build (potential PB0 marker)
plus full D0 command/app/range auditing before the next ESP update, preserving
recovery and private-region guards. No rewiring required. Earlier Wi-Fi faults,
direct UDP, boot-phase regression, SPI RAM, BL6 UART0/high baud and CUEX SBI/CBI
timer flags/advancing-RTOS-clock follow-ups remain open. Broad goal stays active.

Reports, hashed evidence and plots:
/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/default/hardware-20261117/game-pacing-trace/summary.txt
/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/default/hardware-20261117/game-pacing-trace/qualification.json
/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/default/hardware-20261117/game-pacing-trace/host-vs-uart.png
/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/default/hardware-20261117/game-pacing-trace/delay1-summary.txt
/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/default/hardware-20261117/game-pacing-trace/delay1-qualification.json
/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/default/hardware-20261117/game-pacing-trace/delay1-vs-host.png

Trigger-source correction recorded after run 31 (2026-11-17 local)
The retained configured TRSE readbacks for runs 28, 29 and 30 say C2. Writing
C2:TRSL or C2:TRLV selects C2 on this scope, overriding the earlier C1 selection.
A direct live check reproduced that side effect; read-only queries do not switch
the source. These game records still contain every required UART frame and the
simultaneous CH1 sync window, so their data/timing qualification remains valid.
Descriptions of those acquisitions as C1-triggered were incorrect. The tool now
sets TRSE last and checks the actual readback before acquisition. Run 31's early
ROM-startup capture was correctly rejected for lacking the PB0 marker.
Reproduction and fix evidence: scope-updater-qualification/trigger-selection.json,
trigger-regression.log and live-trigger-fix.json in the same daily evidence root.


2026-11-17: ESP verification capture without analyzer D1 (runs 31/32)

Run 32 qualified --scope-verify on read-only preflight. A PB0 marker triggers
CH1/CH2 capture; CH2 independently checks RAM/MD5 replies and post-reset AT build.
D0 still audits every ROM command/address/app byte. Installed 121d1742 matched
MD5 85d5e015b1f9b7853f3dbd8e968443e4 over 881520 bytes. 11659 commands, 774 allowed
metadata reads, exact RAM stub, no private regions, zero erase sectors/app bytes
written/SD writes. Zero ROM/report/build framing or AVR receive errors. Earlier
ROM acknowledgements are checked by AVR rather than independently captured;
the full outgoing audit and final MD5/build remain required for an actual write.

Run 31 was rejected: C2 trigger-level/slope writes silently select C2. A direct
instrument test reproduced it. Source selection now runs last with a required
readback. Run 32 shows C1 and one 31.386ms marker, with verification responses
1.202..8.517s in the 14s/2us paired record. Separate instrument clocks remain
unaligned. Trigger attribution for game runs 28-30 was corrected; their full
UART/sync qualification remains supported by the retained data.

77 utility tests pass plus the retained-write UART replay; replay marker/metadata
are explicitly synthetic. Marker validation accounts for WaitVsync counter phase.
The original preflight verifies rollback by default; --preflight-candidate only
selects the already-installed candidate identity in read-only mode. It cannot
be used for a write. All recovery/package/private-region guards are retained.
Temporary AVR UZE is one padded file with the same dependency payload already
in _ESPCLK.UZE; program 24206, SRAM 2450, total 1826304 bytes. No SD file was changed.

Original AVR/BL5/EEPROM/fuses/lock and ESP reset verified after both trials;
latest 2026-11-18T02:07:24.575170+00:00. Scope restored. Services 31/32 archived/terminal,
no active hardware owner. ESP remains 121d1742; 7c204e68 remains unflashed.

Next: bounded ESP stage timing plus live byte-addressable heap, a new candidate
and verified 121d1742 rollback in one UZE, fresh matching preflight and audited
app-only install, then repeated host/game/sync capture. Longer CPU-loaded games,
soak/direct UDP, earlier Wi-Fi faults, SPI RAM, BL6 UART0/high baud, boot-phase
regression and CUEX timer-flag/advancing-clock follow-ups remain open.
Broad goal remains active.

/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/default/hardware-20261117/scope-updater-qualification/summary.txt
/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/default/hardware-20261117/scope-updater-qualification/qualification.json
