# UNOS remote terminal

This document covers the optional `UOS_GUI=0` terminal profile. Build 5 defaults
to the [remote SymbOS desktop](REMOTE_GUI.md); the published browser client is
at https://uzenet.us/try/unos/.

This build runs the desktop, cursor and terminal rendering on Uzebox. A Uzenet
sidecar runs the application and retains its terminal state between connections.
The existing VM proof remains selectable; VM/emulator development is deferred.

## Required setup

- ATmega644 Uzebox, Bootloader **5.0.06 or newer**, and SD card.
- At least **128 KiB SPI RAM**. The same binary detects and uses up to **4 MiB**.
- Provisioned Uzenet ESP8266 firmware. The current custom firmware preserves
  ESP-AT commands and the saved Room TLS connection; UNOS uses that AT/TLS path,
  outside PA7 game mode. It does not change provisioning or persistent baud.
- Matching Room with UNOS tunnel **9** and the `uzenet-unos` sidecar running.
- The account needs Room access and **SSH_USE** permission. This permission also
  covers the optional server PTY application; ordinary game access is insufficient.

Startup checks Bootloader5 before calling resident functions, initializes SD
before SPI RAM, and rejects less than 128 KiB RAM. It resets the ESP, starts at
the provisioned 9600 baud, performs LINK_PING and the ROM probe, then temporarily
switches baud and resumes the same saved TLS connection. Reading the station MAC
distinguishes multiple consoles belonging to the same account. A readiness reply
verifies access to Room, not the exact installed custom firmware image/version.

## UART implementation

Each active scanline's existing **88-clock back porch** now contains:

- two independent receive checks, **32 clocks each**;
- one transmit check, **24 clocks**.

All empty/data/error/full receive paths have equal duration, as do all transmit
paths. Status is read before UDR, and FE/DOR/UPE and software overflow are sticky
faults that trigger connection recovery. AVR SRAM holds a 512-byte paired-page
RX ring and a 64-byte TX ring. Atomic 8-bit pair indices and a half-byte-pair
flag expose single received bytes immediately. No USART interrupt or SPI operation occurs in these
slots, and framebuffer address/data registers remain preserved.

Blanking HSync and the short pre/post equalization pulses also service UART.
The long serration pulse replaces exactly 100 clocks of its existing delay with
UART service and register preservation; its sync edge does not move. Nested
VSync callbacks skip UART service so there remains one serialized producer.

The default 248x160 four-color raster uses six clocks per pixel. The optional
376x160 monochrome profile uses four. Both retain 1820 clocks per line and the
original HSync/audio phases. See [VIDEO_2BPP.md](VIDEO_2BPP.md) for packing,
palette, memory layout and validation. The default baud is **223722**, matching the AVR's
U2X divider exactly to rounding. **298295** is an optional higher setting:

```sh
make UOS_REMOTE_BAUD=298295
```

Two reads per line provide a service ceiling near 31.5 kB/s; this is not measured
application throughput. The terminal still permits one bounded reply per request;
the default GUI uses a separate graphics sequence and an applied-packet credit
window to avoid a round trip for every update. Both baud settings passed active-raster FIFO arrival
phase sweeps; complete physical ESP8266/UART timing, raster transitions, Wi-Fi
behavior and sustained throughput remain unvalidated.

## SPI RAM

Addressing uses a 32-bit linear address translated into the existing 8-bit bank
and 16-bit offset. Transfers split at 64 KiB boundaries and validate capacity.
The shared SPI API now carries the bank when streamed addresses wrap as well.

The first 64 KiB holds framebuffer, terminal cells and reserved kernel space.
Half the remaining RAM becomes terminal scrollback; the other half remains
available to the allocator for future windows/caches:

| Installed RAM | Retained 60-character history rows |
| --- | ---: |
| 128 KiB | 546 |
| 256 KiB | 1,638 |
| 4 MiB | 34,406 |

Only actual scrolled-out rows enter history. Current terminal cells live in SPI
RAM. The remote build keeps the PCM timing machinery but starts muted, without
the old fixed bank-1 music sample that would conflict with history allocation.

## Build and controls

From `default/`, using the existing AVR/Linux toolchain:

```sh
make UOS_GUI=0
make check-remote
python3 ../tools/render_remote.py
```

`UNOS.UZE` retains the 60 KiB padded ROM record plus 64 MiB UOSFS container.
Bootloader SD initialization is integrated. **Runtime mounting/launching from
the appended filesystem is still pending**; this milestone does not complete it.
The original three-app proof builds with `make UOS_REMOTE=0`; switching profiles
updates the configuration stamp and recompiles shared objects automatically.

The first remote desktop has one 60x14 terminal in a movable window. The cursor,
title bar and drawing remain local. Window x is byte aligned (0 or 8); vertical
movement is limited to y=14..20 so the window remains fully on screen.

- D-pad moves the cursor; hold A on the title bar to drag.
- L/R choose a printable character; X sends it; Y sends Enter; B sends Backspace.
- Select toggles history; Up/Down move through it. Keyboard input has an API
  hook but no physical keyboard driver in this build.

The server defaults to HELP, INFO, DATE, CALC and ECHO commands. An operator can
select a fixed PTY application; no client-supplied executable path is accepted.
This is a terminal/VT100 subset, not a complete terminal emulator or remote
graphical emulator protocol.

## Validation and limits

`tools/check_remote.py` executes the actual C parser and RAM manager on the host,
checks the assembled AVR receive/transmit paths, and sweeps arrival phase against
a conservative two-entry FIFO. `render_remote.py` executes the real C font,
cursor and compositor against emulated SPI RAM and produces a framebuffer PNG.
Build 2 also runs the actual AVR image through the latest GitHub emulator,
TLS Room and Python sidecar at 128 KiB and 4 MiB, checking a server calculation
and zero UART faults. Physical video and electrical timing remain unverified.

The matching sidecar has tests for requests/retries, session isolation, limits,
PTY I/O, and actual Unix socket framing. `test_link.py` executes the C connection
state machine against simulated ESP replies and the real service engine.
`test_room.py` compiles actual temporary Room binaries and verifies routing,
permission denial and suppression of private-output broadcasts on local sockets.

Server sessions last five idle minutes by default and survive transport reconnects,
but not a server process restart. Retries on a live session preserve key effects.
A full connection recovery does not replay an input whose final outcome is
unknown. The client requests a fresh screen on resume. Hardware acceptance still
needs both RAM sizes, UART fault counters, physical sync timing and measured
latency/throughput on the provisioned ESP8266.

Build 2 requests weighted display sampling in the UZE header. The bundler keeps
the hint even with an older packrom. ESP reset is released to an input with a
weak pull-up, preserving open-drain behavior and older emulator compatibility.
The matching application service is installed on uzenet.us; an authenticated
account still needs the existing SSH permission. See REMOTE_VALIDATION.txt.
