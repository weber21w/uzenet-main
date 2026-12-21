# Native MIDI and flash playback

The detailed source files in `audio/midi/` are Standard MIDI Format 0 captures
of the Game Boy APU reconstruction. They retain the high-rate envelope,
duty-cycle, pitch-bend, note-retrigger, and percussion observations needed for
later editing and comparison.

The ATmega644 build uses compact SMF-0 handoff files in `audio/midi/native/`:

* `mode_select.mid` — shared mode/file-select score
* `opening_story.mid`
* `level1.mid`

`tools/build_native_flash_music.py` derives those files from the detailed MIDI
without copying data from the cartridge. It uses a three-frame (20 Hz) event
grid, fixes pulse 1/pulse 2/wave to patches 0/1/3, emits a melodic event only
when the sounding note state changes, retains velocity-zero Note On events for
true rests, and limits noise to the final trigger in each grid cell. The native
MIDI contains no `0x80` Note Off status messages.

The compact files remain ordinary one-track MIDI format 0 and can be processed
by the normal Uzebox tools:

```sh
cd default
make music
```

That target runs the equivalent of:

```sh
../../../bin/midiconv --varname=mm_song_frontend \
  ../audio/midi/native/mode_select.mid ../audio/midiconv/mm_song_frontend.inc
../../../bin/midiconv --varname=mm_song_opening_story \
  ../audio/midi/native/opening_story.mid ../audio/midiconv/mm_song_opening_story.inc
../../../bin/midiconv --varname=mm_song_level1 \
  ../audio/midi/native/level1.mid ../audio/midiconv/mm_song_level1.inc
../../../bin/mconvert ../audio/mconvert_flash.cfg
```

`mconvert_flash.cfg` selects C-array output and filter mask 15, removing channel
volume, expression, tremolo-volume, and tremolo-rate controllers. Required
velocity-zero Note On rest events remain. The generated arrays are:

| Song | Native bytes |
|---|---:|
| Front end | 1,525 |
| Opening story | 2,826 |
| Level 1 | 3,090 |
| **Total** | **7,441** |

The same arrays are checked in under `data/mole_music_arrays.inc`. Running
`make music-python` regenerates them with the self-contained equivalent
converter, while `make` validates that the arrays still match the optimized
SMF-0 files.

Playback uses the stock kernel configuration:

```make
-DMUSIC_ENGINE=STREAM -DSTREAM_MUSIC_RAM=0
```

The game calls `StartSong(song)` with a `PROGMEM` C array. There is no custom
music player, RAM song buffer, SD reader, SPI-RAM preload, per-frame feeder, or
external loop-padding block.

## Sound effects and patches

`data/mole_audio_patches.inc` contains four melodic music patches, six noise
music patches, and eight action-specific effects. The table is compact and
contiguous:

* music instruments: patches 0-9
* effects: patches 10-17

Digging uses the noise voice. Peek, resurfacing, ball push, grab/charge, throw,
sink, and enemy defeat use native `Patch` command streams with wave, envelope,
pitch, and note-cut commands. `InitMusicPlayer()` registers this table for both
the kernel music player and `TriggerFx()`.

`audio/native_music_report.json` records the compact MIDI policy, loop points,
event counts, patch remapping, and exact native stream sizes.

## VS audio

`tools/build_vs_audio.py` generates `data/vs_audio.inc` from `midi/vs.mid`
and `vs_effects.json`. Its three melodic voices adapt the original gameplay
theme on the same three-frame grid as Quest, in a 1,406-byte native stream.
The verified original loop repeats after 1,280 captured frames; quantization
and fixed native instruments make playback an adaptation of that music.

The VS patch table retains Quest indices 0-17 and adds hoe swing, throw and
landing at 18-20. `vs_audio.c` dispatches effects from committed simulation
events, so network waiting and screen redraws do not replay effects. Other
actions share Quest patches. Transition screens currently use the frontend
theme; dedicated original transition cues remain outstanding.

`tools/capture_vs_audio.py` can reproduce the source observations using the
user's linked original ROM, TGB Dual core and private reference states.
`vs_capture_report.json` and `vs_native_report.json` describe the conversion.
Run `python tools/test_vs_audio.py` to validate the stream and C dispatcher.
