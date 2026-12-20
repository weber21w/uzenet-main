# Original Wolfenstein audio



`Tools/import_original_audio.py` reads the purchased registered WL6 resources

from the local GOG installation without modifying them. It extracts all 46

unsigned 8-bit digitized recordings from VSWAP.WL6 at the original nominal

7,000 Hz. The exact extracted PCM is retained in `build/original-audio/digitized/`.



The game's 51 SFX slots share 38 unique events. Nineteen of those events have

original digitized recordings; the other nineteen use the original AdLib

instruments and note streams from AUDIOHED.WL6 / AUDIOT.WL6. All 38 are imported

as WAV overrides and encoded with the existing ADPCM2 codec. Digital recordings

have 20% gain headroom in the overrides to avoid large modulo-accumulator errors

near full scale; the archived raw extractions remain exact. AdLib SFX use a 50% peak ceiling to keep bright tones within the 2-bit

codec's tracking range; music uses an 80% ceiling. Compression remains lossy, especially for bright effects.



All 23 game music slots now use the original IMF register streams, mapped by

level and menu role. All 27 original IMF chunks are archived under

`build/original-audio/imf/`; four are not assigned to this game's existing slots.

Music is rendered at 700 ticks/sec with Nuked OPL3 in OPL2 compatibility mode,

then filtered and resampled by FFmpeg to 15,180 Hz. SFX note timing is 140 Hz.

Nuked OPL3, FFmpeg, and the original register streams are offline tools/inputs;

none is interpreted on the AVR.



Each music WAV preserves the first full pass as an intro and a second full

pass as its loop body, with the OPL state carried between passes. A JSON sidecar

records the loop point in 15,180-Hz samples. The two segments are independently

ADPCM4 encoded, so the producer schedules a decoder reset both on the first

arrival at the loop body and on subsequent wraps. This retains the initial

instrument attack without cutting the music to a shorter excerpt. Prerecorded

looping does not reproduce the indefinitely evolving oscillator phase of a

live OPL chip.



## Rebuild



```powershell

python Tools/import_original_audio.py --game-dir "C:/Program Files (x86)/GOG Galaxy/Games/Wolfenstein 3D"

python Tools/build.py

python Tools/test_audio.py

python Tools/test_original_audio.py

$env:WOLF_STRESS_SECONDS = '180'

$env:WOLF_AUDIO_LOOP_CHECK = '1'

$env:WOLF_SFX_SWEEP = '1'

python Tools/check_game_emulator.py

Remove-Item Env:WOLF_STRESS_SECONDS, Env:WOLF_AUDIO_LOOP_CHECK, Env:WOLF_SFX_SWEEP

```



The importer needs NumPy, FFmpeg on PATH, and a native C compiler selected with

HOST_CC. `--sfx-only` refreshes effects while validating and retaining the music WAVs.

Normal rebuilds use the already imported WAVs and do not need GOG or

an OPL emulator. Use the new ROM and new PAK together. The GOG installation is

read-only to these tools. Source hashes, WAV hashes, mappings, sizes, and quality

checks are recorded under `build/original-audio/` and `build/audio/audio.json`.

Decoded playback previews are in `build/original-audio/previews/`.



## References



Event numbers and digitized mappings come from id's

[WL_MAIN.C](https://github.com/id-Software/wolf3d/blob/master/WOLFSRC/WL_MAIN.C)

and [AUDIOWL6.H](https://github.com/id-Software/wolf3d/blob/master/WOLFSRC/AUDIOWL6.H).

Music selection follows

[WL_PLAY.C](https://github.com/id-Software/wolf3d/blob/master/WOLFSRC/WL_PLAY.C),

with menu/victory mappings from WL_MENU.H and WL_INTER.C. Playback timing and

AdLib instrument setup follow

[ID_SD.C](https://github.com/id-Software/wolf3d/blob/master/WOLFSRC/ID_SD.C).

The explicit, reproducible mapping is `Tools/wolf_original_audio.json`.



[Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3) is vendored unmodified at commit

765ec962e473aeb767e4cba74ffdc8f588ffbfe8 under Tools/vendor/nuked-opl3, with its

LGPL-2.1-or-later notices and license. Its C source is linked only into the local

rendering utility, not the game firmware.


## Final validation

The final ROM and matching PAK passed a three-minute (10,800-field) gameplay
stress run with zero SPI faults, music underruns or SFX underruns. The first
music intro boundary and a subsequent loop wrap were both observed. The run
advanced 1,784 game updates (about 9.9/sec), moved two doors and retained 198
untouched stack-guard bytes. All 51 SFX slots passed on both lanes (102 cases),
including simultaneous SFX and music. The 864 linked mixer timing cases passed.

Asset tests verified the unchanged GOG source hashes, all 46 exact digitized
extractions, all 38 mapped overrides, all 23 music slot lengths and intro/loop
boundaries, and decoded error checks. The worst measured effect RMS error was
7.81 or less on the 0–255 PCM scale; this does not imply lossless playback.

The matching PAK is 24,689,704 bytes. SFX occupy 128,922 of their reserved
131,072 bytes. The largest song occupies 1,743,987 bytes, so the existing 4 MiB
configuration has ample capacity. Firmware occupies 59,188 bytes (2,252 free),
with 3,527 static SRAM bytes and 569 left for stack.

Emulator time to the menu was about 58 seconds, and the first level's asset load
was about 35 seconds. Full original music takes longer to load than the prior
shorter arrangements. Hardware timing and subjective listening remain to be
checked on the console. The installed GOG files were not modified.

The figures above describe the audio-import build before the loading optimization.
See [LOADING.md](LOADING.md) for the current loading behavior and measurements.
