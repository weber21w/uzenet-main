# Direct score raster: local build 57

A standalone AVR assembly path in tools/native_score_raster_avr.inc renders the
score portion directly during eight scanlines (168..175), without a RAM tile,
new font bitmap, or additional SRAM. tools/native_score_raster.py installs the
path only into Joust's generated video-engine copy. All 47 shared kernel source
hashes remain unchanged. The builder also includes both new files in source
provenance and retains three formerly hidden base tiles in the flash bank.

The existing HUD builder still supplies twelve retained VRAM glyph indices.
Scanout outputs the first six pixels of each existing eight-pixel glyph tile:
one leading spacing pixel plus the same five ink columns. The glyphs occupy
6x8 cells without scaling or changing letter shapes. The score window spans
x40..111 (72 pixels), versus the old x32..127 strip (96). This recovers 24
horizontal pixels of base artwork, reducing the black area by 25 percent.
The current mode still uses a solid black score plaque; it does not blend
transparent text or a shadow over rock behind the letters.

Other scanlines use the ordinary renderer. On the special row, x0..31 and
x128..159 retain balanced ROM/RAM fetching for lava, flames and other edge
objects; restored central base columns 4,14,15 use their flash artwork. The
existing central HUD sprite exclusion remains valid for the area the user
identified as never overlapped by sprites. No broader sprite functionality was
removed. The current title and other frontends follow the ordinary path: the
special routine is selected only for tile row 21 when the retained P marker
identifies the gameplay HUD. It supports 184/192-line profiles and leaves the
single-line startup loading path ordinary.

All pixel writes keep nine-cycle spacing, including six/eight-pixel cell
transitions, font/rock transitions and ROM/RAM branches. A balanced twelve-cycle
selector precedes the pixel routines. These cycles are taken from the trailing
blank interval, so the active picture begins twelve CPU cycles later (311
instead of 299; about 1.3 native pixels) for all rows, with the same 1,440-cycle
active width. The trailing wait changes from 31 to 19 cycles. No negative front
wait is used: sample audio already consumes that interval. Existing overflow
blanking/return, HSync, audio and UART hooks remain in place. Complete fields
remain 476,840 CPU cycles with 262 scanlines; 60 Hz video and 30 Hz composition.

Program: 61,314 bytes (+708 from public build 56), leaving 126 of the 61,440
application flash bytes. Native flash background bank: 115/128 tiles. Fixed
SRAM stays 2,288 bytes with 49 RAM tiles and 240 stack bytes. Score text uses
zero RAM tiles and no extra call-stack frame beyond ordinary scanline entry.
The appended 123,804-byte arcade sample pack stays at UZE offset 61,952, total
185,756 bytes; spiram=2 and sd=fast metadata retained. Shared firmware untouched.

Validation: 14 standard scenes, totaling 5,720 fields (300 per ordinary case,
800 ten-bird and 1,320 ground-bird fields). All source/DAC pixel comparisons,
9-cycle pixel holds, sync, composition deadlines and alternating-field cadence
pass. Additional 300-field score fixtures with sample and synthesized audio
cycle all digits, blank and L through the score indices, with four RAM edge
cells. The synthesized test forces the final pixel white to verify its complete
hold before blanking; priority stress also passes with synthesized audio.
Minimum video-fixture untouched stack guard is 54 bytes.

The actual paired-ROM test passes 104 completed-state matches (144 steps on
each peer), late join at step 40 with a 61-field transfer, both-seat quit and
re-entry, solo game-over wave-1 restart, prediction isolation and mixed sample/
synth audio. UART errors: zero; maximum line deviation: two cycles. Paired
stack guards remain 48 bytes. Physical hardware testing is not claimed.

ROM SHA256: 8d4d7146782f7da3aeeb4ae7765c4968be1087025b8f0d4718b79d36970a5fb0.
Source provenance: 0b1e627e096e6ac656ed0e0f45a8116ecaf284e9e6a0547c17506f222b5cd52b.
Report: default/native/iteration186-verification.json.
Archive: default/native/iteration186-build57/.
Comparison image: default/native/iteration186-build57/score-before-after.png.

Local only. Public UzeNet remains build 56.
