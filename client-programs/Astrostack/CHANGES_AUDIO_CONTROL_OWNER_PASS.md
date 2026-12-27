# Astrostack Audio Control Owner Pass

Base package: `Astrostack_audio_patch_routing_pass.zip`

## Goal

The previous audio passes made most gameplay events audible and then routed them through a one-frame priority arbiter. That improved coverage, but the shared FX slot could still be consumed by low-value control sounds from non-local wells:

- CPU movement/rotation/drop/lock feedback in single-player.
- Remote-side movement/rotation/drop/lock feedback in Uzenet/netplay.
- Stray control cooldowns carrying across song/mode transitions.

This pass keeps control feedback local while preserving global match-impact sounds.

## Changes

### Local control SFX ownership

Added:

- `AS_LocalControlSfxAllowed(u8 i)`

This helper allows control-feedback SFX only for wells whose input source is local human control:

- movement
- rotation
- hard drop
- piece lock

These now receive the player/well index:

- `AS_SfxMove(u8 i)`
- `AS_SfxRotate(u8 i)`
- `AS_SfxDrop(u8 i)`
- `AS_SfxLock(u8 i)`

### Global sounds remain global

The following are intentionally not gated by local-control ownership:

- menu movement/select/reject
- ready/countdown/GO
- chain scoring
- bomb clear
- loss cue

This keeps opponent-impact events audible while suppressing noisy CPU/remote control chatter.

### Cleaner transition state

Added:

- `AS_ClearSfxCooldowns()`

Cooldowns are now reset during:

- title song start
- gameplay song start
- song stop
- audio init

That prevents a cooldown from a previous mode, menu, or match state from muting a valid first action in the next state.

## Files changed

- `ASTROSTACK.c`
- `CHANGES_AUDIO_CONTROL_OWNER_PASS.md`

## Verification

Host-side syntax checks passed using a local stub Uzebox/AVR include set for these configurations:

- `AUDIO=0`, `NETPLAY=0`
- `AUDIO=1`, `NETPLAY=0`
- `AUDIO=0`, `NETPLAY=1`
- `AUDIO=1`, `NETPLAY=1`

The real AVR/Uzebox build was not run here because the AVR toolchain is not installed in this environment.
