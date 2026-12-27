# Astrostack audio channel-5 routing pass

This pass moves Astrostack's one-shot effects off the MIDI wave channels and
onto the optional fifth mixer channel already enabled by the build.

## Changes

- Converted Astrostack SFX patches 32-37 from wave patch type `0` to PCM patch
  type `2`.
- Added patch 38 as a channel-5 version of the reject/invalid-action sound.
- Changed `AS_SFX_REJECT` from legacy music patch 1 to dedicated SFX patch 38.
- Reused the custom kernel's existing 256-byte wavetable data as channel-5 PCM
  loops, so no duplicate sample data was added to flash.
- Preserved each custom patch's pitch, envelope, slide, loop, and tremolo
  command stream.
- Removed `PC_WAVE` commands from channel-5 patch streams because their source
  waveform is now fixed by each patch table entry.
- Added a compile-time guard requiring `SOUND_CHANNEL_5_ENABLE=1` when the audio
  patch table is included.
- Updated comments in the audio arbiter and Makefile to document that channel 5
  is the dedicated Astrostack SFX bus.

## Routing

- patch 32: wavetable 4 — movement/menu/rotation
- patch 33: wavetable 4 — score/chain
- patch 34: wavetable 0 — select/ready/countdown/GO
- patch 35: wavetable 0 — lock/drop
- patch 36: wavetable 0 — loss
- patch 37: wavetable 3 — bomb
- patch 38: wavetable 1 — reject/invalid action

## Why this matters

The standard Uzebox `TriggerFx()` allocator sends type-0 wave effects to MIDI
tracks 1 or 2, temporarily replacing music notes. Type-2 effects use channel 5
when it is enabled. Routing Astrostack's effects as type 2 therefore prevents
normal gameplay SFX from stealing the two accompaniment voices while retaining
one shared, priority-arbitrated effects bus.

## Verification

Host-side syntax checks were run for audio/netplay on and off. A real AVR build
was not available because `avr-gcc` is not installed in this environment.
Hardware/emulator listening is still required to confirm the channel-5 pitch
and timbre match the previous wave-channel versions closely enough.
