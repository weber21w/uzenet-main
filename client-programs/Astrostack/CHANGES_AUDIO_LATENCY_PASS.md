# Astrostack Audio Latency Pass

Base package: `Astrostack_audio_fx_bus_guard_pass.zip`

## Goal

The previous pass protected the shared `TriggerFx()` voice with a pending-slot arbiter and a short busy guard. That made cascades less noisy, but it also meant that many important sounds waited until the next `VsyncHook()` flush. This pass keeps the arbiter, but allows important player/round cues to flush immediately when they are accepted.

## Source changes

### Added immediate FX request path

Added:

- `AS_RequestFxNow(...)`

This helper calls the same `AS_RequestFx(...)` priority/busy-guard logic as normal queued SFX. If the request is accepted, it immediately calls `AS_FlushPendingFx()`.

This avoids bypassing the arbiter. Immediate sounds still obey:

- current pending-slot priority
- current FX busy guard
- cooldown rules
- ducking rules
- per-event busy windows

### Split select priority from menu priority

Previously `AS_SfxSelect()` used the same priority and short busy window as menu cursor movement. That made it possible for cursor movement to suppress a select/back/confirm cue during menu transitions.

Added:

- `AS_SFX_PRIO_SELECT`

The priority ordering is now:

- movement
- menu cursor
- rotation
- lock
- drop
- select/confirm
- ready/countdown
- chain
- bomb
- GO
- reject
- loss

### Immediate-flushed cues

Converted these helpers to use `AS_RequestFxNow(...)`:

- `AS_SfxSelect()`
- `AS_SfxReady()`
- `AS_SfxCountdown()`
- `AS_SfxGo()`
- `AS_SfxReject()`
- `AS_SfxBomb()`
- `AS_SfxLoss()`
- `AS_SfxChain()`
- `AS_SfxDrop()`
- `AS_SfxLock()`

Kept these as queued one-frame-arbitrated effects:

- `AS_SfxMove()`
- `AS_SfxMenuMove()`
- `AS_SfxRotate()`

Those are frequent, lower-value chatter sounds, so keeping them queued gives the current frame a chance to replace them with a more important event before the FX voice is touched.

## Expected runtime behavior

- Menu select/back/confirm sounds should feel more responsive.
- READY/countdown/GO cues should line up more tightly with the displayed state.
- Hard drop and lock cues should no longer feel one frame late.
- Chain, bomb, and loss cues should start immediately once accepted, while still suppressing lower-priority chatter.
- Cursor movement and rotation remain debounced/queued so they do not dominate the shared FX channel.

## Verification

Host-side syntax checks passed with the local stub Uzebox/AVR include set for:

- silent offline build
- audio-enabled offline build
- silent netplay build
- audio-enabled netplay build

A real AVR/Uzebox build was not run here because the AVR toolchain and full Uzebox kernel tree are not installed in this environment.
