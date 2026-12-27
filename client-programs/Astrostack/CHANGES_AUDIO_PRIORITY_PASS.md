# Audio Priority Pass

This pass keeps the standard Uzebox MIDI music engine path from the previous checkpoints, but changes the Astrostack SFX shim from immediate fire-and-forget calls into a small one-frame priority arbiter.

## Why

The event coverage pass made many more game actions audible. That was useful, but it also meant several low-value sounds could be requested in the same frame as important sounds. Since the current build still routes SFX through the shared `TriggerFx()` path, a movement, menu, or lock sound could overwrite a bomb, chain, loss, or round-start cue depending on call order.

## Changes

- Added a pending SFX slot:
  - patch id
  - priority
  - volume
  - music-duck duration
- Added `AS_RequestFx()` for priority-based event requests.
- Added `AS_FlushPendingFx()` and call it once per VSync from `AS_AudioFrameTick()`.
- Converted all `AS_Sfx*()` helpers to request sounds through the arbiter instead of triggering immediately.
- Added explicit SFX priorities:
  - movement/menu at the bottom
  - lock/drop/ready in the middle
  - chain/bomb/GO/reject/loss at the top
- Added explicit per-event SFX volumes so small UI and movement sounds are less dominant than bombs, chains, GO, and loss.
- Moved music ducking into the accepted event request, so ignored low-priority events do not unnecessarily duck the music.
- Added pending-SFX cleanup on audio init and song stop.
- Song transitions now flush a pending selection cue before switching songs, preventing queued menu feedback from being dropped during immediate mode changes.

## Files changed

- `ASTROSTACK.c`
- `AstroPile.h`

## Verification

A real AVR/Uzebox build was not possible in this environment because the AVR toolchain is not installed. Host-side syntax checks with stub AVR/Uzebox headers passed for:

- silent offline build
- audio-enabled offline build
- silent `NETPLAY_EXPERIMENTAL=1` build
- audio-enabled `NETPLAY_EXPERIMENTAL=1` build

These checks validate C syntax and preprocessor coverage, but they do not replace a real Uzebox build or listening test on emulator/hardware.

## Next suggested pass

Retune the actual patch assignments after listening. The priority/volume layer is now separated enough that changing which patch represents move, lock, drop, chain, bomb, and GO should be a small header-only tuning step unless new patch data is added.
