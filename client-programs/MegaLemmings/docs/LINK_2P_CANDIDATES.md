# Direct-link two-player candidate maps

The Lix source tree contains 366 maps under `levels/network/2p`. A conservative
scan was applied using MegaLemmings's current mechanics: intended for two players,
classic skills only, no triggered `.T` gadgets, no torus, 2-4 hatches/exits, and
source dimensions that fit the existing half-scale 512x192 world.

Four maps pass those restrictions:

| Map | Author | Source | MegaLemmings half-scale | Original initial/player | Notes |
|---|---|---|---:|---:|---|
| A Typical Level (2P) | Clam Spammer | `network/2p/clam/typical_level_2p.txt` | 320x160 | 100 | 2 hatches, 2 goals, Builder/Miner, no hazards |
| Thinned Fray | geoo | `network/2p/geoo/thinnedfray.txt` | 344x160 | 80 | 2 hatches, 2 goals, classic skills, no hazards |
| Invertislands | Hyperlodge | `network/2p/hyperlodge/invertislands.txt` | 480x152 | 30 | 2 hatches, 2 goals, permanent acid only |
| Play Bridge (2P) | Clam Spammer | `network/2p/clam/play_bridge_2p.txt` | 512x160 | 50 | 2 hatches, 2 goals, permanent fire/acid only |

`A Typical Level (2P)` and `Thinned Fray` are the best first link-cable maps:
they are the smallest and do not need hazard interaction.

Lix's `#INITIAL` is per player, so the original populations are much larger than
MegaLemmings's current 24-entry lemming pool. The first direct-link build should adapt
these maps to **12 lemmings per player / 24 total** rather than expanding the
pool and consuming more ATmega644 SRAM. Skill inventories should be scaled or
capped explicitly for the adapted versions.

A deterministic direct-link implementation can keep both worlds identical and
transmit only player actions. Each lemming needs one team/owner bit; the current
packed 10-byte `LemState` has spare flag bits, so this should not require a
larger per-lemming structure. Cursor/camera state can remain local to each
console.
