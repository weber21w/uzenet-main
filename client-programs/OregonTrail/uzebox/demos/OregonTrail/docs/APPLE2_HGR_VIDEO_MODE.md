# Current HGR checkpoint — Pass 69

The live row-major framebuffer remains 40 × 192 bytes plus two pipeline guards.
The renderer now uses 401 shared 32-byte prefixes, 22 shared 16-byte tails and a
1,024-byte flash initializer table: 14,208 flash bytes, plus 1,024 aligned SRAM
bytes for transposed dispatch. Output clocks remain 0,4,…,24 per cell, 28 clocks
per cell, 1,510 per renderer and 1,820 per line. Linked execution checks all
262,144 byte-pair/terminal paths in each of the three release programs.

ORSPRITE.IMA is now decoded and ported. Stateful raft masks, DPB priority,
saved backgrounds and shifted spill phase match 444 original tick HGR frames
and two glide frames. Hunting matches 5,000 complete original HGR frames. The
release remains one padded OREGON85.UZE with every runtime asset appended.

## Authenticity exceptions

A001 still tracks cross-byte artifact-color adjacency and display calibration.
Matching source HGR bytes is distinct from matching the final Apple video signal.
SPI ownership/blanking and physical hardware remain A002/A028 verification work.

--- Historical renderer design (current checkpoint above takes precedence) ---

# Oregon Trail 280x192 HGR-style Uzebox video mode

## Goal

Reuse the original 1985 Oregon Trail Apple II artwork directly, but **do not emulate Apple II video hardware at runtime**. The ATmega644 runs native game logic. SD holds bulk resources; SPI RAM holds the current display/background and later animation data.

## Live screen format

The decoded scene format is deliberately tiny:

```text
192 rows x 40 HGR bytes = 7,680 bytes
40 bytes x 7 visible pixels = 280 pixels/row
```

Each byte keeps the original Apple HGR bits:

- bits 0..6: seven 1-bit dots, low bit leftmost;
- bit 7: purple/green versus blue/orange phase family;
- adjacent set dots become white.

The build tools transpose Apple/MECC column-oriented data to row-major `.hgr` files once. Runtime therefore reads 40 consecutive bytes for every scanline.

The first renderer reserves **7,682 bytes** in SPI RAM rather than 7,680 because its pipelined codelets intentionally read two harmless speculative bytes after the final visible row.

## Palette

Uzebox output bytes use **BBGGGRRR**:

| Color | Byte |
|---|---:|
| black | `0x00` |
| white | `0xFF` |
| purple | `0xCD` |
| green | `0x32` |
| blue | `0xD8` |
| orange | `0x1F` |

## Why the hardware renderer changed from the original LUT plan

The early design proposed a 4 KiB lookup table and approximately 5 clocks/pixel. Once the real landmark scenes were decoded, a better AVR schedule became possible: use a source byte as an index into **generated executable codelets**.

There are two parity banks because a 7-pixel byte flips absolute even/odd pixel phase:

```text
2 parity banks x 256 source values x 22 AVR words
= 11,264 words
= 22,528 bytes of flash
```

Each 22-word codelet emits exactly seven pixels in 28 clocks:

```text
pixel 0  cycle  0
pixel 1  cycle  4
pixel 2  cycle  8
pixel 3  cycle 12
pixel 4  cycle 16
pixel 5  cycle 20
pixel 6  cycle 24
next cell cycle 28
```

That gives **280 pixels at 4 clocks/pixel = 1,120 active clocks per scanline**.

While the current codelet is outputting its seven pixels, the AVR SPI peripheral shifts the next HGR source byte. The codelet reads that byte, launches the following transfer, multiplies the byte by the fixed 22-word stride, and prepares the next indirect jump without disturbing the output cadence.

## SPI timing

The first implementation starts one SPI-RAM sequential read per scanline:

```text
READ command
24-bit address
40 visible source bytes
2 speculative lookahead bytes
CS high
```

The startup is intentionally conservative, spacing command/address writes by 17 CPU clocks or more. The tight byte-1 startup transfer has 17 clocks before its read. Normal codelet-to-codelet transfers have 27 clocks before their read. At Uzebox's normal SPI RAM rate (`F_CPU/2`) a byte needs 16 CPU clocks, so there is timing margin without needing a RAM scanline buffer.

The SPI-RAM framebuffer must remain inside one 64 KiB bank for this first core. Addressing can be widened later if the UzeNet 3.0 memory interface needs it.

## Scanline timing envelope

`videoModeApple2/videoModeCore.s` mirrors the Mode-9 frame shell and keeps a **1,510-clock renderer / 1,820-clock manual scanline contract**:

```text
 80  left/centering pad
108  SPI command/address/prime + first dispatch
1120 40 codelets x 28 clocks
  7  SPI termination, black output, row increment, r1 restore
176  tail pad
  4  RET
----
1510 clocks
```

The active 280-pixel field is therefore surrounded by black timing space while keeping the same line-to-line outer timing structure as Mode 9.

`tools/verify_a2hgr_timing.py` checks the generated source schedule and all 512 codelet sizes. Final acceptance still requires AVR assembly/disassembly and real hardware/CUzeBox validation.

## Artifact-color accuracy

The codelet generator currently implements the same rules as the earlier fast 4 KiB LUT:

- isolated dots get the correct phase/parity color;
- neighboring set bits inside a source byte become white;
- adjacency between bit 6 of byte N and bit 0 of byte N+1 is not yet consulted.

Across the real `L0`-`L17` screens, this shortcut changes roughly **0.55% to 2.76%** of output pixels compared with the host renderer that performs exact cross-byte adjacency. `L0` differs by about **1.11%**. This is low enough that timing stability is the first priority. If visible on a CRT/capture, we can add boundary correction later.

## Boot / bus ownership

Rendering starts disabled (`FRAME_LINES=0`). The hardware test performs this order:

1. initialize the SD interface;
2. initialize/detect SPI RAM;
3. copy the decoded `L0.hgr` screen into SPI RAM;
4. verify the first and last source bytes;
5. set the framebuffer address;
6. enable 192 render lines.

The first test embeds `L0.hgr` in program flash only to isolate video timing from filesystem loading. Later, the same 7,680-byte resource will come from SD. No SD access is allowed during active rendering.

## Moving-game sections

The full-screen representation is primarily the static background. Hunting, wagon movement, events, river action, and UI should not require rewriting an entire 7,680-byte frame every update. The intended next layer is a small scanline overlay system for masks/sprites, plus fast row-span background updates in VBlank/game time.

`ORSPRITE.IMA` remains unresolved. The earlier raw-column preview produced noise and is not treated as decoded; its consumer routine must be traced before we decide its true mask/sprite format.
