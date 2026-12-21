# Pass 19 — 96x64 SRAM framebuffer + selected-skill marker

## 96-pixel playfield without changing renderer architecture

The gameplay bitmap grows from 92x64 to 96x64 at 4bpp. It remains a complete
ATmega644 SRAM framebuffer. A frame is still built as:

```
64 sequential world-row reads from SPI RAM
-> composite lemmings/cursor/hatches/exits in AVR SRAM
-> publish one immutable SRAM frame
-> copy that complete frame to the SPI repeat buffer after active video
```

No direct-to-SPI compositor and no lower rendering cadence were introduced.
Each world row grows only from 46 to 48 bytes. The framebuffer/backing copy grows
from 2944 to 3072 bytes, so Pass 19 moves 256 more SPI bytes per newly rendered
frame than Pass 18.

## 13/14-clock packed-pixel cadence

A 96-pixel line at a uniform 14 clocks/pixel would have added 56 active clocks.
Instead, the packed-byte loop removes one filler clock. Each pair is 27 clocks:
the high nibble is held for 13 clocks and the low nibble for 14. Therefore:

```
Pass 18: 46 packed bytes * 28 clocks = 1288
Pass 19: 48 packed bytes * 27 clocks = 1296
```

Only eight clocks are added to active video, and eight are removed from each
line tail. The first-pixel phase, 128 physical bitmap scanlines, 16 HUD lines,
and 1820-cycle scanline cadence remain unchanged.

## SRAM reductions

The extra four pixels cost 128 static framebuffer bytes. Pass 19 reclaims 97
static bytes elsewhere:

- LemState 12 -> 10 bytes: 48 bytes across 24 lemmings.
- live skill inventory aliases LevelMeta.skills: 8 bytes.
- eight mode/boolean fields packed into two bytes: 6 bytes.
- mouse button/presence/acceleration state packed: 2 bytes.
- DataFile shared SD scratch 64 -> 32 bytes: 32 bytes.
- selector mouse accumulator s16 -> s8: 1 byte.

Net source-level static increase versus Pass 18 is therefore about 31 bytes.
The final avr-size output remains authoritative.

The full world loader also drops a redundant local LevelMeta that was read and
never used. This reduces peak stack usage during a full level reconstruction by
roughly 100 bytes without changing any data or validation behavior.

## Selected-skill indication

The 224x16 HUD now places a permanent `>` tile in the cell immediately right of
the selected skill. The selected icon alternates between selected-yellow and its
normal/disabled color every 16 display fields (about 1.9 Hz). The numeric skill
count never blinks, and the arrow remains visible through both phases.

## Music/load behavior

Pass 18's load-safe policy is unchanged: selector has no music, title music is
hard-cut before selector metadata/preview reads, and all music is stopped before
full world loads. STREAM-RAM still uses a 16-byte kernel song ring and the
frame-start SD/SPI arbitration from Pass 17a.
