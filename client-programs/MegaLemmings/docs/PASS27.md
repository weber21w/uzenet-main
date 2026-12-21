# Pass 27 - current-Lix timer semantics and torus topology

Pass 27 continues directly from Pass 26's streamed-world engine. It does not
increase persistent AVR SRAM and it preserves the first 532 solo selector
positions and all Pass 26 level stream payloads.

## `#SECONDS` in current single-player Lix

The Lix level-format documentation states that `#SECONDS` is multiplayer
overtime metadata and has no effect in current single-player Lix. Old C++ Lix
builds before 2014 used single-player time limits, so old source files can still
contain the field.

MegaLemmings's old curation filter treated any positive `#SECONDS` as unsupported and
therefore excluded 35 source levels. Pass 27 keeps the flag in the offline scan
for provenance but no longer rejects a solo level because of it. This admits 29
new levels after all other compatibility checks, with zero runtime code or RAM
needed for a single-player countdown.

## Torus metadata without a larger `LevelMeta`

UZLP moves to version 9. Directory entry byte 72 now contains:

- bit 0: EXPLODER2/flinging ploder
- bit 1: horizontal torus (`TORUS_X`)
- bit 2: vertical torus (`TORUS_Y`)

The two torus bits are unpacked into previously spare `LevelMeta.metaReserved`
bits. `LevelMeta` therefore does not grow.

## Wrapped physics

Horizontal and/or vertical torus topology is honored by:

- camera coordinates and scrolling
- lemming movement and falling
- climber, basher, miner, digger, builder, platformer and flinger motion
- blocker proximity
- exits
- batter and explosion/flinger distance checks
- hazard death movement
- destructive/additive terrain edits that cross a seam

Distance-based interactions use the shortest wrapped displacement, so two
lemmings separated only by the seam interact as neighbors rather than as being
one map-width apart.

## Wrapped visual cache

Pass 26 stores immutable artwork as random-access 64x64 chunks and keeps a
256x128 SPI visual cache. A torus level whose width/height is not a multiple of
64 cannot simply alias the first chunk at the far edge because the seam can cut
through a chunk.

The v9 builder solves this offline. For a wrapped axis it emits a small virtual
overhang of 64x64 chunks whose pixels are sampled modulo the exact level
width/height. Runtime cache fills remain aligned and simple even on odd-sized
maps. Current mutable solidity/hazard visuals are reapplied while filling the
cache, so terrain edits remain authoritative.

Terrain edits away from a seam retain the normal fast Pass 26 tile path. Only a
mask that actually crosses a wrapped seam uses the slower per-pixel wrapped
path. This avoids imposing torus overhead on ordinary 50-60 lemming physics.

## Pack expansion

The same 874 tutorial/single source candidates are scanned:

- Pass 26: 532 conservative solo levels
- Pass 27: 605 conservative solo levels
- additions: 73
  - 29 admitted by correcting current-Lix `#SECONDS` semantics
  - 44 torus levels
- hidden 30+30 `Invertislands`: final entry 606

Among the 44 accepted torus levels:

- 24 wrap X only
- 10 wrap Y only
- 10 wrap both axes

The first 532 solo source IDs, titles, and all four compressed streams are
byte-identical to Pass 26. Invertislands and all 19 music stream payloads are
also unchanged; only absolute directory offsets move.

## Remaining compatibility blockers

269 of the 874 source candidates remain excluded. Reasons overlap:

- triggered traps/flingers: 181
- population above 60: 89
- more than four hatches/exits (or otherwise missing current gadget metadata): 44

Single-reason exclusions are 147 trap, 59 population, and 24 gadget-count
levels. Map dimensions, assignable skills, torus topology, and current-Lix solo
`#SECONDS` are no longer rejection reasons.
