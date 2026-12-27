# Astro Stack EX scanline SPI-RAM mixer

## Current architecture

ASTROEX no longer allocates the old 524-byte `mix_buf` (two 262-sample PCM
banks). Music and SFX remain 2-bit Precedent Scaling ADPCM in SPI RAM and are
decoded directly during HSync by `customMixer/soundMixerCustom.s`.

The persistent compressed queue is deliberately the original four-byte design:

- `astro_music_fifo[2]`
- `astro_sfx_fifo[2]`

`GPIOR0` and `GPIOR1` hold the packed bytes currently being decoded. Two
one-byte SRAM latches (`astro_spi_fetch0/1`) exist only while a two-byte SPI
read is being committed; they are not additional queue elasticity.

The mixer uses a generated 195-state transition LUT. Each `(decoder state,
2-bit code)` entry contains the accumulator delta and next state, exactly
matching the C reference decoder. The table costs 1,560 flash bytes.

## Pair-aligned resources

`tools/prepare_ex_pcm.py` pads every PCM source to an eight-sample boundary by
repeating its last sample. dconvert transform 6 packs four samples per byte, so
every compressed resource is an even byte count. The HSync producer therefore
only needs a two-byte read path; there is no one-byte final refill case.

The audible padding is at most seven repeated tail samples.

## Eight-HSync SPI schedule

Music and SFX have separate refill windows:

- phase 0: seek music
- phase 1: read two music bytes
- phase 2: commit music pair
- phase 3: music/SFX packed-byte boundary work
- phase 4: seek SFX
- phase 5: read two SFX bytes
- phase 6: commit SFX pair
- phase 7: music/SFX packed-byte boundary work and deferred SFX activation

SPI command/address transfers and data reads are interleaved with the two ADPCM
decodes rather than performed after them. This is the key difference from
calling the generic SPI-RAM C helpers once per scanline.

Music begins on scheduler phase 4 with its first packed byte in `GPIOR0` and
its second byte in queue slot 1. That makes the first phase-0/1/2 pair refill
arrive before the queue is needed. SFX is synchronously prefilled with two
bytes and is activated only on phase 7 so its phase-4/5/6 refill cadence starts
aligned.

Looping music resets its SPI byte cursor and pair count while the terminal pair
is still being consumed, so the first pair of the next loop can be fetched
before the terminal packed byte finishes.

## SPI ownership

Stock Mode 3 does not need SPI RAM for background restore. The older
ASTROEX-only SPI-backed restore workaround has been removed. ASTROEX links the
normal `uzeboxVideoEngine.o` and leaves the stock Mode 3 restore list in SRAM.
At `RAM_TILES_COUNT=16`, that restore list is 48 bytes.

SPI RAM is therefore audio-only during active rendering. SD-to-SPI resource
loads are transition-time operations: they disable the scanline producer,
deassert SPI-RAM chip select, perform the copy, then resume the producer.

## UzeNet

The custom mixer retains fixed-time UART service for NETPLAY builds. RX service
is distributed across even scheduler phases and TX service across the
corresponding available phases. A music-loop cursor reset can intentionally
skip one phase-5 TX opportunity rather than overrunning the HSync budget.

## Timing status

The EX build generates a private `defines.h` with
`AUDIO_OUT_HSYNC_CYCLES=224`; BASE and the user's kernel files are unchanged.
The normal source paths are arranged around the 224-cycle equation documented
in `soundMixerCustom.s`, with the HSync rising edge reached before variable
post-edge state work.

This remains an experimental timing-sensitive path until it is built with the
real AVR-GCC Uzebox toolchain and exercised on hardware. In this development
environment the assembly is syntax-checked with clang's AVR target, the EX C
backend is host syntax-checked, and the byte-level producer cadence is modeled
by `validate_scanline_audio.py`.

## SRAM direction

The major saving is removal of 524 decoded PCM bytes. The stock 16-tile Mode 3
restore list costs 48 bytes, and the new mixer adds only small packed queues,
decoder state, pair counters and SPI state. The exact net free SRAM should be
read from the final AVR linker map before increasing `RAM_TILES_COUNT`.
