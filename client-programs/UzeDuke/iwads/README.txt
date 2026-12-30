IWAD files are not distributed with DoomWireframe.

Pass 26 uses pre-generated compact headers from the Atari Jaguar Doom geometry
for the Doom 1 deathmatch maps:

  E1M1 <- Jaguar MAP01
  E1M2 <- Jaguar MAP02
  E1M3 <- Jaguar MAP03

To regenerate them, place your extracted Jaguar Doom WAD here as:

  iwads/doom_jaguar.wad

then run from default/:

  make jaguar-doom1-maps

or pass JAGUAR_WAD=/path/to/doom_jaguar.wad.

The generator auto-detects Jaguar big-endian WAD directory fields and decodes
Jaguar LZSS-compressed lumps before packing them into the compact Uzebox map
format.

E3M8 still requires a registered/Ultimate PC DOOM.WAD because it is not one of
the three Jaguar maps used for E1M1/E1M2/E1M3 in the current build set.

Pass 27 also supports a user-owned Duke 3D GRP for the experimental Build-map
renderer. Place it here as:

  iwads/DUKE3D.GRP

then run from default/:

  make duke-e1l1-map
  make MAP=E1L1

or pass DUKE_GRP=/path/to/DUKE3D.GRP. The converter extracts E1L1.MAP directly,
flattens sloped floors/ceilings, discards texture/sprite/effector metadata, and
writes only the compact static sector/portal geometry needed by the wireframe
engine.
