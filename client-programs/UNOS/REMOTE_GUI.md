# Remote desktops - development build 6

Build 7 adds [native UNOS apps](NATIVE_APPS.md), selected by HELLO 10. The
START+SELECT chord now cycles SymbOS, GEOS 128, UNOS workspace, then SymbOS.
Only that new profile uses the compact opaque TEXT operation; existing desktop
profiles retain their original RAW/RLE/FILL/COPY stream.

Build 6 adds the [GEOS 128 backend](../../uzenet-unos/geos128/README.md). Hold
START+SELECT together to switch desktops. SymbOS remains the initial selection;
GEOS uses a native 640x200 VDC desktop with a pannable 248x160 viewport. The
stream renderer and UART timings are shared. Session handshakes now keep the
fast receive pump running, including graphics still in flight during a switch.
The build 5 measurements and publication record below remain historical.

SymbOS runs in a private headless SymbOSVM process on the UzeNet server. The
client displays a 248x160 viewport of its 320x200 desktop using black, white,
grey and dark blue. `make UOS_GUI=0` retains the terminal; `UOS_BPP=1` selects it.

## Controls

- D-pad: local pointer. A: primary click/drag. B: secondary click.
- START: toggle viewport x between 0 and 72. SELECT: toggle y between 0 and 40.
- L/R: choose an ASCII character, starting at A; X: send it; Y: Enter.
  The picker has no graphical label yet. A physical keyboard driver is pending.

Pointer movement and cursor save-under stay local. A seven-entry event queue
retains short transitions and keys while an input request is outstanding.
Two events fit in one request; absolute coordinates preserve each event's pan
snapshot. The VM consumes transitions on separate guest ticks.

## Line stream

Build 5 replaces request-per-tile advancement with a separately sequenced
graphics stream. The client acknowledges **applied** packets and advertises
64 slots at 128 KiB RAM or 128 slots at 4 MiB. The server never sends beyond
that window. Packets stage in external SPI RAM while the foreground drains
UART continuously and applies bounded graphics work between drains.

Only changed byte spans travel, using RAW, RLE or repeated-byte FILL. A planner
tries byte-aligned COPY rectangles for moves and scrolling, using them only
when their encoded cost beats ordinary spans. Unaligned or unprofitable moves
fall back to spans. Unsent work is replanned against the predicted framebuffer
after issued operations, coalescing intermediate captures without breaking COPY.

Output is paced at 20,000 UART wire bytes/sec with a 160-byte burst allowance.
The unchanged 223722 baud 8N1 link has a nominal 22,372 bytes/sec ceiling; the
margin leaves room for input acknowledgements. These are limits, not physical
throughput measurements. After 750 ms of stall the oldest unacked chunk repeats;
duplicates never execute a COPY twice.

## Wire format

Tunnel 9 and the v1 header remain `[version:u8, kind:u8, sequence:LE16,
session:LE32]`. Input RPCs retain their exactly-once request/reply cache.

| Kind | Body |
| --- | --- |
| 7 STREAM_HELLO | 31, 20, RAM banks, station MAC (6 bytes) |
| 8 STREAM_POLL | two input slots (8 bytes), applied graphics serial:LE16, capacity:u8 (64/128), viewport:u8 |
| 0x81 SESSION | station MAC; assigned/resumed session in header |
| 0x83 IDLE | empty input acknowledgement |
| 0x86 STREAM | graphics operations; header sequence is the independent graphics serial |

Each input slot is `[key, x-low, y, flags]`. Flags bit 0 is x bit 8; bits 1-2
are mouse buttons. Bit 7 of slot two marks it present. Other bits are reserved
zero. Slot one is always present. Coordinates are absolute 320x200 positions.
Viewport low nibble is x/8 (0..9), high nibble y/8 (0..5). Polls are 20 payload
bytes, within the unchanged 24-byte browser gateway bound.

Graphics payloads contain at most 72 operation bytes (80 including the header).
All operation fields are u8; x and width are packed bytes (four pixels each),
y and height are scanlines. Pixels pack MSB-first 2bpp.

| Opcode | Operation bytes |
| --- | --- |
| 0 RAW | op, y, x, width, literal bytes[width] |
| 1 RLE | op, y, x, width, encoded-length, encoded bytes |
| 2 FILL | op, y, x, width, repeated packed byte |
| 3 COPY | op, source-x, source-y, destination-x, destination-y, width, height |

RLE count is `(token & 127)+1`. Bit 7 repeats the next byte; otherwise count
literal bytes follow. The entire packet's dimensions and decoded lengths are
validated before staging. COPY has memmove semantics, including overlaps.
Sequences wrap modulo 65536. Invalid packets or gaps trigger recovery; already
received retransmissions within the bounded window are ignored.

Reconnects force every row, including black rows. The server now reuses the
overlap on viewport changes with an existing COPY operation, then sends only
newly exposed, changed or unknown spans. It tracks the origin and known bytes
after issued operations; unsent pan plans can be replaced safely. A full repaint
remains the fallback when it costs less. Issued operations retain order. Progressive updates
can temporarily mix old/new content; there is no atomic frame flip. Build 4
GUI_HELLO/POLL (5/6), tile reply 0x85 and terminal kinds 1/2 remain on the server.
Switching GUI profiles reuses the same backend VM.

## Memory and compatibility

The framebuffer remains 9,920 bytes in SPI bank 0. Staging consumes 64x82 = 5,248
bytes at 128 KiB RAM or 128x82 = 10,496 bytes at 4 MiB from the bank-aware
allocator. Additional RAM increases permitted in-flight work. A decoded row and
packet buffer live in AVR SRAM; there is no second full AVR framebuffer.
Build 5 uses 21,624 flash bytes and 2,857 static AVR SRAM bytes. Stack headroom
still needs physical validation.

The UART FIFO is 512 bytes across two aligned pages with atomic pair indices
and immediate visibility of odd bytes. Both RX slots remain exactly 32 clocks;
TX remains 24. The 88-clock porch, raster, pixel and audio timings are unchanged.
Bootloader 5, provisioned ESP8266 firmware, 128 KiB minimum, optional 4 MiB and
`weightedsampling=1` remain required/supported.

The matching browser uses the existing `unos-v1` authenticated WebSocket/TLS
path. Both bridge and Room require Room and SSH permissions. Station MAC is an
account-scoped identifier, not authentication. Guest disks are temporary and
survive transport reconnects within idle retention, but not restarts or expiry.
See [server setup](../../uzenet-unos/README.md).

## Validation (2026-10-27)

- `make check check-remote`: video/audio/VM/VFS; 6,144 assembled RX paths at 32
  clocks and 8,192 TX paths at 24; arrival-phase sweeps; actual C FIFO capacity,
  odd-byte, wrap and 40,000 mixed-operation checks.
- Actual C/server stream tests: both RAM capacities, paused rendering, malformed
  batches, replay, gaps, wrap, overlapping copies, compact two-event input,
  pan snapshots, exactly-once input and legacy session migration.
- Native AVR/ESP AT/TLS/Room/live SymbOS: 128 KiB and 4 MiB matched the complete
  viewport with zero UART/SPI faults and zero recoveries; peak UART occupancy 180.
- Edge/WebAssembly through a private authenticated WebSocket/TLS/Room fixture:
  exact viewport, zero faults/recoveries, D-pad pointer, Wordpad double-click
  and three character presses.
- With independently pipelined 50 ms delays each way (100 ms added RTT), desktop
  convergence took 41.624 s on build 4 vs 1.805 s on build 5, measured from the
  first nonblank guest capture. From ONLINE: 42.725 s vs 2.540 s. This single
  controlled comparison is about 23x faster, not a hardware/WAN guarantee.
  Evidence: `build/unos-stream/browser-benchmark.json`.
- Real-capture codec comparison: initial desktop framebuffer writes fell from
  4,960 to 160 and wire bytes from 7,771 to 5,895. Avoiding per-tile round trips
  accounts for the larger latency improvement. Evidence:
  `build/unos-stream/codec-benchmark.json`.

Public client: https://uzenet.us/try/unos/ (catalog ID 27). Physical hardware,
Wi-Fi behavior and sustained real UART throughput remain unvalidated.

Build 5 was published on 2026-10-27 after the staged VM passed Wordpad input
and exact viewport convergence under the production service account. The public
Edge test loaded the complete 67,170,816-byte cartridge and verified its SHA-256
and weighted-sampling bit. SHA-256:
`6614f328080dfb19f766340be1039de26ce3519ae6bf253b020655560110663e`.
The browser bridge/WASM and ordinary game page were unchanged. Sidecar rollback
files are in `/home/ubuntu/releases/unos-stream-20261027/backup`; local release
evidence is in `build/unos-stream/release/`.

## Server update: viewport reuse (2026-10-27)

This update works with the same build 5 ROM and adds no client RAM or protocol
requirements. Across four captured desktop/document scenes, horizontal pans
used 41-54% fewer wire bytes and vertical pans 79-83% fewer than full repaint.
The initial draw and ordinary line updates are unchanged.

In an actual Edge/AVR/Room/SymbOS comparison with 100 ms added RTT, horizontal
pan convergence fell from 3.531 s to 1.565 s, vertical from 3.136 s to 1.241 s,
and diagonal from 3.495 s to 2.833 s. Exact crops and rapid reversals passed
with zero UART/SPI faults and zero recoveries. These are single controlled runs,
not hardware guarantees. C renderer tests cover partially queued copies, newer
captures, rapid reversals, reconnect-to-black and both 128 KiB/4 MiB queues.
Evidence: `build/unos-interaction/panning-benchmark.json` and
`build/unos-interaction/browser-panning.json`.

Published on uzenet.us after the production service account passed actual guest
input and all three pan directions. The cartridge SHA-256 above is unchanged;
no ROM update is required. The updated source download was verified by SHA-256.
Server rollback: `/home/ubuntu/releases/unos-pan-20261027/backup`. Local release
record: `build/unos-interaction/release/deployed.json`.

## Build 6 publication (2026-10-27)

Published catalog ID 27 with selectable GEOS 128 and SymbOS sessions. The custom
C128 runner is 3,603,272 bytes, with no GTK/SDL/X11/audio-output dependency.
The client uses 21,888 flash bytes and 2,857 static SRAM bytes; both SPI RAM
capacities and the weighted-sampling hint remain supported. The full cartridge
is 67,170,816 bytes, SHA-256:
`3d189a345ac738109da11304637333d7d5914cbcb94058d63efc90de9ed964f1`.

Actual C/server tests cover backend isolation/resume, x coordinates beyond 511,
all native GEOS viewport positions and both RAM queues. The browser AVR test
matched live GEOS pixels throughout panning, opened File through actual joypad
controls and resumed SymbOS, with zero UART/SPI faults or recoveries. A native
AVR 4 MiB SymbOS regression also matched its viewport. The deployed service
account passed actual GEOS boot/click/keyboard and SymbOS Wordpad/pan checks.
The public page downloaded build 6 and verified its full digest and weighted bit.
Room and browser bridge/WASM binaries were unchanged. Physical hardware remains
unvalidated. See the GEOS backend README for input and guest-mode limitations.

Release evidence: `build/geos128/release/`. Rollback files:
`/home/ubuntu/releases/unos-geos128-20261027/backup`. The private GEOS disk is
outside all public runtime/source downloads; each session receives a writable
copy. Cache/config/state directories also stay inside that private session.
