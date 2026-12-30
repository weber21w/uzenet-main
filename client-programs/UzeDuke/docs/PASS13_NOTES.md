# Pass 13 — mouse-only pitch and 60 Hz action latching

Pass 12 fixed slow-motion link play by exchanging deterministic inputs at 30 Hz
and applying each accepted sample over two 60 Hz physics ticks. Two input issues
remained.

## Mouse-only vertical aim

Vertical view shear and the derived weapon pitch are now changed only by Super
Mouse Y. The physical keyboard no longer has look-up/look-down state, and the
keyboard `C` recenter shortcut is removed. Arrow Up/Down are alternate
forward/back controls; W/S remain the primary forward/back keys. Joypad controls
never alter vertical pitch.

## Link action latching

A 30 Hz packet is created only every other 60 Hz controller poll. Previously a
short USE/FIRE/JUMP/RESPAWN press that existed only during the intervening poll
could vanish before the next packet was sampled.

Pass 13 adds two small pending-action masks. Every 60 Hz poll ORs edge-like
actions into those masks. When the next 30 Hz link frame is created, the pending
actions are merged into a frozen local sample and removed from the pending masks.
If the peer packet is late, retries use that same frozen sample; newly arriving
actions accumulate independently for the following frame. Mouse yaw already had
a pending accumulator and retains that behavior.

The serial packet remains 8 bytes at 9600 baud and physics remains 60 Hz.

## Validation

- strict host syntax compile of DoomWireframe for E1M1, E1M3, MAP01 and MAP07;
- strict host syntax compile of keyboard.c, SerialLink.c and NetworkWorkspace.c;
- Pass 11 pitched-weapon geometry test;
- Pass 12 30-Hz-link/60-Hz-physics split test;
- Pass 13 structural/action-latch regression.

No avr-gcc is available in this environment; target flash/SRAM and physical
mouse/keyboard/link timing remain hardware-toolchain checks.
