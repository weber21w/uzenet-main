# Oregon Trail MECC `MS*.BIN` music format

Status: recovered directly from the original Disk 1 hidden MECC runtime and
validated across `MS0.BIN` through `MS17.BIN`.

## Yes: it is the Apple II beeper

The landmark/departure music is not multi-voice synthesis.  The hidden MECC
runtime has a tone primitive at **$7F2B** which directly reads the Apple II
speaker soft-switch at **$C030** twice per waveform period.  Those accesses are
visible in the original disk runtime at $7F71 and $7F8D.

The result is a one-bit, monophonic square-wave-style tone.  That matches the
very simple sound heard in the original game.

## Landmark mapping

`OREGON TRAIL` line 1005 constructs `MS<landmark>.BIN` and loads it just before
the landmark prompt.  If the player chooses to look around, routine 300 draws
`L<landmark>.PCK`, and routine 950 repeatedly invokes `& PT,1,1` while waiting
for SPACE.

Thus the normal pairing is:

- Independence: `L0.PCK` + `MS0.BIN`
- Kansas River crossing: `L1.PCK` + `MS1.BIN`
- ...
- landmark 17: `L17.PCK` + `MS17.BIN`

All 18 music files are present on the original two disks.

## File container

Every `MS*.BIN` starts with the same four-byte single-track header:

```
01 00 04 00
```

The first byte is the track count.  The 16-bit value at bytes 2-3 points to the
first track, so the music data starts at offset 4.

The player routine at **$8B89** reads:

```
pitch, duration
pitch, duration
...
```

A pitch byte with bit 7 set terminates/rewinds the track.  Pitch zero is a rest.
Across the Oregon Trail landmark tunes the sounding pitch codes are `$11` to
`$22` and form a chromatic scale.

The duration byte drives the original speaker routine's time counter.  Its main
inner loop is about 23 Apple-II CPU cycles per counter increment, giving about
5.76 ms per duration unit.  The Uzebox player converts this to a fixed-point
60-Hz note clock in the parent. The embedded raft stage now uses a
sample-rate queue traced from the original routine; see `RAFT_AUDIO_TIMING.md`.

## `MS0.BIN`

The opening pitch sequence is:

```
1B 1B 1D 1F 1B 1F 1D ...
```

That is the familiar **Yankee Doodle** melodic contour.  It is the tune loaded
before the first Independence/departure landmark screen.

## Uzebox implementation

The custom Oregon audio shell now uses one 16-bit phase accumulator and emits a
square wave around the PWM midpoint.  The oscillator work consumes exactly 24
clocks taken out of the audio shell's already-reserved delay slot; the complete
`update_sound` HSYNC ABI remains exactly **144 clocks**.  No stock Uzebox music
engine is linked.
