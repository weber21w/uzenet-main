# Pass 36 — fast Build HLR, live vertical doors, higher jump

Pass 35's 16 depth buckets were too expensive on AVR: every sector wall was repeatedly loaded and transformed while each bucket searched for its next member. Pass 36 uses a single local wall ordering pass instead. The ordering key is a cheap midpoint distance in compact map space (no view sine/cosine multiplies), and each wall is then projected once for actual rendering. `doom_render_seg()` publishes a surviving Build portal from that same projection so portal discovery does not transform the wall again.

The Build renderer again uses one global `clip_top[]/clip_bottom[]` aperture. Pending sectors are selected by nearest projected portal depth. Duplicate pending portals to the same sector are merged before the sector is rendered, preserving the four-edge inner-loop case used by E1L1's raised crate while keeping one render visit per sector.

The SE11 vertical-door bug was independent of USE detection. The static Build segment loader marked a collapsed two-sided door as `DOOM_SEG_SOLID`. Dynamic ceiling updates changed `fc/bc` but never cleared that cached bit, so collision and rendering remained solid after the mover sound. Pass 36 recomputes two-sided Build solidity immediately after applying dynamic door heights. One-sided and explicit blocking walls remain permanently solid. Theater leaves 145/146 still open together and stay open.

`DOOM_JUMP_VEL88` is raised from 512 to 576. With the existing 30 Hz integration/gravity this changes the free jump apex from about 11.6 to 14.6 compact Z units without changing gravity.

Static E1L1 generated data is unchanged at 10,481 bytes (11,028 bytes including the shared Build projection tables). The Pass 36 Build renderer scratch is approximately 314 bytes: 24 x 6-byte pending items, 40 bytes of sector-seen flags, 124 bytes of local wall-order keys, and 6 bytes of last-portal state.
