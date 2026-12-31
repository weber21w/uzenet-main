# Credits

NHL '94 game design, logic and artwork: Electronic Arts and the original
development team. Converted assets and behavioral reference recordings in this
project come solely from the user's supplied NHL '94 SNES ROM.

Disassembly labels and sprite/rink format research:
[Abdul Ahmad, NHL94SNES](https://github.com/abdulahmad/NHL94SNES), revision
`d6c31a78e8bd0d0b38012613a98337dab5ee3477`; chaos, StaticEck,
McMarkis (Mhopkinsinc), and Drezz, with special thanks to smozoma and kingraph.
The disassembly credits McMarkis's NHL94SNESVault as an earlier reference.
Source files consulted here exclude music and sound assets. Findings are
checked against the user's original ROM rather than assumed from annotations.

Native C gameplay reference: [NHL94SNES-C-Port](https://github.com/abdulahmad/NHL94SNES-C-Port),
revision `d8158266bfa5284c3d9ef35b9cf4804bf5670520`, by iDNi Studios (INDIO),
from its earlier ninety-four-snes. It derives from Abdul Ahmad’s NHL94SNES,
with chaos, StaticEck, McMarkis (Mhopkinsinc), Drezz, smozoma and kingraph.
The upstream controller setup is credited to 1nput / pulseman; that desktop
controller implementation is not used here. Its MIT license accompanies
adapted source. The sound driver control flow was consulted to retain numeric timing and RNG behavior. Playback, sound CPU runtime, musical events and samples are omitted.

Uzebox kernel, SPI RAM driver, and the SPI video/compositor approach: Alec
Bourque, Sandor Zsuga (Jubatian), and Uzebox contributors; the local Contra and
SuperSmashTV projects. Copied SPI driver notices are preserved.
https://github.com/Uzebox/uzebox

Uzenet protocol, VM, AVR bootstrap and networking: Lee Weber and contributors.
SuperSmashTV provides the simulation/display partition and packed SPI raster
reference. MegaBomber provides the four-seat Ready-start / lockstep network
reference and minimal UART-v4 transport. ArduHockey provides an additional
four-console transport integration reference.
https://github.com/weber21w/uzenet-main
https://github.com/weber21w/cuzebox-ex

Snes9x is an offline reference-capture tool, never the port's runtime. Its
source project and license remain with the existing local Snes9x installation.
https://github.com/snes9xgit/snes9x

The copied Uzebox/transport code is GPL-3.0-or-later; see COPYING and preserved
source notices. Original game artwork remains attributed to its original
creators. This file must accompany source/release archives.
