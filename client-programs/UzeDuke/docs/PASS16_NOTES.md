# Pass 16 — lifts + WAD pickups

## Lifts

Supported platform triggers are the classic lower/wait/return lift family used by the selected maps. Walk-over and USE/switch triggers are kept distinct. Each target sector has its own top and lowest-neighbor bottom height; tagged triggers can activate multiple lift sectors at once.

The per-seg low flag nibble remains SOLID/NOVT1/NOVT2/TWOSIDED. The previously unused high nibble encodes one lift id (up to seven) plus front/back side. This is sufficient for E1M3's six lift sectors without adding a byte to every seg. Door roles remain in their existing separate byte.

Subsector metadata is now one byte on every map:

- bits 0..3: door id + 1
- bits 4..6: lift id + 1
- bit 7: damaging floor

At 30 Hz a slow lift advances 45/256 prescaled Z units per tick, waits 90 game ticks at the bottom, then returns. Grounded players snap to the moving floor each tick so they ride the platform rather than falling after it.

## Pickups

Imported Doom THINGS:

- shotgun / SSG -> SSG
- rocket launcher
- plasma gun
- shells / shell boxes
- rockets / rocket boxes
- cells / cell packs
- stimpack / medikit

Counts: E1M1 18, E1M3 57, MAP01 16, MAP07 43.

Spawn loadout is SSG + 12 shells only. Rocket/plasma ownership comes from map pickups. Ammo caps are 50/20/100. Pickups respawn after 15 seconds using packed 4-bit cooldowns, so E1M3 needs only 29 SRAM bytes for all pickup timers.

The renderer chooses at most six nearby active pickups per frame and inserts those glyphs when their BSP subsector is visited. This bounds entity work and retains the existing portal aperture clipping without a Z buffer.

## Validation

- strict host syntax: E1M1, E1M3, MAP01, MAP07
- E1M1 lift top -> bottom -> wait -> top cycle
- dynamic lift seg floor changes with platform position
- rocket-launcher pickup grants ownership/ammo and enters cooldown
- pickup cooldown reaches active state again after 15 seconds
- map generator counts and compact-role limits checked

No target AVR link/size claim is made; `avr-gcc` is not installed in this environment.
