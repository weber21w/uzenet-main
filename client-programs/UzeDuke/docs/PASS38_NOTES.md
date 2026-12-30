# Pass 38 — intra-bin ordering + fast Build hitscan

Pass 37 was substantially faster, confirming that cached per-sector vertex transforms and one-pass coarse depth lists are a better AVR trade than the earlier recursive/continuation renderers.  Testing still showed angle-dependent line-order errors around E1L1's raised crate and dumpster.  Pass 38 keeps the 16 coarse bins but sorts only the walls already sharing one bin by their exact clamped near-endpoint depth.  No extra transforms or divisions are introduced.

The large pause on SSG/chaingun fire came from the Doom long-hitscan fallback: a 2048-unit ray was sampled 64 times, and each sample could resolve a Build sector.  The SSG repeats that for nine pellets.  Build maps now use direct flat-sector ray traversal.  Each sector's vertices are loaded once into the existing temporary cache, its nearest crossed wall is found, floor/ceiling crossing is checked over that interval, and an open wall advances directly to its neighboring sector.  Doom BSP maps retain the old sampled path unchanged.

A deterministic host-side E1L1 workload using 448 rays from the seven deathmatch starts measured 3.248 sector visits and 33.44 tested walls per ray on average, with maxima of 10 sectors and 81 walls.  The prior SSG path could request 576 sampled point/sector locations before its wall checks.
