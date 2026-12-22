# Local build 133: sixty RAM tiles

The tile pool grows from 56 to 60 without reducing the 176-byte stack reserve.
The extra 128 bytes come from 112 bytes recovered in native game state and the
16 bytes left spare by build 132. Fixed SRAM is now 2000 bytes, tiles occupy
1920, and stack occupies the remaining 176. Peak measured stack remains 150,
leaving 26 untouched; every runtime ROM test explicitly enforces a 16-byte guard.

| Change | SRAM recovered |
|---|---:|
| Pack 24 normalized HUD glyphs into 12 bytes | 12 |
| Replace four 20-byte message buffers with four IDs and two wave characters | 74 |
| Keep only the two player palette inks actually consumed by native rendering | 22 |
| Omit four sound cursors unused by both native audio backends | 4 |
| Total | 112 |

Game state shrinks from 1149 to 1037 bytes. State plus carry and frame is 1040
bytes, exactly 65 Room packets. Compatibility ID advances to 133. Physical
object flags move to offset 1001; six message-state bytes follow at 1031.
Python decoding supports current compact state and an explicit build-132 map.
Portable C retains its original full-byte representation.

JoustHudChar is standalone assembly, preserving the other nibble and the
original Temp5E increment. The existing canonical 0..22 HUD alphabet becomes
normalized 0..11 glyphs, exactly as the old row packer did. It retains cached
updates, single-player masking and both players' score/life glyphs. Three player
palette functions are now assembly and retain player-life callback behavior.
Their dead Atari palette writes are removed. Retained C notes are under
`docs/reference/`; remaining production C conversion is ongoing.

Message publication stores a ROM ID and captures the two wave characters.
Rendering reads the original ROM text and applies the captured characters;
it preserves row order, alphabet remapping and callback order. Expiry clears
the ID. Timers retain all eight bits. The pending flags also retain raw byte
values and the original admission order. This preserves 255 sentinels, high-bit
skip behavior, zero underflow, invalid pending values and same-tick effects.
No timer precision or countdown cadence was reduced to reach 60 tiles.

Verification passes 469760 compact-state cases: 141312 nibble writes across all
24 positions and all neighboring bytes, 262144 pending/timer combinations,
65536 wave-byte/timer combinations, and all 768 palette-function inputs.
The message oracle compiles the retained behavioral C independently with the
older layout. Full canaries, guards, neighboring bits, r1 and callback counts
are checked. Marker-only intervals for HUD/palette fixtures are not C performance
comparisons. Tests split long sweeps to stay within the emulator cycle limit.

96 fixtures pass 384 actual AVR Frame updates against build 132. All 1173 retained
canonical bytes and game carry match, including reconstructed text and HUD.
The excluded addresses are the 14 previously removed title bytes, 22 now-unused
palette bytes and four now-unused sound cursors. Portable parity also passes
19200 frames. Relocated packed-field tests pass 49920 comparisons and 2624
scenery reads; encoded access passes 503552 comparisons on 25 valid objects.

All 9220 video fields pass, including source-pixel verification of every slot
0..59 independently on both audio backends. Worst preparation is 79080 cycles,
five more than build 132; worst composition is 100949, two fewer. Sync, cadence,
image hold and compositor-overrun checks pass. Attract and offline builds pass.
Paired play matches 138 states through 178 steps per seat, including late join,
reentry, prediction, names and BACK/QUIT; UART errors are zero.

Sound without SPI RAM still works. Both no-SPI boot configurations select synth
backend 2 and pass real audio-scope checks for all 19 effects and stop-to-silence.
SPI-loaded samples remain backend 1. Physical hardware has not been tested.

Program size falls 72 bytes to 61174, leaving 266 before the audio boundary.
The ROM remains 187904 bytes. Appended audio and four score sectors match build
132. The final rebuild is byte-identical to the tested ROM. The private kernel,
shared firmware/kernel and shared emulator executable are unchanged. Testing
uses the clean isolated OpenSSL/Timer1/GPIO CUEX at remote HEAD
70a80ad5dff491d4dab2b171fa5c2160883f5085, binary SHA
68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727.

The stress fixture now writes only the retained middle player inks. The video
checker fails immediately on a nonzero fixture exit, before processing SRAM
captures; stale captures cannot supply evidence for a failed run. Timings and
source-pixel results above come from the successful corrected full suite.

Evidence is `default/native/iteration263-verification.json`; all files under
`default/native/iteration263-build133/` are hashed. Historical live TLS remains
build-128 evidence. Score submission remains unverified because the emulator
lacks its score-service adapter. Nothing was published; public build stays 106.
