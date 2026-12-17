# Startup timing: original behavior vs current Uzebox implementation

## Original behavior

The MECC title artwork itself is decoded exactly from the original Disk 1 boot
module. The original Apple II startup, however, spends substantial time doing
disk/runtime loading before and while that title is visible.

Observed in emulation by the project owner (2026-08-22): approximately three
seconds of black loading followed by roughly seven to eight seconds with the
MECC/Oregon Trail title visible. These numbers are an observation, not yet a
cycle-accurate claim about every Apple II / drive configuration.

The rendering *method* used by the current port is source-concordant: original
image data is software-decoded/blitted into a high-resolution framebuffer and
left there. The remaining authenticity question is the exact load/draw timing.

## Current Pass-48 Uzebox behavior

This is tracked as authenticity exception A002.

The AVR HGR renderer fetches pixels from SPI RAM throughout every active
scanline. Bootlite/Bootloader5's SD-card path uses the same AVR hardware SPI peripheral.
Pass 47 attempted to keep the title visibly rendered while reading the resident
cache from SD; that creates concurrent SPI ownership and produced a black-screen
failure in the first runnable <=60 KiB build.

Pass 48 therefore uses the safe sequence:

1. initialize SD and SPI RAM with active HGR rendering disabled;
2. find the dependency appended to `OREGON85.UZE`;
3. preload the complete resident dependency into SPI-RAM bank 1, one 512-byte
   sector per field, while active rendering remains disabled;
4. cold-stream the exact 7,680-byte Disk-1 title into the normal bank-0 HGR
   framebuffer, still with rendering disabled;
5. enable the ordinary 280x192 HGR renderer and display the exact title for 120
   fields (about two seconds);
6. enter the title menu.

The title pixels and framebuffer/blit architecture are exact/source-concordant.
The absence of simultaneous visible-title + SD loading is a deliberate platform
safety restriction, not a claim about original Apple II timing.

## Current dependency timing

`OTDATA.BIN` is a build-time source asset only. `packrom` pads the UZE
header/program region to 61,952 bytes and appends the dependency there. The
redistributable runtime remains the single FAT-8.3 file `OREGON85.UZE`; no
separate `OTDATA.BIN` is required on the SD card.

The current dependency is 138,667 bytes total. The resident preload section is
54,784 bytes / 107 sectors and fits one 64 KiB SPI-RAM bank. At the one-sector-
per-field pacing limit, its minimum transfer interval is about 1.78 seconds.
Later landmark PCK screens and the exact boot title are in the cold section and
are streamed on demand.

A later authenticity pass can attempt visible loading again only after we have a
measured renderer-safe interval and can prove the entire SD transaction occurs
without colliding with active SPI-HGR scanline fetches.
