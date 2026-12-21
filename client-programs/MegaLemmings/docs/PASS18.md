# Pass 18 — 92x64 playfield and load-safe music cuts

## Resolution

The gameplay bitmap grows from 80x64 to 92x64 at 4bpp. The renderer architecture
is unchanged: the 512x192 world is read row-by-row from SPI RAM into the single
AVR SRAM framebuffer, all lemming/UI compositing happens in SRAM, a completed
frame is scanned once directly from SRAM, and foreground copies it sequentially
to the SPI repeat buffer after active video retires.

This keeps 64 world-read transactions per game frame. The only transfer growth
is 40 -> 46 bytes per viewport row and 2560 -> 2944 bytes for the repeat copy.
There is no direct-to-SPI compositor and no deliberate frame-rate reduction.

The palette is 16-byte aligned in flash. `ZH` is loaded once per bitmap row,
removing two clocks from each palette lookup. Bitmap pixels therefore use a
14-clock cadence: 92 * 14 = 1288 active clocks versus Pass 17a's 80 * 16 = 1280.
The first-pixel phase stays unchanged and each bitmap line tail is shortened by
8 clocks. Logical height remains 64 and each source row is still emitted twice.

## SRAM

- framebuffer: +384 bytes (2560 -> 2944)
- remove redundant `LemState.active`: -24 bytes across 24 lemmings
- one-time world reconstruction chunk: 64 -> 8 bytes, -56 bytes
- expected net static increase versus the user's Pass 17a build: +304 bytes

Using the reported Pass 17a 3501-byte static result gives an estimate of about
3805 bytes static / 291 bytes remaining before stack. Only the real AVR link/map
is authoritative. The Makefile retains its warning below 420 bytes of free SRAM.

## Music transitions

The level selector is intentionally silent. Entering it hard-stops title/result/
game music before any metadata or preview SD seek. Returning from the selector
to the title restarts title music.

Full world reconstruction also calls `Audio_StopMusic()` before taking the long
SPI reservation. Level music is selected only after the world load completes
and `displayReleaseSpi()` has returned ownership.

The stock `StopSong()` fades channel envelopes. `Audio_StopMusic()` preserves
priority SFX, invokes the normal stream shutdown, then immediately clears all
non-priority music-track playback/envelope state and mixer volume. This prevents
a held note from ringing through selector or loading work.

## Data

`MEGALEMM.DAT` is unchanged from Pass 17a. UZLP v6, UZMU v1, the 25 curated
levels, 100 level streams, and 19 music streams are unchanged.
