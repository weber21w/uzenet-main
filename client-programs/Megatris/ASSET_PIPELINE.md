# Megatris asset pipeline

## Graphics

`data/graphics.png` is now the authoritative **240x384 Uzenet-edition PNG-8
sheet**.  It keeps the same indexed BBGGGRRR palette convention and restores the
later presentation artwork: 6x3 Tetris frames, 6x3 T-SPIN SINGLE/DOUBLE/TRIPLE
panels, 6x3 BACK-TO-BACK frames, the three-preview/HOLD/GARBAGE center layout,
and the extended title artwork.

`data/gconvert.xml` converts the source with 6x8 Mode-1 tiles and RLE maps.  The
main background uses sheet rows 8..35 as a full 40x28 map; row 35 is the solid
bottom screen row that the original Uzenet map omitted from its 40x27 DrawMap.
Keeping it in `map_main` means the random-access RestoreTile path covers every
Mode-1 VRAM row.

From `default/`:

    make graphics

runs:

    ../../../bin/gconvert ../data/gconvert.xml
    python3 ../tools/append_restore_rows.py ../data/graphics.inc

The Uzenet source contains 450 unique 6x8 tiles (21,600 pixel bytes).  We are
intentionally spending the extra flash versus the earlier 411-tile compact
sheet because the later animation/HUD artwork is now used directly by gameplay.

## Music

The legacy raw midiconv arrays remain in `data/` as recovery/provenance inputs.
The authoritative MIDI0 files use 120 PPQ, 240 BPM and 8 MIDI ticks per 60 Hz frame. `midiconv` is invoked with its normal default timing (no `-f` override), and runtime SONG_SPEED is disabled.
The active MIDI Type-0 sources are:

    data/music/source/testrisnt.mid
    data/music/source/korobeiniki.mid
    data/music/source/ending.mid

`testrisnt_fast.mid` is also recovered and retained, but is not selected by the
current game.

The active build path is:

    MIDI0
      -> midiconv (default factor 30)
      -> data/music/generated/*.inc
      -> mconvert (filter 255)
      -> data/music/generated/music-compressed.inc
      -> bufferless flash STREAM player

From `default/`:

    make music

or rebuild both asset classes with:

    make assets

`GCONVERT`, `MIDICONV`, and `MCONVERT` may be overridden on the make command
line.  By default they are taken from `../../../bin/`.

The game now builds with:

    MUSIC_ENGINE=STREAM
    STREAM_MUSIC_RAM=0

so the compressed streams are read directly from AVR flash; no song FIFO/RAM
stream buffer is used.

The three music arrays previously compiled into the game total 6,413 bytes of
raw midiconv data.  mconvert reduces the active three-song bank to 3,427 bytes,
a 2,986-byte music-data reduction.

## Recovering MIDI0 from the surviving `.inc` data

Run:

    make recover-midi

This calls `tools/recover_music_midi0.py` for the original raw midiconv arrays.
The reconstruction preserves the 60 Hz event timing and `S`/`E` loop markers.
Details that midiconv discarded from the authoring file cannot be recovered.

The recovery timing is intentionally expressed in the form midiconv expects: 120 PPQ, 240 BPM and 8 source ticks per 60 Hz frame. This preserves the original 60 Hz event timing while allowing ordinary midiconv invocation; the earlier 960-PPQ reconstruction forced compensating `-f` values and was the source of the tempo error.

The old ending stream contains eleven inert channel-volume initialization events
above MIDI channel index 3.  Megatris now uses the four-channel inline mixer
(three wavetable voices plus noise) with PCM/channel 5 disabled, so the recovered
active `ending.mid` intentionally omits those events.  Its notes, timing, and end
point are retained.

## Current asset saving

Compared with the prior runtime inputs:

    graphics: 1,924 bytes smaller
    music:    2,986 bytes smaller
    --------------------------------
    total:    4,910 bytes smaller

This is the asset-data reduction.  The exact final `.text` difference also
includes the MIDI-engine versus STREAM-engine code selected by the kernel and
must be measured with the AVR build.


## Shared compact audio bank

Both build profiles run `tools/compact_audio.py` to generate `data/offline-patches.inc`
and `data/offline-waves.inc`. It traces sound-effect patch IDs and the active
music streams, including noise-channel note numbers used as drum patch IDs.
Unused patch slots remain silent placeholders so existing patch IDs stay valid.
Wave zero is retained for the kernel's initial/reset state. The six retained
waveforms are copied exactly; only patch waveform indices are remapped. All
other patch commands and delays remain unchanged. The stock mixer needs no
additional runtime work. The network profile uses the same compact bank; generated filenames retain their
original `offline-` prefix.

The generator verifies waveform bytes and patch-command equivalence, rejects
unknown dynamic sound-effect expressions, and records reachability in
`data/offline-audio.json`. Use `--kernel <uzebox>/kernel --check` to verify the
checked-in generated assets. This saves 1,024 bytes of final flash in each build
without changing AI code or static SRAM usage.


## Combined-build graphics

`tools/compact_graphics.py` generates `data/compact-graphics.inc` for NET=1.
Every reachable 6x8 tile/glyph is stored as 48 contiguous original pixel bytes;
common suffixes/prefixes share flash. Pointer tables preserve the original tile
and glyph IDs. Used pixel storage plus pointer tables is 3,323 bytes smaller.
Unused punctuation slots point to the blank glyph; letters, digits and all
literal UI text characters are retained. The source images/fonts remain intact.

Maps share rows encoded as literal, repeated and consecutive tile IDs. The
generator round-trips each row against the original RLE maps. `compact_maps.inc`
decodes directly from flash, with no SRAM map cache. The local Mode 1 assembly
changes SetTile, SetFont and ClearVram to resolve pointers; the rasterizer and
its scanline timing are unchanged. The shared Uzebox kernel is not edited.

Run `python3 tools/compact_graphics.py --check` to verify generated assets.
The offline profile keeps the original graphics format and renderer.
