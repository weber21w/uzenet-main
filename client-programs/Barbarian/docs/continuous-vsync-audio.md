# Continuous audio through VSYNC — 23 November 2026

The private mixer previously returned without decoding/output during the nine
VSYNC whole-line slots. Timer1 interrupts continued; the skipped samples held
the DAC at its last value for roughly 0.57 ms extra each field. This periodic
hold can distort sound. Production now decodes and writes the DAC on all 262
whole-line calls, including the alternating VSYNC half-line calls.

At F_CPU=28,636,360 and 1,820 clocks per line, physical output is
15,734.263736 Hz. Media uses the nominal 60-field clock: 262*60=15,720 Hz,
replacing 253*60=15,180 Hz. Their shared physical/nominal clock difference is
unchanged. SID pitch uses exact round-to-even 10263/41920; 2464 source clocks
produce 39+293/933 samples. This preserves tuning and score speed instead of
playing the old data 262/253 faster. All three complete song excerpts match a
new independent catalog generated from the original 6502 register captures.
The original captures and frozen reference implementation remain untouched.

`platform/sfa2/mixer/three.s` uses its short PCM4 decode to leave room for an
early equalization sync edge. All modes execute a 240-cycle body. Commit
workers tail-jump to the shared return; the saturated sum needs one fewer
instruction. A one-clock kernel pad on pre/post equalization calls aligns DAC
writes with ordinary and serration lines. Linked and native tests retain sync
widths 68/136/774 and falling-edge intervals 910/1820 CPU clocks. The production
mixer explicitly requires BARB_SID=1; the legacy ADPCM4 music configuration is
not supported by this continuous 240-cycle contract.

All 24 Amiga effects are retained. `tools/build_sfx_vsync.py` linearly resamples
the immutable old ADPCM2-decoded effects by 262/253 and re-encodes ADPCM2. This
intentional resampling/re-encoding changes SFX waveform bytes; it is not a
lossless transformation of the old PCM. Clip durations increase by at most
0.253 ms from sample/padding rounding. No clip is shortened. The resulting
52,420 ADPCM bytes would exceed available SPI RAM. A lossless prefix code over
those new two-bit symbols stores them in 49,392 bytes (`BARB-SFX.DAT`). The
prefix codes are 2=0, 1=10, 0=110, 3=111, stored LSB-first.

Foreground `AudioReadSfx` unpacks chunks of at most 16 bytes. It uses a dedicated
16-byte compressed-input cache and four bytes of partial-byte state. This cache
cannot alias live FIFO data. Existing 96-byte lane rings, interrupt-owned tails,
32-byte low-water threshold, head-last publication, repeat and EOF ordering are
retained. The ISR still does no SPI or variable-length prefix decoding. New
producer routines contain no CLI/SEI or stack-pointer manipulation. The timer
safety and nested-interrupt UART exit checks remain in effect.

Equivalent SID score timing arithmetic recovered flash: P() uses the low-byte
carry, fixed short page-crossing ranges use their crossing count directly, and
the F0..F9 dispatch delay uses multiplication by 14. An exhaustive arithmetic
check and 2,826 linked sequencer fixtures preserve source timestamps/state and
operand reads. Common note fixtures save 48 parser clocks; F4 saves 215..220
against the immediately preceding already-cached F4 player. These are focused
CPU measurements excluding real read bodies, not whole-game FPS claims.

Final builds use 61,408 bytes flash (32 free) full / 58,778 (2,662 free) public;
3,654 bytes static SRAM; SPI RAM 129,397 reserved / 1,675 free. Canonical game
state and network snapshot stay 133/139 bytes. Each 243,101-byte UZE contains a
padded 60 KiB program, 512-byte header and 181,149-byte embedded asset payload
through PackRom dependency=. The old BARB-SND.DAT remains a build/reference
input; it is not a separate deployed file. The compact resident score is still
5,074 bytes, with no gameplay SD streaming.

Deploy only the chosen file, preserving its filename:

- `default/BARBARIN.UZE` full: `bc72640c5f3195d538bb326bee39b06534dde5c8a66c50cbf98ed887fe733972`
- `default/BARBCENS.UZE` public: `64ea741e4f0a115d7f73f9e4749fdc06bb1bedcfd9ca662ed6a1dd8b5eb07694`

Final verification is `build/vsync-audio/verified/final-check.json`; that
directory freezes the exact final-ROM reports. Native music checks
cover both editions, 128 exact parameter frames and 1,200 combat fields each,
with no SD reads/seeks or music/SFX underruns. Observed untouched stack margins
are 111/153 bytes in those runs. All 24 effects pass full DAC comparisons with
the new resampled ADPCM data, alternating physical lanes and checking neutral
EOF tails. A separate synthetic stress fixture runs two continuously looping
effects with music and normal gameplay rendering for 1,200 fields: zero
underruns/SD reads, 1,000 rendered frames, 12,032 real decoder calls and 168
bytes observed untouched stack margin. It seeds valid producer control fields
without injecting FIFO or SPI bytes, and uses the existing rollback sound gate
to prevent game events replacing the loops. Earlier candidate stress fixtures
were invalidated by ordinary game commands; do not use their numbers. The
linked compressed producer covers all 9,216 head/tail pairs plus
384 consumer interleavings, repeat/EOF, partial-byte carry and hostile ABI
clobbering. The three ISR sync modes pass 864 fixtures each. Native captures
show exactly 262 DAC writes per field, each 1,820 clocks apart, across VSYNC.

Timer checks cover 3,640 foreground phases and 19,831 UART cases including both
compare deadlines and the nested-interrupt exit. SPI tests retain 18 clocks
between writes and 17 before reads. Final two-console tests use the audited
`build/network-emulator/cuzebox`, five settled checksums, forced pause/resume,
cancel/disconnect, synchronized pause/quit, exact physical sync and no music
underruns. Native media tests use `/home/datastream/dev/cuzebox-ex/cuzebox`.
That newer emulator failed the separate room protocol test; the audited network
emulator passed. Do not attribute that failed run to physical hardware.

Hardware was not tested. Emulator timing/PCM equality does not replace listening
and scope checks on the actual public-display unit.
