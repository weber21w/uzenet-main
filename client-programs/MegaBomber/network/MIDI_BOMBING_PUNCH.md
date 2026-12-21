# MIDI build 20: stronger bell attack and clearer counterline

The normal track's bell enters at 60.517 seconds. It retains wave 17, with
a stronger initial level and a quicker falling envelope: attack 220 -> 248,
initial decay -28 -> -36 per field, then -3 instead of -1 from field 4.
The envelope reaches zero at field 39, about 0.65 seconds, instead of 112.
This emphasizes each attack while retaining the source tone.

The sparse high counterline in the opening uses sine patch 55 on channel 1.
Its later appearances also use channel 4. A song-local passage gain of 2.2
raises only those harmony/support notes throughout both arrangements.
The main sine melody on channel 0 retains its level. The affected velocities
are 14 -> 31, 18 -> 40 and 20 -> 44: 26 notes in normal and 24 in fast.
Isolated native recordings measure a 6.23-dB increase in the opening normal
counterline and 6.03 dB in its fast counterpart after mixer quantization.

Only the bell envelope and those 50 note velocities change. Note timing,
pitches, programs, bass and percussion retain their build-19 values. All
other patch commands, all waves and the other nine packed music streams are
byte-identical to build 19. Both full Extreme Chaos AVR recordings match
build 19 exactly.

## Storage and validation

All 30 packaged links and 7,200 page CRCs pass. Each program differs from
build 19 only in four bell-envelope bytes and the protocol build byte where
present. All runtime instructions and SRAM layouts are identical. The
tightest program margin remains 38 bytes, with a minimum static stack
reserve of 215 bytes. MUSIC.DAT remains 36,522 bytes, with 342 bytes free.

Native normal and fast recordings reconstruct actual OCR2A writes from the
packaged AVR player, with no EQ, gain adjustment or normalization. Both
complete loops pass with no clipped DAC samples. The source-gain comparison
also records the backing part in isolation by muting other channels only in
a private emulator cache; the ROM is unmodified.

The final build-20 ROM passes a fresh paired MAP2 check at 60.0 updates/s on
both clients, with full live-flash CRC verification and distributed CPU
planning. This run measures gameplay; result-screen checks are inherited.
Acceptance is recorded in `build/midi-bombing-punch/acceptance.json`.

Build 19's shared-trophy, stack-guard and complete map-handoff qualifications
are inherited. Physical hardware, WAN latency and four-console runtime
remain unqualified.

## Listening

Full revised normal and fast MP3s are in `build/midi-bombing-punch/listening/`.
Targeted native comparisons play build 19 first and build 20 second:

| Comparison | Track passage | Revised mix begins |
| --- | --- | --- |
| opening-before-after-native.mp3 | 6..17 seconds | 11.5 seconds |
| later-counterline-before-after-native.mp3 | 31..42 seconds | 11.5 seconds |
| bell-entry-before-after-native.mp3 | 60.35..70.35 seconds | 10.5 seconds |

Raw captures and register traces are in `build/midi-bombing-punch/native/`.
These are digital recordings without a physical console's analog filter.

## Build and deployment

Run `python3 resident/build.py --pipeline --midi` and
`python3 resident/check_layout.py --pipeline --midi`.

Deploy only `build/resident-midi-network-pipeline/MGABMBER.UZE`.
Packrom's `dependency=` support concatenates all maps and assets into this
single padded 2,052,608-byte file. No runtime sidecars are required. Every
MIDI peer needs build 20; EX remains build 7 in its separate room.

Release URL:
`https://uzenet.us/downloads/megabomber-midi-bombing-punch-20261215/MGABMBER.UZE`

SHA-256:
`e6c9b6c91e7a21fedb39b2e0f48bcd5a188ea09a979c7e83b59cbed9659cc6ee`
