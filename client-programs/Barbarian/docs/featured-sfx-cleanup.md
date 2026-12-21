# Bell and voice hiss cleanup

The bell and "Prepare to die" remain 2-bit Precedent ADPCM in the local ROM.
Both recordings contain source noise, made more audible by the earlier gain
increase. Merely storing that same recording as PCM would retain its noise.
The previous fixed-reference filter search also rewarded retaining source hiss;
the new search evaluates codec output against an explicitly cleaned target.

`tools/clean_featured_sfx.py` starts from the immutable original PCM resources.
It removes rumble at 80 Hz, estimates broadband noise from quiet spectral frames,
smooths that profile across frequency to preserve narrow bell partials, and
applies a moderate spectral mask with a -22 dB minimum gain. It limits the bell
target to 5 kHz and the voice to 4 kHz. Five codec prefilters are then graded
against the same target; a 4 kHz prefilter wins both. Gentler and stronger
cleanup alternatives are listening files, not claimed perceptual winners.

Calibration passes through the actual ADPCM tables and keeps loud sections
within 0.1 dB of the preceding production output. Quiet-section RMS decreases
by approximately 9.15 dB for bell and 10.15 dB for prepare. These measurements
include any wanted sound in those quiet sections; they are not a perceptual
noise score. Decoded peaks are 96 and 112 PCM8 units from midpoint, with no
rail samples or accumulator wrap. The user can compare timbre in the WAVs.

The repeating bell needs an exact decoder-state boundary. A silent endpoint
alone allowed a newly encoded candidate to acquire DC on every repetition.
An offline dynamic-programming pass chooses a quiet 64-sample tail ending
at accumulator 128/state 0. The selected PCM input re-encodes to those bytes,
including its existing padding. All 32 tested repeats are sample-identical;
no new loop reset or runtime mixer branch is required.

Only the two existing bank ranges change. Directory offsets, encoded sizes,
all other effects, the bank's legacy tail, mixer gains and mixer code remain
unchanged. Native AVR captures exercise the actual AudioPlay, SPI bank, FIFO,
decoder and PWM output for both clips on different lanes. Full output matches
the expected decoded bytes and gain, with neutral endings and no underruns.
The all-effect codec/asset check also passes. No full gameplay/network test
suite was rerun.

The listening files in `build/featured-sfx-cleanup` include current production,
cleaned ADPCM2, cleaned ADPCM4 and cleaned unsigned PCM8 versions, plus A/B
files with the old clip followed by the cleaned ADPCM2 clip. PCM8/ADPCM4 files
are previews, not the formats used by the ROM. Playing these two effects as
resident PCM8 at the existing rate would require 32,433 extra bytes; ADPCM4
would require 10,811 extra bytes and a decoder change. The current artwork
leaves 76 SPI bytes free. A higher-bit implementation would need a new storage
or streaming plan rather than just changing the codec switch.

Production sources and reports are `data/sfx-mastered`, `data/sfx-preprocessed`
and `data/sfx-filter-search.json`. Normal builds pack the committed bank.
Explicit featured regeneration is `tools/clean_featured_sfx.py --apply` in the
SciPy environment; its immutable before-bank retains reproducible A/B levels.
Older broad mastering scripts are separate regeneration experiments and do
not automatically reproduce this featured noise profile/loop closure.

No PNG was written by this audio work. The user edited Mariana and the arena
and boss panoramas during the task; their current files were preserved and
were stable throughout the final build. PNG hashes and the focused reports
are recorded with the listening files. The local ROM is `default/BARBARIN.UZE`;
it has not been published. Flash is 61,424 bytes, static SRAM 3,601 bytes, and
SPI reservations 130,996 bytes with the latest user artwork.
