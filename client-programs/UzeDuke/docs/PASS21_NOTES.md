# Pass 21: teleport infrastructure + portal-routing bots

## Teleports

The WAD generators now recognize standard player teleports:

- linedef special 39: W1 teleport
- linedef special 97: WR teleport
- THING type 14: teleport destination

The destination is matched through the linedef tag to the destination's sector. Runtime support preserves destination angle/height, clears vertical velocity, telefrags an occupied destination, recenters local mouse pitch, and gives source/destination puff feedback. W1 triggers use a compact one-byte used mask; WR remains repeatable.

E1M1, E1M3, MAP01 and MAP07 contain no standard teleport lines or type-14 destinations, so `DOOM_TELEPORT_COUNT` is zero in every current ROM and the teleport runtime compiles away. This support is for adding later Doom-format maps without another engine redesign.

## Bot navigation

The original bot fallback wandered between deathmatch starts when it lost LOS. Pass 21 generates a compact graph of real two-sided sector portals. When two sectors share several linedefs, only the widest portal is retained to reduce flash.

Per map:

| map | sectors | directed portal edges | graph metadata bytes* |
|---|---:|---:|---:|
| E1M1 | 85 | 200 | 1,193 |
| E1M3 | 177 | 384 | 2,353 |
| MAP01 | 59 | 128 | 826 |
| MAP07 | 29 | 74 | 453 |

`*` subsector->sector map + sector offsets + packed 4-byte portal edges.

At runtime a bot maps its exact BSP subsector to a sector, then runs BFS from the goal sector. The BFS parent table and queue borrow the non-visible Mode-23 draw buffer before `ArduboyClear()`, so route search consumes no permanent SRAM.

Bots now:

- remember the last visible opponent for about three seconds;
- route toward the remembered sector after LOS is lost;
- seek original WAD weapon/ammo/health/armor pickups after pursuit expires;
- prioritize missing weapons and emergency health;
- avoid damaging-floor pickups when health is low;
- steer toward a precomputed portal midpoint for the next route sector;
- still USE/jump when geometry, doors or lifts cause a temporary blockage;
- fall back to deathmatch-start wandering only when no useful pickup/remembered opponent is available.

Only one expensive bot decision refresh is still allowed per 30 Hz game tick, preserving the Pass-20 CPU budget for 1-3 bots.
