# Complete SID music streaming

The supplied `resources/misc/Barbarian.sid` contains three musical entries and
nine short sound cues. All three complete scores are compiled into the SD
archive: entries 1 and 2 last about 375.94 seconds, entry 3 about 377.45 seconds
before their score loop. The port retains the original Amiga sound effects.
See [C64 cue evidence](c64-reference.md) for the placement of each track.

The source SID SHA256 is
`c4eb468aa466b34de46dedbb166a0941b10adb3f20809f7cce670ab878071e6a`.
Its CIA interrupt period is 2,464 PAL CPU clocks, approximately 399.857 Hz.
`tools/extract_sid.py` preserves ordered writes and their CPU offsets. An
independent CPU interpreter comparison checks 194,400 register/timer states.
The fast full-score capture uses SIDDump's CPU core, kept under build/ only.
Its pinned revision is `7f7faf8e039f16e492c4cc66b224eadeb5708e35`.

Loop detection fingerprints original sequencer positions, durations, repeats,
notes and envelope/gate controls when the sequencer runs. It excludes the
free-running PWM and rip-adapter clocks. This detects score repetition, not
an identical full-machine state. Each loop begins with a full parameter packet.

`tools/build_sid_catalog.py` prepares phase increments, pulse widths and
approximate ADSR levels on the PC. Fractional clock-to-sample timing accumulates
without tempo drift. Packets contain duration, changed-field mask and values.
The three-track archive is 1,258,136 bytes, stored on SD rather than in SPI RAM.

Playback flows through a 64-byte SD buffer, an 8,192-byte SPI ring at 116,160,
a 32-byte prefetch buffer and the existing 192-byte PCM4 music FIFO. Bounded
reads refill the ring in the foreground. Separate disk/synthesis guards allow
audio servicing during FAT traversal without recursive filesystem operations.
Scene changes reset and asynchronously prime the selected track. Music follows
audio time and is excluded from rollback snapshots.

`platform/sid_pulse.s` synthesizes three pulse/saw/triangle voices at 15,180 Hz.
There is no analogue SID filter, combined waveform model or ADSR hardware-bug
emulation. PCM4 and approximate envelopes make this a lightweight rendition.
Two ADPCM2 effect lanes remain active. The linked HSync body is still exactly
240 cycles and performs no SPI access. Production gains 64/88/88 guarantee
digital output 8..245 for every sample triple; the mixer also saturates.
See [headroom verification](audio-headroom.md).

With the cropped view, allocation is 61,424 application flash bytes and
3,416 static internal SRAM bytes, leaving 680 bytes for stack/runtime use.
SPI reservations total 112,495 of 131,072 bytes, leaving 18,577 bytes unallocated.

Verification includes 394,986 packet comparisons over two complete loops of
each track, ring wrap and reentrant FAT callbacks. Linked assembly tests cover
16,404 synthesized samples, ABI/packing, all ADPCM states and mixer clipping.
Actual AVR emulation checks the four scene cues and 35 gameplay fixtures.
After warmup, a 600-field movement/attack measurement records 499 game updates
(49.9 Hz), 47 changed images drawn, 504 images retained, and no video deadline
misses or audio underruns. This is emulator evidence; physical hardware and
complete-match playtesting remain outstanding.

Reproduce under WSL from the project root:

```sh
python3 -m pip install --target build/py65-deps -r tools/sid-requirements.txt
git clone https://github.com/munshkr/siddump.git build/siddump-src
git -C build/siddump-src checkout 7f7faf8e039f16e492c4cc66b224eadeb5708e35
python3 tools/extract_sid.py
python3 tests/check_sid_capture.py
python3 tools/capture_sid_native.py
python3 tools/build_sid_catalog.py
python3 tools/build_sfa.py
python3 tests/check_sid.py
python3 tests/check_sid_kernel.py
python3 tests/check_sfa_mixer.py
python3 tests/check_mix_headroom.py
```

Run `tests/check_startup.py --emulator PATH --performance --audio --gameplay
--music-cues` for AVR checks. Native 20-second previews are written to
`build/sid/previews/song-01.wav` through `song-03.wav`. `BARB_SID=0 make` in
default/ disables music. Historical `tools/prepare_sid.py` is the bounded
preview generator and refuses to overwrite the full catalog.

The ending candidate selects entry 1 only after victory. Completed boss defeat
retains entry 3, and returning to the menu selects entry 2. All five cue
transitions pass in the linked AVR ROM. The sprite/timeline/text bank changes
the SID archive's SD file offset; `tools/build_sfa.py` regenerates it. The SPI
ring remains at 116,160 with 8,192 bytes. All three tracks pass two full loop
checks after this relocation. The final music/effects mix remains bounded to
8..245, with no wraparound or captured rail samples.
