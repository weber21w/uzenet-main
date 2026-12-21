# C64 reference disk and music cues

The supplied disk is `data/Barbarian.d64` (174,848 bytes). Its directory includes
`barbarian i`, `barbarian ii`, a trainer and split loader parts. The two extracted
programs are inspection artifacts under `build/c64/`; the disk is unchanged.

`tools/c64_reference.py` uses a private VICE 3.8 process and its binary monitor.
The optional start switch bypasses an observed crack-intro wait in emulated RAM
only. Screens and memory captures are in `build/c64/`.

The first part displays a sunset/volcano practice arena; the second displays
Drax's throne and the princess. These correspond to the existing plain/volcano
and throne backgrounds in the Amiga assets. Their artwork and palettes differ.
No additional arena has been confirmed from these captures; this is not an
exhaustive audit of every possible C64 scene.

The loaded driver matches the supplied SID's sequencer at $97D7. Original game
code selects three streams through zero-page bytes $DD/$DE/$DF:

| SID entry | Selector bytes | Observed C64 code | Port cue |
|---|---|---|---|
| 2 | $80/$81/$82 | $92D2..$92DC, enable music | Normal play and attract |
| 3 | $D4/$D5/$D6 | $9572..$957C, sorcerer manager | Sorcerer encounter |
| 1 | $89/$8A/$8B | $8383..$838D, completion branch | Completed game |

The completion branch checks progression $AA >= 6. Entry 3 begins with a short
fanfare and continues into the main streams. Ordinary round victories retain
the current track. Entries 4..12 are short effects, not additional music tracks;
the port retains its original Amiga effects.

`SidSceneCue` translates visible original-game boss/completion states into these
cues without changing the canonical game update or rollback snapshots. Actual
AVR fixture checks cover normal 2, sorcerer 3, completion 1 and new-game 2.
This verifies the integration policy, not every complete-match transition.

See [music implementation](sid-prototype.md) for streaming and reproduction.

## Follow-up: the original music/effects switch

The selector inventory above did not originally audit the mode gate. A closer
inspection of the supplied loaded game changes the interpretation of those
cues: `$B8` bit 7 selects music mode. At `$9CC0..$9CCE`, requests of `$83` or
higher are discarded when that bit is set. Normal music requests `$80/$81/$82`
remain accepted. Thus ordinary effects, boss selectors `$D4/$D5/$D6` and
completion selectors `$89/$8A/$8B` do not replace the normal tune in music mode.
They belong to effects mode. The port currently combines music and Amiga SFX
and retains its separate boss/ending selections; this is a hybrid policy.

`tools/audit_c64_music_policy.py` executes the actual loaded 6502 driver. From
a running normal track it compares 64 ticks per case against an unmodified
copy: ordinary progression and injected effect, boss and completion requests
leave the sequence state and SID registers identical in music mode. In effects
mode the boss requests are accepted by the initializer. This is isolated driver
execution, not a complete campaign playthrough.

The manual toggle at `$92CA..$92E0` calls the mute/clear path, toggles `$B8`,
then requests `$80/$81/$82` when music is enabled. The mute helper calls
`$9D26`, which zeros SID registers and sequencer storage. Turning music off/on
therefore restarts it; ordinary round progression does not.
Evidence is `build/c64-music-policy/report.json`, including disassembly,
original-disk and loaded-memory hashes. The disk is unchanged.
