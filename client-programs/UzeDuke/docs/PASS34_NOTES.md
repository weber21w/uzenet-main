# Pass 34 - Conservative Build visibility, one-way shaft, reliable doors

Pass 33 still allowed wall ordering inside a visible Build sector to destructively alter the branch aperture. That is unsafe for concave sectors, reversed inner loops and nested sector constructions: midpoint wall depth is not a complete screen-order relation.

Pass 34 makes the Build renderer completeness-first:

- every wall in a visible sector starts again from that sector's incoming portal aperture;
- a wall may clip only its own drawing and the child portal it exposes;
- sibling walls no longer hide each other;
- the old `BUILD_MAX_SECTOR_WALLS` ordering array and midpoint sort are removed;
- the existing two-bit sector visit counter now allows three branch windows at no extra SRAM cost.

This may reveal a few wire edges that would be hidden by textured opaque surfaces, but it should no longer delete real crate/dumpster/inner-loop geometry because another wall happened to render first. It is intended as the stable correctness baseline before selective hidden-line rejection is added back.

Player sector identity is also tracked independently from the global point-location hint. This matters for Build's room-over-room/transport tricks and prevents unrelated ray/entity queries from changing which sector the renderer considers the player to occupy.

E1L1's SE7 pair is intentionally simplified to one direction. The endpoint nearest the map-header start through ordinary portal connectivity is generated as the entry side. In E1L1 this is sector 272; it transfers downward to sector 259. The sector259 endpoint never triggers in reverse. General Build room-over-room transport is deliberately unsupported.

Finally, two-sided Build walls whose current floor/ceiling opening is zero are now renderer-solid. This makes the converted SE11 leaves real closed vertical doors. E1L1 theater sectors 145/146 open together as before, with a faster 256/256 Z-unit tick speed so the simplified vertical motion is obvious.

Static E1L1 map data remains 10,481 bytes.
