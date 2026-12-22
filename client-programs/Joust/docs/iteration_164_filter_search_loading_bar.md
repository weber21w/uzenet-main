# Iteration 164: filter search and one-line loading bar

Local v1 development build 36; unpublished. Public build 34 is unchanged.
Includes iteration 163's replacements of all remaining 7800 recordings with
arcade transporter fade, cliff destruction and rider-mount captures. Their
finite capture and shared-event limitations remain documented in iteration 163.

## Host filter selection

tools/optimize_adpcm_filters.py evaluates 14 candidates per clip: existing
encoded bytes, newly encoded unfiltered PCM, and second/fourth-order Butterworth
filters at 2, 3, 4, 5, 6 and 6.5 kHz. Filtering is zero phase, with unchanged
gain, duration, sample count, rate, decoder and voice storage. Originals remain
untouched. References are authenticated source WAVs (arcade captures or the
original WAV archive), not previously decoded ADPCM. The baseline game-start
quiet-tail trim is retained.

Every candidate is encoded and decoded by the actual fast16 host codec and
compared against the SAME unchanged source. Thus deleted treble is penalized,
not removed from the grading reference. The fixed heuristic is:

    loss = .60 * spectral NMSE
         + .25 * (log spectral RMSE dB / 30)^2
         + .15 * waveform NMSE
    grade = 100 / (1 + loss)

STFT size 256, overlap 192, log floor -50 dB relative to source peak. No level
normalization, time realignment or candidate-specific reference filtering.
This is an engineering proxy for listening quality, not a validated perceptual
model or a measured improvement in human preference. Auditioning still matters.
Identity, silence and deleted-treble tests prevent obvious grading errors.

The existing bytes always remain eligible and win ties. The search selected a
lower-loss candidate for 15 clips and kept four unchanged. A second complete
run produced a byte-identical pack. All clip lengths and the pack size remain
unchanged: 123,804 bytes, leaving 7,268 bytes of 128 KB SPI RAM. Filter names,
all candidate component scores, source hashes, tool versions and script hash
are saved in default/audio-optimized/filter-search.json and manifest.json.

Reproduce (Python environment with tools/audio_filter_requirements.txt and
ffmpeg; original source archive location can be overridden with --archive):

    python tools/optimize_adpcm_filters.py
    python tests/audio_filter_tests.py
    make -C default AUDIO_PACK=audio-optimized/JOUST.SFX PACKROM=/path/to/packrom

The source pack before selection is default/audio-complete-v3-arcade. Production
default/audio-complete contains the selected bytes. Do not optimize previously
decoded preview WAVs. Every clip has reference/before/best WAVs for listening.
filter-audition.wav plays skid, pterodactyl intro and flap, each in the order
reference / before / selected, separated by silence.

## Startup raster

The progress bar appears as soon as SPI RAM is detected, with no one-second
threshold. One native scanline shows a white track and red completion from
left to right. The first half represents SD-to-SPI copy; the second half covers
full CRC verification. No font, sprite composition or full-screen raster runs.

Two borrowed RAM tiles hold white/red pairs; VRAM supplies 20 progress steps.
The SD sector owns tile bytes 0..511, the bar owns 512..575, and the borrowed
startup stack grows down from the far end. Nothing adds permanent SRAM.
The 48-byte guard after the bar remains intact during the actual loader.

The private Mode 13 generator now loads render_lines_count instead of an
immediate constant, with its extra instruction cycle removed from the entry
wait. This permits the one-line startup raster while preserving 184-line game
timing. Palette and full raster restore before the title. No shared firmware,
sample decoder, SPI cursor layout or hsync mixer changes.

## Verification

tools/check_loading_bar.py exercises the actual ROM loader, checks monotonic
progress and exact white/red VRAM/palette values, photographs the real raster
at three points, checks only one native scanline is lit (two screenshot rows),
checks left-red/right-white pixels, verifies the borrowed-stack guard, exact
SPI copy and restoration to 184 rendered lines. Images inspected visually.

Actual-ROM audio checks pass with both voices, all replacement/state clips,
exact embedded SD-to-SPI copy and no-BL5 silent startup. All 13 rendering scenes
pass with zero pixel/sync/cadence/admission errors or compositor overruns.
Paired networking passes 105 matching states, 64 late-join transfer fields,
solo wave-one restart, both-seat re-entry and quit; zero UART errors, 60 Hz.
Audio/network stack guard 48 bytes; at most two cycles of line deviation.

Program: 52,790 / 61,440 bytes (8,650 free). Fixed SRAM 2,284; 49 RAM tiles;
244 stack bytes, unchanged. JOUST78.UZE is 185,756 bytes with all sound embedded
at byte 61,952. Sources and pack provenance match the tested ROM. Evidence:
default/native/iteration164-verification.json; exact ROM/ELF/HEX archived in
default/native/iteration164-build36. Hardware listening/testing remains pending.

Future release source archives must include the optimizer, requirements,
default/audio-complete-v3, audio-complete-v3-arcade, arcade-complete captures and
filter-search provenance along with the selected internal audio-complete input.
No separate SFX sidecar should be publicly distributed.
