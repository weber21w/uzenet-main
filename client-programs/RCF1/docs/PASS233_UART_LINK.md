# Pass 233: direct UART cable race

Two Uzebox consoles race **two human cars and two AI cars**. The host drives
red; the joiner drives green. Each screen follows its own player, including
look-ahead camera modes and engine/skid/impact audio. Solo play still starts
automatically when no link mode is selected.

## Playing

Use the same `default/RcProAm.uze` on both consoles and a direct Uzelink cable
(TX to the other console's RX, RX to TX, common ground). The transport matches
Catacombs of the Damned's **9600 baud, 8N1** setup. An installed ESP8266 is held
in reset on PD3 during cable play. Gameplay packets are specific to RC Pro-Am;
they are not compatible with Catacombs.

* **Host:** press **LEFT + START** (or hold LEFT through startup/loading).
* **Join:** press **RIGHT + START** (or hold RIGHT through startup/loading).
* Both consoles hold on READY until the handshake completes, then run the
  existing READY / SET / GO countdown together.
* **B:** throttle; **LEFT / RIGHT:** steer.
* **START** without a chord restarts both players' race.
* **A** on either console advances shared AI difficulty. Simultaneous presses
  on the same simulation frame count as one change.
* **SELECT** cycles that console's camera mode.
* **SELECT + START** returns that console to solo play.

Hold the direction or SELECT first, then press START for mode chords. Both
consoles must choose opposite roles. A disconnected race freezes shared logic
while video/audio continue. Reconnecting the cable resumes through input
retries. After a console reboot or a solo exit, select host/join again on both
consoles to establish a fresh race. There is no automatic peer-reboot recovery.

## Implementation

`rcp_link.c` owns the hardware-independent protocol; `rcp_link_uart.c` adapts
the existing kernel UART rings. Foreground networking runs after camera and
sprite preparation, with a bounded RX drain and nonblocking TX queue.

Each packet is eight bytes: `A7`, type/version, session low/high, frame low/high,
input or difficulty, CRC-8 (polynomial 07, initial zero, over the first seven
bytes). HELLO advertises the host's session and difficulty; READY acknowledges
them; INPUT also confirms gameplay start. Duplicate READY repairs a lost first
INPUT acknowledgement. REQUEST asks for an exact missing frame.

Both consoles simulate cars in red/green/blue/white order. Human inputs are
captured immutably two simulation frames ahead, with a neutral two-frame
prefix and eight-slot histories. The clean link sends 480 bytes/s in each
direction at 60 simulation frames/s. Retries request missing frames every four
display ticks; consumed local inputs stay available to a slower peer. No
physics, countdown, progress or AI RNG state advances on a missing input. CRC,
session and bounded frame-window checks reject corrupt or stale data. The
16-bit sequence wraps independently of race restarts.

Race starts reset the AI PRNG to ACE1 and initialize all progress/personality
state. Both peers use red's progress for AI rubber band, even though their
cameras and audio follow different cars. START and A are shared input events;
camera changes are local. Events sampled during a network stall are latched
until a future input can be captured.

The dormant UART assembly originally masked the address but stored an
unmasked incremented head/tail, which disagreed with the kernel's masked
pointers after a ring wrap. The ANDI now masks the incremented pointer instead;
the instruction count and both active/idle service timings are unchanged:
**RX 26 clocks, TX 30 clocks**, including RCALL/RET, in both mixers. No raster,
porch, scanline schedule or renderer source changed. USART interrupts stay off.

## Build and memory

The normal ADPCM build enables `RCPROAM_LINK=1` with 16-byte RX/TX rings. Each
ring has 15 usable slots. Longer foreground interruptions can lose bytes;
framing and retransmission recover them. Use `RCPROAM_LINK=0` to build without
UART. Silent/control builds require that setting, and the existing diagnostic
make targets select it automatically. Rebuild all objects when changing flags.
The ADPCM solo build with `RCPROAM_LINK=0` also compiles successfully. The old
silent full-game diagnostic configuration currently fails to link: its stock
VSYNC mixer exceeds SRAM and the foreground SPI gate references the absent
ADPCM transaction flag. That separate diagnostic path is not validated here.

For a configured AVR toolchain, build with `make -r -B -C default`. The `-r`
option avoids GNU make's implicit `.S` to `.s` rule trying to regenerate a
shared kernel source. `PYTHON` defaults to `python3` and can be overridden with
an absolute Python executable path on Windows for validation and packaging.

Unused stock mixer bookkeeping is disabled with `NO_CHANNELS=1`. Local input
history uses an interval instead of per-slot frame tags; remote slots are
validated against the current receive window. Car surface IDs and boolean
flags occupy two bytes rather than six, saving 16 bytes over four cars while
preserving their individual SPI map caches.

For the linked Atmel AVR build, the SRAM allocation ends at **101F**, leaving
**225 bytes** below RAMEND for the stack (the previous baseline left 230).
Count the custom aligned compositor sections when assessing SRAM;
`avr-size -C` alone omits them. The application also must fit the existing
60 KiB boot-record limit used by `append_m18_audio.py`.

## Validation

`python3 tools/validate_pass233_link.py` builds and runs two host instances of
the actual protocol, physics and car-contact code. It checks:

* 66,000 matching frames on a clean one-display-tick byte stream, including
  16-bit frame wrap and full simulation rate;
* another 66,000 matching frames with lost packets, dropped bytes, corrupted
  bytes, lost gameplay acknowledgement and a two-second foreground outage;
* deterministic replay using the actual two AI drivers, RNG resets, restart
  events and shared difficulty;
* partial packets, unrelated data, session filtering, solo exit, and partial
  TX queues under slower byte-stream backpressure;
* every active/idle UART helper path, instruction cycles and pointer wrap in
  both assembly mixers, plus linked SRAM headroom.

The full current `make validate` list passes. AVR ELF/HEX and the packed UZE
are built locally. Host physics tests use the existing flat-road shim; the
existing real-map AI/contact validation also passes. Physical cable play,
hardware video/audio cadence, and runtime stack high-water remain to be
verified on two consoles.
