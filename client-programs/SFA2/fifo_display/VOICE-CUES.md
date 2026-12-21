Voice cues use fighter-specific lookup rows in permanent SPI RAM. Numeric
events are shared with the compile-only C reference in voice_event_ids.h.
The alternate super startup cancels the charge tail, just as the normal
super startup does. Finishing syllables and throw contacts remain separate
events; a missed command grab must never emit its contact follow-ups.

SequenceVoice reads two {age,event} pairs per action. Ages are one-based
sequence updates. Presentation cues use zero-based animation ticks instead.
The generated native fixture and the AVR SPI directory contain the same
cue bytes. Neither path allocates a live sequencer or another audio buffer.

The recovered Birdie, Dhalsim and Sakura clips are decoded original BRR
samples at the executed DSP pitch. Component hashes, ROM offsets and key-on
fields are recorded in assets/resources/audio/missing-voices.json. Fixed
phrases retain their measured spacing. Dhalsim's teleport explicitly replaces
its initial effect after three fields, matching the original DSP channel.

KO and time-over discard pending combat calls. Terminal victory and defeat
events also discard an older call before looking up the new clip, including
a silent lookup. This prevents the announcer from preserving a finishing
Hadouken request until Ryu's silent victory pose. New combat calls are ignored
after the round ends; terminal calls and announcer cues can still play.

export_voice_extension installs the new banks through both the ordinary
boot plan and the intro movie's preload sectors. The voices occupy permanent
free SPI ranges, including space after the rollback snapshot. The cue directory fits below the music
slot. Renderer, mixer, UART and interrupt timing code are unchanged.

Adon's recovered calls use executed command/DSP evidence for Jaguar Kick,
Rising Jaguar, Jaguar Tooth, both super phases and taunt. Victory records
carry pose-specific clip IDs (32+ID); 31 is a silent terminal cancellation.
This avoids choosing a different speech solely because it was the second
round win. A single original sound command may trigger several later DSP
syllables; all components retain their measured spacing in one phrase.

The announcer uses the loser's SFX lane during a victory. The winner's phrase
can start at its original animation tick while YOU WIN plays on the other
lane. announcer_playing records lane+1, reusing its existing byte. All mixer
and SPI transfer code retains the established timing.
