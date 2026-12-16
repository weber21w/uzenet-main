Contra Jungle 128x112 - Uzenet prototype
======================================

Build 2 (0.1.1): interleaved projectile updates and red/yellow field flicker.

This build makes the first level playable solo, with two local controllers,
or with two Uzenet consoles. It uses nearest sampling at 128x112, packed 4bpp
SPI framebuffers, 60 Hz simulation callbacks and a 30 fps drawing target.
Busy scenes can miss a drawing deadline; the simulation continues separately.
Uzenet advances one shared simulation step for each confirmed pair of inputs;
if a peer or link stalls, gameplay waits while display and audio continue.

Deploy exactly one file: default/CONTRA.UZE. Keep its name CONTRA.UZE when
copying it to the SD card. PackRom appends all asset banks using dependency=.
Do not copy any intermediate .DAT file to the SD card. A 128 KiB SPI RAM
expansion is sufficient. Use a current Uzenet ESP firmware and configure its
saved Wi-Fi/TLS connection with UNTool before choosing network play.

Controls
--------
  Menu: Up/Down, then Start.
  One Player: controller port 1.
  Two Local Players: controller ports 1 and 2.
  Two Uzenet Players: controller port 1 on each console. Room assigns seats.
  D-pad: move, aim, crouch and dive in water.
  A: jump; Down+A: drop through a platform when possible.
  B: fire. The standard rifle fires on presses; weapon pickups allow auto-fire.
  Start: pause/resume the shared game; retry after Game Over or Jungle Clear.
  Start+Select: return to the menu; in Uzenet play this closes the session.
  Select alone: restart a solo game.

Both network players must use the same build. The eight-byte Room identity is
CONTRA01, build 2. A compatibility digest covers the simulation, renderer,
transport, audio source and packaged assets. The UART switches temporarily
from UNTool's 9600-baud default to 115200; saved ESP configuration is unchanged.
The client uses redundant Room input transport, deferred lockstep grants,
automatic input delay up to four fields, retry-safe exchanges and periodic
shared-state checksums. A mismatch or transport failure stops the session.

Gameplay
--------
Jungle scrolls through all 13 NES screens. Both players have independent
movement, aiming, lives, invulnerability, weapons and projectile ownership,
and share a forward-only camera with a co-op tether. Scripted soldiers,
snipers, rotating guns, red turrets, pill boxes and flying capsules are joined
by weapon pickups, collapsing bridges, boss cannons, the final door and a
shared level-clear/retry sequence. Short live shot, hit and pickup effects
share the NES mixer with captured Jungle music and PCM percussion.

This remains a native port prototype. Player kinematics and selected enemy
routines are compared with the supplied unmodified US NES ROM. Generation,
supply flight, bridge timing, weapon behavior and the boss use bounded native
implementations; full original-engine/TAS parity is not claimed. Scoring,
continues and later-level gameplay remain to be ported. All eight background
banks are still in the appended payload for subsequent development; this
release's menu launches Jungle only. Hardware has not been tested.

Rendering and memory
--------------------
Two 28 KiB packed framebuffers occupy SPI addresses $00000-$06fff and
$08000-$0efff. Each row has a three-screen circular window plus a contiguous
wrap guard. Flash contains the deduplicated full-level tile atlas/map, which
is the clean source for dirty-span restoration. Columns stream ahead without
SD reads during gameplay. Opaque nametable patches are cached per buffer and
composited before mobile actors. Player 2 uses the original second NES palette.

Projectile positions refresh on the field between scene redraws. Scene redraws
retain that snapshot. A separate point overlay saves the actual byte beneath
each shot in each framebuffer, so bullets never widen actor restoration spans.
Reverse restoration handles overlapping shots. Palette entry zero, unused by
opaque scenery, alternates bright red and bright yellow every field without
repainting the level or switching to 8bpp. Simulation and collisions stay 60 Hz.

UART RX/TX work is fitted into fixed-cycle SPI scanout waits. Video-disabled
cache rebuilds have their own UART slot, so black transitions also drain the
two-byte hardware receiver. PA7 is open-drain flow control with room for the
ESP's complete 13-byte pause tail. Foreground owns RX consumption/TX production;
scanout and sync slots own RX production/TX consumption and flow control.

See verification/build.json for the exact release sizes and SHA-256. The
resident Jungle prefix is below 128 KiB; the worst packaged stage bank would
end at 116,848, leaving 14,224 bytes free. Stage-bank residency does not include
future enemy or gameplay assets. The padded UZE's appended dependency begins
at byte 61,952. Build verification checks padding, program CRC and every
concatenated dependency byte.

Build
-----
From the Uzebox demos checkout:
  python3 tools/build_jungle.py
or:
  make -C default

From the standalone client/source package, point to an existing Uzebox tree:
  UZEBOX_ROOT=/path/to/uzebox-master python3 tools/build_jungle.py

Generated headers and asset payloads in build/jungle allow reproduction
without distributing the original NES ROM or TAS. To regenerate art/music,
provide the user's Contra (USA).nes and FCEUX reference captures under assets,
then run tools/build_jungle.py --assets. The exporter consults the US Contra
disassembly at https://github.com/vermiceli/nes-contra-us. The fixed-cycle
2A03 mixer derives from ../Zelda3; SPI composition and UART scheduling derive
from the earlier SFA2 work. Shared UART v4/bootstrap code is vendored from
uzenet-main/custom-firmware and uzenet-main/uzenet-uzebox-client.

Dependencies: Python 3, avr-gcc/binutils, cc, the Uzebox kernel and PackRom.
Asset regeneration also needs Pillow, NumPy and Linux FCEUX. Test tools use
CUzeBox's localhost debug API. See tools/build_network_emulator.py for the
private timed-UART/stack probe; it does not change the shared emulator.

Validation
----------
  python3 tools/check_gameplay_core.py   # US NES player trace
  python3 tools/check_snipers.py         # US NES sniper routine fixtures
  python3 tools/check_guns.py            # US NES gun routine and PPU fixtures
  python3 tools/check_turrets.py         # US NES red-turret/PPU fixtures
  python3 tools/check_coop_core.py       # two-seat rules and full Jungle clear
  python3 tools/check_jungle.py          # physical controls, composition, 60/30
  python3 tools/check_raster.py          # all pixels of all 224 scanlines
  python3 tools/check_projectiles.py     # alternating phases, colors, restoration
  python3 tools/build_network_emulator.py
  CONTRA_NET_STEPS=3500 python3 tools/check_network_game.py

The network fixture runs two actual AVR images against the real ESP endpoint
with timed UART arrivals, two hardware RX slots and PA7 backpressure. Its peer
transport is in process; it is not a Wi-Fi or physical-console test. Release
reports and the exact controller route are included in verification/.
