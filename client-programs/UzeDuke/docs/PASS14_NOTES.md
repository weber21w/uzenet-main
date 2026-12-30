# Pass 14 — fixed 30 Hz gameplay

## Why

Passes 12/13 still assumed 60 Hz deterministic physics even though Mode 23 BSP
rendering plus direct-link service cannot reliably sustain that target. Link mode
therefore had less CPU margin than bot mode and could feel like slow motion when
remote input arrived late.

## New cadence

- controller / Super Mouse / keyboard sampling: 60 Hz VSYNC
- bot decisions: 15 Hz
- deterministic gameplay: 30 Hz
- direct-link packets: 30 Hz
- target presentation: 30 Hz
- packet size / baud: unchanged 8 bytes / 9600 baud

Short USE/FIRE/JUMP/RESPAWN taps and mouse yaw are latched/accumulated at 60 Hz
until the next 30-Hz game tick.

## CPU savings

A 30-Hz game tick does not call the old 60-Hz physics function twice. Player
movement performs one doubled swept collision/slide, and rockets/plasma perform
one doubled 3D sweep. Door, damage, projectile-life, puff and chat timers advance
by two legacy 60-Hz time units per game tick. The vertical jump update uses the
closed-form result of two former Euler steps: `z += 2*v - g`, `v -= 2*g`.
Controller turn acceleration sums the two former fine-turn steps, preserving its
precision/ramp while avoiding two full player updates.

## Rendering backlog

The VSYNC counter still measures elapsed real video frames. If a render consumes
long enough to leave a complete 30-Hz simulation tick pending, presentation is
skipped until simulation catches up. This deliberately sacrifices visual frames
before allowing complex views to slow gameplay time.

## Validation in this environment

- strict host compile of DoomWireframe.c for E1M1, E1M3, MAP01 and MAP07
- strict host compile of SerialLink.c and NetworkWorkspace.c
- Pass 11 pitched-weapon geometry test still passes
- Pass 14 cadence regression checks pass

No AVR compiler is installed here, so hardware timing and final flash/SRAM remain
the authoritative checks.
