# Pass 10 — fine turning, Super Mouse, keyboard/chat and Y-shear

## Fine yaw

Player/projectile yaw is now a 10-bit phase (`0..1023`) instead of an 8-bit
phase (`0..255`). The existing 256-step sine source is linearly interpolated,
so no 1024-entry trig table is added.

Digital turning is deliberately accelerated rather than simply slowed down:

- first 4 held ticks: 1/1024 turn per tick (0.3515625 deg)
- ticks 5..8: 2/1024
- ticks 9..12: 4/1024
- after that: 8/1024 (the old sustained 2.8125 deg/tick rate)

Thus a tap can stop on any of 1024 angles while a held turn still rotates at the
old maximum speed. The death camera uses the fast 8/1024 step.

The 10-bit sine interpolation was compared with an ideal 1024-step 8.8 sine:
maximum error was 1 sine-table unit, average absolute error about 0.18.

## Super Mouse

`CONTROLLERS_VSYNC_READ=0` is used. Port 1 is read by a local controller
transaction derived from the existing Super Mouse implementation:

- first 16 clocks remain SNES-compatible;
- bit 15 is the mouse signature;
- when present, the next 16 clocks are captured immediately;
- extension is Y then X, sign/magnitude;
- no kernel `SNES_MOUSE=1` path is used;
- left mouse = FIRE;
- right mouse = USE;
- X motion supplies a signed four-bit deterministic fine-yaw code.

The high nibble of the existing auxiliary gameplay byte carries the mouse yaw;
the low nibble remains weapon/jump/respawn. The direct-link packet stays 8
bytes. A small pending-turn accumulator prevents relative mouse movement from
being discarded merely because link simulation briefly stalls waiting for a
peer frame.

## Physical keyboard

A local copy of the Uzebox keyboard library is linked because it now tracks
make/break state for held gameplay keys in addition to its normal decoded-key
buffer. Port 2 is polled after the Port-1 controller/mouse transaction.

Gameplay:

- W / S: forward / back
- A / D: strafe left / right
- Left / Right: turn
- Up / Down: look up / down (Y-shear)
- E: use/open
- Ctrl: fire
- Space: jump
- 1 / 2 / 3: SSG / rocket / plasma
- C: center vertical view
- Esc: cancel link negotiation / leave bot match

Title screen: arrow keys select; Enter starts.

## Y-shear vertical look

Vertical look is intentionally screen-space shear, not true pitch. The renderer
keeps the same horizontal combat plane and adds one signed offset to every
projected Y coordinate. The first-person weapon and HUD remain screen-fixed.

Cost is approximately:

- 2-byte quarter-pixel look accumulator + 1 cached pixel offset;
- one addition in `doom_project_y()`;
- no Z-buffer, additional bitmap, or per-pixel depth work.

Look range is currently +/-16 Mode-23 pixels. Mouse Y changes look continuously;
keyboard Up/Down changes it by one pixel per 60-Hz input frame. C recenters.
Weapon hitscan and projectile Z remain horizontal/classic-Doom-style for now.

## Link chat

`WITH_LINK_CHAT=1` enables the chat field already present in the
Catacombs-derived transport. The packet is still 8 bytes: byte 6 uses its low 7
bits for one chat character and high bit for ACK validity.

- T: start chat in LINK DEATHMATCH
- type printable text (28 displayed characters)
- Backspace: edit
- Enter: finish/send the line
- Esc: cancel the local line

Gameplay keyboard movement is suppressed while typing, but controller/mouse
input can continue. The outgoing queue is 8 characters; the remote line remains
visible for roughly four seconds after activity. Unsupported punctuation is
sent/displayed as `?` so it cannot silently disappear in the tiny 3x5 font.

Enabling chat grows the shared network workspace from 118 to 134 bytes. Pass 10
also adds the local chat/mouse/keyboard state, so the real AVR SRAM report should
be checked even though the host object remains modest.

## Validation completed here

- strict host compile of `DoomWireframe.c` for E1M1, E1M3, MAP01 and MAP07;
- strict host syntax compile of `SerialLink.c` with `WITH_LINK_CHAT=1`;
- strict host syntax compile of the modified `keyboard.c`;
- strict host syntax compile of `NetworkWorkspace.c` with chat enabled;
- 10-bit sine interpolation error check;
- old 8-bit player/projectile angle casts searched out of the gameplay path.

No `avr-gcc` is installed in this environment, so target flash/SRAM size and
real mouse/keyboard/link timing still require the normal Uzebox build/hardware.
