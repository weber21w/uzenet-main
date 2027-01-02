# Qbert Uzenet coprocessor integration

The cartridge follows UzeSonic16's packed 4bpp display architecture: the ESP
renders a 128x128 frame, the AVR decodes changed rows, and a custom NTSC ISR
scans out two 8 KiB buffers in 23LC1024 SPI RAM. A flash row map displays all
128 logical rows over 224 active NTSC lines, with 96 repeated/write lines. The sprite/font atlas is embedded
in AVR flash and uploaded to the ESP arena at startup. No runtime SD sidecar
is needed; deploy only the padded `default/Qbert.uze`.

The source versions fetched from GitHub for this implementation are:

- Firmware: `weber21w/uzenet-main` at `918cb70f707209ce36779bd47d9e7b5988393fb4`.
- Emulator: `weber21w/cuzebox-ex` at `4c296781213cfaf9e739e8ed2cd2a7f114bbf2a1`.

The portable coprocessor C sources and header are identical in both revisions.
The test runtime additionally applies `tools/patch_runtime_timing.py`: rectangle
and stream readback receive the same scanline-packing cost as READ_LINES in
the emulator's ESP timing adapter. The portable firmware implementation remains
unchanged; the cartridge uses stock firmware commands.
The helper also installs an optional `QBERT_STRICT_SYNC` observer for exact
active sync-edge intervals. It changes diagnostics only, not AVR cycle timing.
`vendor/ORIGIN.txt` records the UART client origin. `video/ORIGIN.txt` records
the adapted Sonic16 scanout and the supplied original PICO-8 graphics.

## Shared UART ownership

Each console owns one player in a two-seat Room. START requests one opaque
input byte per seat, redundant input, deferred replies, automatic delay capped
at four frames, and zero rollback. The Room's seed resets the deterministic
simulation. Classic and Adventure use separate compatibility values generated
from the actual gameplay, renderer, client and build sources.

The AVR applies one simulation tick for each accepted RUN using both returned
inputs. It does not simulate on a retry, checksum response or duplicate reply.
Every 64 grants, CHECK submits the current state hash. Missing input stalls.
The expensive hash is computed at those CHECK boundaries. Verification tools
independently hash canonical SRAM at every grant they compare.

Input requests are paced by the NTSC field counter, targeting the original
60 Hz simulation independently of display speed. Complete granted updates
can be batched before drawing; no grant is skipped or applied twice. Catch-up
is bounded to 16 updates, and waiting more than four fields for a grant clears
timing debt so a delayed peer does not trigger a long fast-forward on return.
The framebuffer swap itself synchronizes to blanking; no extra two-field
delay follows it. Blinking is a presentation effect and drawing cannot
change the deterministic game state.

Coprocessor commands use idle UART-v4 mux boundaries. A borrowed retry must
finish encoding and leave the hardware transmitter before rendering starts.
The coprocessor header parser routes complete late UART-v4 replies back to the
transport, without applying them to gameplay. No new input request is issued
until the frame readback has finished. This keeps raw sprite/RLE bytes out of
the UART-v4 parser and preserves idempotent retry ownership.

PA7 is open drain. The coprocessor's FLOW/TX_GATE setting and a 48-byte receive
reserve prevent the 256-byte AVR ring from wrapping. UART reception is serviced
inside scanout, in blanking, while consuming buffered bytes, and during pad
polling. Online controller reads first pause PA7 and drain bytes already on the
wire, preventing a latch delay across the ISR tail from overrunning UART.
Buffered UART-v4 records are decoded, and new requests are prepared, with
receive flow paused: either bitwise CRC can outlast the hardware FIFO at the
shared baud. Late network replies in coprocessor headers use the same
protection. READY is exposed only during a continuously polled receive
window, then closed before returning to gameplay. Pausing drains the FIFO
immediately and measures 96 us of elapsed Timer1 time, including interrupts,
while the bounded in-flight tail finishes.
The decoder alternates two slots: odd bytes of the 128-byte line buffer and
the existing 64-byte auxiliary buffer. Scanout owns the even bytes. During
readback, decoding one slot overlaps SPI writes from the other. The same odd
bytes serve as a 64-byte TX ring
before readback, and repeated scanlines send commands using spare pixel
instructions. A reply header guarantees its request has left the queue before
RLE decoding reuses those bytes. Pixel and SPI clock spacing stay unchanged.

Both modes retain an 8 KiB ESP history image and use horizontal span RLE from
exact pixel differences. A two-byte row mask supports chunks of up to 16 rows;
the 512-byte reply cap can shrink a chunk without changing coverage. Partial
zero spans schedule an exact SPI row check after updates and repairs complete,
preserving emptiness knowledge when a star leaves its row. Plain RLE is reserved
for diagnostics and transfer recovery; a recovery read additionally synchronizes
firmware history with a span stream. The reply cap bounds scratch allocation
alongside the fixed online arena.
Fresh coprocessor configuration clears both SPI banks to match zero-initialized
ESP history. This also prevents old menu pixels surviving outside the first
online frame's spans.

The AVR builds a full ESP image once, with a 1,280-byte cached board display
list replayed by the stock VM. Tile, camera, palette and layout changes rebuild
the board cache; overflow streams its prefix and remaining commands in order.
The N-2 SPI bank is repaired from the front bank locally. Each row becomes
eligible only after the new stream classifies its incoming span. Repairs
subtract incoming coverage from the preceding update, yielding zero, one or
two intervals. Fully replaced intervals are cancelled before decoding; other
repairs run behind the queued writes without blocking reception. Clean rows
can be copied in repeated scanlines; main-loop work handles the remaining
intervals in safe windows. Short repairs use three black source rows, larger
work uses six. Exact previous bounds occupy 256 SRAM bytes, and incoming bounds
reuse the completed command workspace. Every row is complete before a
vertical-blank swap. Known-black rows omit redundant scanout;
conservative front/next flags share the row-status bytes. Unknown rows always
use normal scanout. The local arena reserves 9,232 bytes; online uses the
firmware's 10,496-byte arena.

Both physical pads share one latch/clock transaction per field. Timer-based
settling counts video interrupt time, including timer wraps. UART polling and
safe bank repair occupy the settling interval and UART drain waits. The
timer/scanline snapshot masks interrupts for 11 compiled clocks, permitting
samples at the line tail. Local play may advance a due simulation tick while the submitted image
waits for readback or blanking; online ticks still require a completed grant.

The assembly UART poll drains up to two FIFO bytes, bounds interrupt masking,
and checks the pending Timer1 compare
flag as well as its counter, yielding to a pending scanline IRQ. Receive work
also overlaps SPI shifter waits. Scanout catches RX at ISR entry and throughout
the pixel loop. Jitter calibration excludes wrapped bootstrap timer samples;
vertical-sync pulse widths retain their compensated targets. Baud changes drain
the software queue and hardware shifter before changing the shared rate.

Binary coprocessor entry and the shared saved Uzenet link preserve firmware
provisioning. No account credential, Wi-Fi password, hostname, certificate or
Internet packet codec is embedded in the ROM. UNTool must already provision
the module. UART starts at 9600 baud; the active mux uses the coprocessor rate
specified in `QbertCoproc.h` (1,789,772 bps). The 3.58 Mbps experiment failed
strict receive-overflow checks at some video phases and is not the default.

## Repeat the check

```
make -C default
make -C tests test test-compact
python3 tools/build_compatible_emulator.py
python3 tools/check_uzenet.py
python3 tools/capture_local.py
```

The historically named emulator builder now fetches the pinned current
GitHub sources into `build/uzenet-current` and `build/emulator-current`.
`UZENET_ROOT` and `CUZEBOX_ROOT` can override the test source and emulator.
The test uses private loopback Room and Identity services with fresh identities
and certificates. It runs two real AVR cartridges, drives independent pads,
compares all 8,192 displayed SPI bytes against the ESP on each console, compares
matching grants, pauses each peer, resumes, and checks the coprocessor error
state and UART/SPI diagnostics. It does not contact production services.

Reports and direct emulator screenshots are in `verification/`. Consult the
latest successful report and its cartridge SHA-256. Hardware UART/Wi-Fi, WAN
performance and production deployment remain unverified. Graphics are extracted from the supplied original PICO-8 cartridge; audio and high-score persistence are not implemented.
