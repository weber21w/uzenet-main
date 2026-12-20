UFO Race 1.3.0 - build 2026121605

Copy only UFORACE.UZE to SD. All game assets/data are embedded.

Local GRAND PRIX: one human and three CPUs. LINK CABLE: two humans/two CPUs.
LINK / UZENET: one to four humans; the host controls empty CPU seats.
A thrusts; B brakes; Left/Right steer; START leaves a race.
The host selects GP/single race, cup/course, AI difficulty and 1/3/5 laps.
Every human confirms readiness. A continues after results/final standings.

Profile 8 owner-state racing uses the existing generic 14-byte SNAPSHOT and
LOBBY commands on custom UART-v4 firmware at 57600 baud. No new firmware
command or application admission gate is required. Each human simulates their
own car; the host runs CPUs and commits final times/places. Whole-world racing
states are asynchronous. All players need the same cartridge build.

Players connecting during a race wait until all current humans continue from
results, then take a CPU seat and inherit its GP points in the next round's
configuration. Every human readies again. New events reset everyone's scores.
Active disconnects end the match; reconnect/host migration are not implemented.
SPI RAM is optional for ghosts. No separate runtime SD files are needed.

Full public GP passed: three races, 3 lap(s) per race,
2->4 humans, between-race joins, inherited scores, all four finishers, matching
final results, 43084 matched remote owner
snapshot observations and new-event score reset. Alternating minimap halves
reduce drawing work and provide temporal translucency; markers remain solid.
Packed rectangles and a column font now meet the measured 60 Hz budget: zero
missed scanout deadlines in 6,144 AVR stress frames and 32740
complete GP client frames. Native tests cover all cups
with three laps, independent owners and delayed snapshots. See validation.json
and public-latejoin.json. Physical ESP multiplayer remains untested.

ROM SHA-256: b503360a31cf13fcf5e41e1b468465df5bcfd1f904abd552380f3c4e3cda3cc7
