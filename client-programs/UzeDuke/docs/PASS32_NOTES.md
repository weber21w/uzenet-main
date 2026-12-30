# Pass 32 — Build inner loops and simplified vertical doors

## Raised crate / island-sector visibility

The raised crate immediately after E1L1's silent shaft transfer is Build sector 261. It is enclosed by the inner loop of sector 182. Build inner loops intentionally have opposite winding from the sector's outer loop, so the inherited Doom-style front-facing test rejected those portal walls. This made sector 261 effectively invisible until point-location selected it while the player stood inside its footprint.

For `DOOM_BUILD_MAP`, wall and portal visibility no longer depends on polygon winding. Near-plane, horizontal-FOV and screen-aperture clipping do the rejection. The Doom BSP path keeps its existing facing test. Multiple pending portal edges to the same neighboring Build sector are merged before rendering so an island reached through several sides gets the union of those visible screen spans.

## Duke SE11 -> Doom-style vertical doors

The packer recognizes E1L1 Sector Effector 11 sprites in sector-tag-23 swinging-door leaves. Instead of rotating the geometry, each leaf keeps its XY footprint and becomes a vertical door whose ceiling starts at the floor and rises to the highest adjacent-sector ceiling. Leaves with the same SE11 hitag/channel share one USE mask, so paired leaves open together.

E1L1 contains 11 SE11 leaves in seven groups. The movie-theater entrance is sectors 145 and 146, channel 221. Pressing USE near either hinge opens both leaves. Simplified SE11 doors remain open in this test build; general rotating sectors and other moving-sector machinery remain omitted.

## Size

- Pass 31 static E1L1 payload: 10,349 bytes
- Pass 32 static E1L1 payload: 10,481 bytes
- Door support increase: 132 bytes
- Projection/reciprocal tables: 547 bytes
- Known generated constant total: 11,028 bytes

Bots remain disabled by default and the E1L1 test-loadout build still starts with every currently implemented weapon and maximum ammo.
