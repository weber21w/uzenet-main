# Pass 6: 280x192 renderer + Oregon custom audio shell

## Purpose

This pass keeps the first display test intentionally narrow: show the original decoded **L0** Oregon Trail scene at 280x192 from SPI RAM.  The change from pass 5 is audio integration.

The stock Uzebox sound-engine objects are **not linked**.  Oregon Trail supplies `audio/oregonAudioCore.s`, which provides the small kernel-facing state and the exact `update_sound` / `process_music` hooks required by the generic video engine.

The current custom core outputs silence.  That is deliberate: it removes the stock mixer as a build/timing variable while preserving fixed slots where a tiny Oregon-specific mixer can be added after video is stable.

## Build

Expected tree layout:

```text
uzebox/
  kernel/
  bin/
  demos/
    OregonTrail/
      audio/
      default/
      videoModeApple2/
      ...
```

Build with:

```sh
cd uzebox/demos/OregonTrail/default
make clean && make
```

If the folder name differs, override `VIDEO_MODE_PATH` as before.

During a normal build you should now see:

```text
Oregon custom audio timing: PASS
Oregon Trail project preflight: PASS
Audio ABI: Oregon custom inline timing core present
```

There should be **no** compilation of either:

```text
uzeboxSoundEngine.c
uzeboxSoundEngineCore.s
```

## Why `SOUND_MIXER=1` is still defined

`SOUND_MIXER=1` selects the kernel's **INLINE timing ABI** in `defines.h`; it does not mean the stock inline mixer implementation is linked.  With channel 5 disabled and UART at its normal zero setting, that ABI reserves 144 cycles for `update_sound` on HSYNC.

Our own `oregonAudioCore.s` fills exactly that contract.

This also avoids the VSYNC mix buffer completely.  There is no `mix_buf`, `mix_pos`, or `mix_bank` in this build.

## Kernel-facing custom audio state

The generic kernel still initializes a few low-level mixer fields during boot.  The custom core therefore exports:

```text
sound_enabled
mixer
tr4_params
tr4_barrel_lo
tr4_barrel_hi
update_sound
process_music
```

`mixer` reserves the full 28-byte C-visible `MixerStruct` footprint for four 6-byte channels plus the two trailing 16-bit PCM bookkeeping fields.  This is only compatibility/state storage; the stock mixer semantics are not used.

## Audio timing proof

The source-level checker `tools/verify_oregon_audio_timing.py` verifies the current silent shell:

```text
pre/post-EQ SYNC rise : 68 clocks from CBI
HSYNC SYNC rise       : 136 clocks from CBI
HSYNC update_sound    : 144 clocks including RET
EQ update_sound       : 143 clocks; COMPB restores SYNC
```

The 144-cycle HSYNC contract is what the generic Uzebox video engine subtracts before entering a video mode.  Keeping it exact means future audio work can replace the reserved delay cycles without retiming the 280x192 renderer.

## First expected visual result

As before, the test should display the real decoded **L0** scene:

- 280 x 192 logical pixels;
- six Apple-II-style colors;
- 40 HGR source bytes per scanline from SPI RAM;
- 4 AVR cycles per output pixel;
- 1,120 active-video cycles;
- 1,510-cycle custom renderer and 1,820-cycle HSYNC-to-HSYNC envelope.

The test still embeds L0 in flash only to isolate filesystem loading from the first renderer bring-up.  It initializes SD first, initializes SPI RAM, copies L0 to SPI RAM, verifies both ends of the copy, and then enables all 192 render lines.

## If the next build fails

The useful output is now any assembler/linker error after `Audio ABI: Oregon custom inline timing core present`, plus the final `avr-size` output if it reaches the link.

If it links, inspect `bin/OregonTrail85.lss` and test the ROM in CUzeBox or hardware.  Audio should be silent at midpoint; any buzz at this stage is evidence of sync/PWM timing trouble rather than intended sound.

## After a stable L0 picture

The planned audio implementation is deliberately small:

1. two phase-accumulator tonal voices;
2. one LFSR noise/SFX voice;
3. saturating or carefully biased 8-bit mix to OCR2A;
4. simple frame-rate note/envelope control in `process_music`.

Those operations will be fitted into the existing 144-cycle `update_sound` budget.  No VSYNC sample buffer or stock MIDI/patch player is required.
