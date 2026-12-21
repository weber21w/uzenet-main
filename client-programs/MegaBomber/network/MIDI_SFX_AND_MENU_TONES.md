# MIDI build 25 candidate: approved effects and title/menu tones

The approved second sound-effects revision is installed. S07 now uses the
same shorter, two-layer landing sound as X01. Title and setup/menu music use
revised instrument tones derived from the original SNES samples. The note
sequences, timing, velocities and packed MIDI streams retain their bytes.

| Review ID | Installed sound |
| --- | --- |
| S07 / X01 | Shared tonal landing plus its existing short noise layer; the tonal tail decays progressively faster |
| S08 | Tonal bomb placement, replacing the noise routing |
| S09 | Original pause pitches with separate native lower/upper pitch curves |
| S15 / X02 | Tonal cart-stop/block-drop knocks; the existing gameplay volumes/retrigger flags remain distinct |
| V02 | Approved B version of the hurry-up vowel/rhythm |

S17 is the applause during the final whole-match winner celebration. It is
not an ordinary round trophy. S06 retains its previous patch.

## Title and menu instruments

Dedicated title bass/chord and menu keyboard pages blend the original BRR
attack cycles with their sustain loop. Each blend retains its old peak scale
and removes DC. The title lead retains its existing waveform. No stage
instrument shares a changed page: arena slot 22 still contains the separate
alternate rhythm wave, and arena slot 23 contains the new hurry-up vowel.
The title retains its own 25-page bank; arenas use 24 pages.

A native assembly phase helper reduces field-rate pitch modulation during
title/menu playback while retaining the previous mean pitch, within integer
step rounding. It runs only for those scenes and skips effects. No extra
music waveform pages or persistent SRAM are allocated. The hurry-up effect
separately adds its dedicated 256-byte vowel page.

The tone generator starts from the original BRR loop on every run. Two
successive regenerations produce identical accepted asset bytes. The
profiles in `data/music/approved_sfx_round2.json` and
`data/music/menu_title_tones.json` preserve the accepted settings when the
general asset generator runs.

## Cache and stack

The original 16-byte SPI RAM music cache remains. Its fixed bank-0 refill now
uses inline AVR assembly without nested calls or register pushes, recovering
six bytes on the refill stack path. All SPI transfers wait at least 17 CPU
cycles for the configured 14 MHz bus. A native exhaustive fixture verifies
131,072 reads: every bank-0 address followed by a cache hit, including all
4,096 cache-page boundaries. This change is conditional on the MIDI resident
build. It adds no SRAM and does not change the immutable prefix or SPI sprite
bank layout.

Music note starts now use a leaf AVR `TriggerNote` routine with no pushes or
nested calls. It preserves effect priority, remembers channel-5 music during
an effect, handles note-offs and noise initialization, and resets a new lead
note's slide. Compile-time assertions fix its track/mixer ABI. A native
fixture compares all resulting track, mixer, remembered-note and slide bytes
with the retained C implementation over 14,640 cases: all 61 patches and five
channels, multiple pitches/volumes, active/inactive notes and effect priority.
This removes another six saved registers from the note-start stack path.

## Listening and packaging

`build/MegaBomber-title-menu-tones-build25.zip` contains an offline player,
short original/build-24/build-25 comparisons, and complete title/menu tracks
for all three versions. Revised recordings come from actual AVR OCR2A writes,
without normalization or EQ. The console's physical analog filter is omitted;
the SNES reference volume is not calibrated to the Uzebox volume.

The candidate game is one padded `MGABMBER.UZE`, 2,072,064 bytes. Packrom's
`dependency=` payload contains every arena, music stream, sprite bank and
metadata page. Deployment requires only this `.uze`, with the existing
128 KiB SPI RAM requirement. Build 25 peers must use the same candidate.
The current public catalog remains build 24 until this candidate is published.

SHA-256: `a6d6b211b6a27067f909a5fedc5fd63b69a94225cd2537b116e87454e6a8fad6`.
Minimum free program space is 188 bytes; the smallest static stack reserve
is 210 bytes, both on MAP5. Static reserve is not a worst-case runtime proof.

Validation evidence is collected in `build/midi-sfx-round2/acceptance.json`.
The paired map fixture waits for 24 actual gameplay ticks on both clients
before measuring steady updates. PLAYING is set before the blocking initial
fade completes, so the previous fixed wall-clock wait could count startup
fields in the gameplay rate. The steady threshold remains 59 updates/s on
each client over at least 120 logical ticks per map.

The final cycle-budget run uses `MB_TEST_PACED=1`: both emulators advance one
complete video field, then pause together while the localhost Room services
requests. Field cycle counts, the UART byte clock, bot planning, rendering and
music stay unchanged. The host was fully occupied on all six available CPUs;
both the released build 24 and the candidate lost wall-clock synchronization
when their emulators ran independently. Paced results qualify native work per
60 video fields, not wall-clock presentation speed or WAN response time.

## Final validation

The final UZE passes all 30 layouts and 7,200 flash-page CRCs. All 29 local
maps and three trophy transitions pass. Both clients in the paced paired
sweep complete every arena at 60.0 logical updates per 60 video fields, with
distributed CPUs active. Every arena transition writes exactly its bytewise
changed-page count. Three shared trophies, setup and a same-map new match
preserve the arena flash CRC and write count. SANDMAN's 16-byte guard remains
untouched; its initial 600-field check measures 60.0/59.9 updates per 60 fields.

The installed six effect fixtures each match all 80,777 approved audition
samples exactly, and eight effect/music-restoration cases pass. Both battle
themes and their fast versions each retain 352,480 identical native samples.
Full title/menu captures have no DAC clipping. Native validation also passes
the 14,640 note-state comparisons, 131,072 cache reads, 120 sprite-pixel cases,
ten forced SPI/Hsync boundaries, 360 header guards and 24 bell curves. The
final package, recordings and evidence paths are tied together in
`build/midi-sfx-round2/acceptance.json`.

## Build 26: title percussion and instrument envelopes

The next local candidate lowers all 230 title percussion note velocities to
65% of their prior value. Title bass, lead and chord patches 36–38 now have
stronger initial decays and controlled tails. Their natural envelope zeros
occur at fields 32, 90 and 60 respectively, before their final cuts.

The menu previously used two flat envelopes: keyboard patch 35 and sine
patch 27. Patch 35 now decays naturally to zero at field 41. Only the SETUP
score replaces program 27 with the existing decaying sine program 55, whose
waveform is the same; it reaches zero at field 58. Other uses of program 27
retain their settings. No new patches, waveform pages or SRAM are allocated.

The persistent settings live in `data/music/menu_title_envelopes.json`.
`tools/polish_menu_envelopes.py` applies the four envelope changes and rebuilds
the combined music image. `build_music.py` always transforms the original
sequences, making regeneration idempotent. The general instrument fitter
also preserves the envelope profile. Score lengths, offsets, notes and timing
stay unchanged. All nine other songs retain their exact bytes, and every
other patch and waveform retains its data.

All 30 layouts and 7,200 page CRCs pass on build 26. Native tests verify the
five monotonic decay curves, full unclipped title/menu recordings, and exact
audio preservation for both battle themes and their fast versions. Local
gameplay remains at 60 updates/s; three trophies, setup and a same-map new
match perform zero flash writes. The engine and loader retain their build-25
qualification. Evidence is in `build/midi-menu-envelopes/acceptance.json`.

The single padded UZE remains 2,072,064 bytes, with 188 bytes minimum free
program space and 210 bytes minimum static stack reserve. Build 26 SHA-256:
`bb52b21cdc80ed0b743216a9a7fc47549a92d4c87002ffa81c64128d1bdd69ed`.
`build/MegaBomber-title-menu-envelopes-build26.zip` includes an offline player,
before/after excerpts and complete SNES/build-25/build-26 tracks, recorded
without normalization or EQ. Build 26 is a local preview.

## Build 27: instrument levels and source-note audit

Title tonal note velocities increase 20%, and SETUP tonal velocities increase
25%. Drum velocities, envelope streams and all waveform samples retain their
build-26 settings. Native complete-track RMS rises about 1.34 dB for TITLE and
0.90 dB for SETUP. A 25% title trial clipped two DAC samples in one retained
phase case; the final 20% boost passes six full-track phase checks covering
3,276,603 DAC writes with no clipping.

The source audit uses the project's Super Bomberman 5 SPC files and DSP
register traces. Every played tonal note-on matches an active source voice
within the half-frame scheduling quantization: 244 TITLE and 289 SETUP notes.
Post-key-on pitch snapshots agree with the captured note pitches. Source BRR
loop periods determine frequency, and comparisons use the actual AVR sample
clock and native oscillator steps.

Earlier integer note selection left median absolute tuning errors around
42.8 cents in TITLE and 37.1 cents in SETUP. Instrument-specific tuning now
reduces those medians to 1.36 and 2.96 cents, with maxima of 5.23 and 10.04
cents. Five late SETUP bass notes require different lookup values, including
one below the former arbitrary minimum note 24. `menu_title_tuning.json`
records the calibration; `polish_menu_tuning.py` regenerates its assembly
selector and the two source-derived sequences. The 44-byte selector occupies
unused immutable-prefix space. It runs for title/menu music and leaves effect
priority and battle playback excluded; twelve native checks confirm the
selected steps and those exclusions.

The main title bass/lead/chord waves derive from TITLE BRR samples 2/3/4.
Menu bass and keyboard derive from SETUP samples 2/9. The shared sine is
byte-identical decoded BRR data in TITLE, SETUP and Bombing Melee. The two
brief opening title bell notes still reuse the trophy bell waveform, and
percussion uses Uzebox noise synthesis. These are 256-sample periodic
approximations, with four tonal oscillators plus noise reducing the original
eight SNES voices; source echo/interpolation and every doubling are not
reproduced.

All nine other music streams retain their bytes. Both battle themes and
their fast versions retain their native audio; final level adjustment changes
only 244 TITLE score bytes relative to that verified build. All 30 layouts
and 7,200 page CRCs pass. The final private paired run reaches 60 updates per
60 paced video fields on both clients, keeps the 16-byte stack guards intact,
and completes three shared trophies, setup and a same-map new match with zero
flash writes. Evidence is in `build/midi-menu-balance/acceptance.json` and
`source-audit.json` in that directory.

The package remains one padded 2,072,064-byte UZE. No waveform pages or
persistent SRAM are added; minimum program margin and static stack reserve
remain 188 and 210 bytes. Final SHA-256:
`f7ced1c592b2ad18257790808e631ba4cca9f51ef0d6a800f5c8d8d560a33062`.
`build/MegaBomber-title-menu-balance-build27.zip` contains full SNES/build-26/
build-27 tracks, before/after excerpts, a focused late-bass comparison, an
offline player and the source audit. Build 27 is a local preview.

## Build 28: restore the missing title melody

The title reducer preserved the lower melody but let louder, held chord
voices occupy both remaining accompaniment oscillators. Almost the entire
upper bell melody and every sine fill disappeared. The build-27 membership
audit established that retained notes had source pitches; it did not establish
that the complete melody survived. The new independent coverage audit starts
with every original SPC key-on and requires its attack at the corresponding
rounded 60-Hz onset in the packed music bank.

| Source part | Build 27 retained onsets | Build 28 retained onsets |
| --- | --- | --- |
| Upper bell melody | 1 / 111 | 111 / 111 |
| Lower melody | 116 / 116 | 116 / 116 |
| Sine fills | 0 / 10 | 10 / 10 |
| Bass | 63 / 63 | 63 / 63 |

Title-only allocation now prioritizes both melody instruments and the sine
fills before chord doubling. One chord tone fills the fourth oscillator when
available; the original three-note chord voicing is still reduced. Instrument
waves, envelope commands, tuning and drum velocities retain build 27's values.
The bass source gain is trimmed 6% to provide headroom when both melody parts,
a sine fill and percussion overlap. The complete native title and three
retained-phase cases pass with no DAC rail samples. The latter cover 1,070,190
DAC writes; peaks are 127, 113 and 118 counts from the midpoint.

The revised TITLE stream is 2,167 bytes, up from 1,811; the complete bank is
36,798 / 36,864 bytes. All ten other packed song streams retain their exact
bytes, including the menu and both battle themes and their fast versions.
Regeneration preserves the final bank and offset header exactly. No new
patches, wave pages, runtime buffers or engine code are required.

A native debugger fixture observes all 565 score note calls at the existing
AVR `TriggerNote` entry, comparing channel, patch, pitch and velocity against
the packed SPI RAM stream, including every note-off. It separately validates
three existing channel-5 resume calls, and verifies that the song terminates.

All 30 layouts and 7,200 flash-page CRCs pass. The exact final package runs
MAP5 at 60 local updates/s and completes three trophies, setup and a same-map
new match without flash writes. The smallest program margin and static stack
reserve remain 188 and 210 bytes. This score-only revision does not repeat the
previous build's complete 29-map paired performance sweep.

The single padded UZE remains 2,072,064 bytes, containing its packrom
`dependency=` payload. SHA-256:
`5f3ed8cb106cef57ceaf01bb840ec6bd67c7b0708fd28e44bf75cf854ee6ad25`.
The frozen preview is `build/midi-title-melody/final/MGABMBER.UZE`; both
network peers must use build 28. The public catalog remains build 24.

`build/MegaBomber-title-restored-melody-build28.zip` contains full previous,
restored and SNES title recordings, a 12-second-each comparison, an offline
player and the source coverage/headroom reports. Recordings use actual AVR
OCR2A writes, without normalization or EQ. Source pitch checks concern note
onsets; one restored sine note has an additional SNES pitch movement after
key-on which is not reproduced. Coverage, native playback, layout and local
gameplay evidence is collected in `build/midi-title-melody/acceptance.json`.

## Build 29: restore the menu's pitched pluck

SETUP sample 0 is a pitched, non-looping instrument. The previous converter
treated every unmapped sample as percussion, so this entire line became
noise accents. Its fundamental period is 42 source samples; its attack has
strong upper harmonics. The main phrase starts at about 8.98 seconds.

The converter now preserves all 76 primary pluck attacks on source voice 4,
all 64 primary sine attacks, all 110 bass attacks and all 40 keyboard attacks.
Sine delay notes retain either their attacks or a sounding unison. Further
pluck delay copies use remaining voices, with the primary melody ahead of
its echoes. The bass has explicit priority even when it rises above the
keyboard's pitch. The one-shot sample's natural end releases its allocator
slot without waiting for a DSP KOFF; the release is guarded by source-note ID.

New program 61 uses the existing SNES-derived guitar waveform 16 with a
separate short pluck envelope and 242/256 tuning. It approximates the source
instrument's changing harmonic color; it is not a new exact BRR waveform.
Its source gain is 90% to retain mixer headroom. All preceding patches and
wave pages retain their exact data. The 20-byte patch stream occupies unused
resident prefix space, avoiding a 256-byte alignment expansion in MAP5. The
resident prefix ends at 0x13fc; program and static stack margins remain 188
and 210 bytes. No new runtime SRAM or waveform pages are allocated.

The lossless packer now chooses simultaneous channel-group order across
frame boundaries using dynamic programming, reducing repeated status bytes.
Every per-channel event, frame and marker remains identical in all ten other
songs. SETUP also omits redundant program changes after rests. Its new packed
stream is 2,572 bytes, up from 2,144; savings elsewhere let the complete bank
fit in 36,754 / 36,864 bytes, 44 bytes smaller than build 28. The AVR format,
decoder, 16-byte cache and SPI RAM streaming are unchanged.

Native validation compares 661 menu note calls, including every note-off and
the next loop's reset events, against the packed SPI RAM data. All 14,880
note-starter equivalence cases pass across 62 patches and five channels.
The complete title remains bit-identical to the approved build-28 recording;
both battle themes and their fast versions retain 352,480 identical samples
each. The full menu and three retained-phase cases have no DAC rail samples.
The phase cases cover 2,206,413 DAC writes, with peaks 107, 118 and 113 counts
from the midpoint. All 30 layouts and 7,200 page CRCs pass, and MAP5 runs at
60 local updates/s with three trophies and a same-map match writing no flash.

The private paired MAP5 check also completes three remote-advanced trophies,
setup and a same-map new match without flash writes. Both clients reach 60
logical updates per 60 host-paced video fields with separate CPU ownership;
their 16-byte stack guards remain untouched. This qualifies native work per
field, not wall-clock emulator speed or WAN behavior. The complete 29-map
paired sweep is not repeated for this audio revision. Native pluck checks
also confirm three pitch increments, effect-priority exclusion, waveform 16
and the monotonic envelope reaching zero at field 20.

The candidate is one padded 2,072,064-byte UZE containing its complete
packrom `dependency=` payload. SHA-256:
`d7552db3dd8fa4fd2709360d74f4e23a2855e404a637f6d80e99944c37ef6a45`.
The frozen preview is `build/midi-menu-melody/final/MGABMBER.UZE`; both peers
must use build 29. This is a local preview; the public catalog remains 24.

`build/MegaBomber-menu-restored-melody-build29.zip` includes an offline player,
full previous/restored/SNES menu tracks and an 8.3–20.3-second comparison.
Recordings come from actual AVR OCR2A writes, without normalization or EQ.
Coverage, packing, native playback, headroom and gameplay evidence is collected
in `build/midi-menu-melody/acceptance.json`.

## Opening-menu static diagnosis after build 29

Native opening solos confirm a bass artifact despite ample numeric headroom:
the bass alone peaks 35 DAC steps from center, and a held note peaks 31.
All 29 jumps of at least five DAC steps in the held-note WAV align within
0.1 ms of a fixed video-field phase. The source is the nine-sample phase
correction applied in one jump around the audio blanking interval; it occurs
without note starts or envelope changes. This identifies one contributor,
not necessarily every component of the user's reported noise.

A private debugger audition spreads the correction across active samples:
for original step S, q/r = divmod(9*S,253), active step becomes S+q, and the
phase correction becomes r. Thus 253*(S+q)+r = 262*S exactly. Every observed
end-of-field bass phase is identical to the original in both a held note and
the opening score. Notes, mean pitch, waveform and envelope remain unchanged.
Large held-note jumps fall from 29 to 1; the largest gap jump falls from 11
to 5 DAC steps. No game instructions, assets or ROM files are changed.

`build/MegaBomber-menu-static-diagnosis.zip` contains an offline player,
opening solos, bass-free mix, and current/distributed-timing auditions.
Solo bass and held-note comparisons use labelled 2x linear audition gain;
full mixes retain native level. The candidate is a private SRAM timing test,
not an installed build. Evidence is in `build/midi-menu-static/diagnosis.json`,
`isolation.json` and `clock/verification.json`.

## Build 30: compiled AVR bass clock smoothing

The successful timing experiment now runs in AVR assembly during menu music.
For calibrated bass step S below 512, the helper divides 9*S into 253*q+r,
uses step S+q during active audio samples, and applies phase correction r.
The total remains exactly 262*S per field. All 110 menu bass notes, keys
23–41, use this path. Scale 240 remains unique to bass program 28; effects,
noise, inactive voices, invalid notes, other instruments and larger steps
retain their original handling. The bounded divide takes at most 19 attempts.

The helper uses registers and one additional return address, with no new
persistent SRAM or buffers. Placing its 64 bytes after the aligned wave bank
keeps MAP5's remaining program margin at 124 bytes; static stack reserve
remains 210. The immutable resident prefix and complete title UZE retain
their exact bytes. All scores, offsets, tuning data, wave pages and patch
envelope streams retain their build-29 bytes. MIDI still streams from SPI
RAM through the existing 16-byte cache.

Native arithmetic validation passes 291,032 cases: every 16-bit step on bass
and generic paths, plus all 62 programs, five channels, note bounds, effect
priority, muted and stopped voices. The assembled scanline mixer/UART timing
is unchanged. The compiled held-bass and opening-menu recordings match every
one of the diagnostic audition's 88,120 and 176,240 samples. The held-note
large-jump count falls from 29 to 1, with maximum gap jump reduced from 11 to
5 DAC steps at the same peak level. This addresses the identified bass phase
artifact; it does not establish that every perceived noise source is removed.

The full menu and three phase cases have zero DAC rail samples, with peaks
112, 115 and 111 counts from the midpoint in those cases. The full approved
title retains identical native audio, and both battle themes plus their fast
versions each retain 352,480 identical samples. All 30 layouts and 7,200 page
CRCs pass. MAP5 local gameplay reaches 60 updates/s and three trophies plus
a same-map match perform no flash writes. A private paired MAP5 run reaches
60 logical updates per 60 host-paced fields on both clients, preserves the
16-byte stack guards, and completes three remote-advanced trophies, setup
and a same-map match without flash writes. This qualifies native work per
field rather than host wall-clock emulator speed or WAN performance; the
complete 29-map paired sweep is not repeated for this revision.

The preview remains one padded 2,072,064-byte UZE with its complete packrom
`dependency=` payload. SHA-256:
`c395305f90e53847375510eb47f5bc41bfbb7f3a507ac9786f7e91322be26de7`.
The frozen file is `build/midi-bass-clock/final/MGABMBER.UZE`. Both peers must
use build 30. It is a local preview; the public catalog remains build 24.

`build/MegaBomber-menu-bass-clock-build30.zip` contains full before/after
menu tracks, short opening and held-bass comparisons, and an offline player.
All sound is native AVR OCR2A output without EQ or normalization. Only the
held-note comparison has labelled 2x linear audition gain. Validation is
collected in `build/midi-bass-clock/acceptance.json`.
