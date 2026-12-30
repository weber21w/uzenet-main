# Pass 33 - Branch-local Build visibility

Pass 32 removed the incorrect polygon-winding rejection, but E1L1 still showed missing or out-of-order geometry in the outdoor area after the silent shaft transporter. The remaining problem was architectural: the Build renderer was sharing Doom's single destructive 128-column aperture between unrelated portal branches.

Pass 33 changes only the Build path:

- every queued sector carries its own incoming horizontal and vertical portal window;
- the 128-column clip arrays are reconstructed from that window when the branch is rendered, so a distant sibling branch cannot close columns belonging to a nearer branch;
- walls inside the current sector are sorted near-to-far before they modify the aperture;
- immediate parent-sector backtracking is rejected;
- a sector may be rendered through two distinct branch windows, preventing the first narrow route from permanently hiding a later useful view;
- duplicate windows are merged only when they came from the same parent sector.

This directly targets two E1L1 cases:

- the famous raised crate is sector 261, reached through the reversed inner loop of sector 182;
- the dumpster/fire construction is sector 184, nested inside the inner loop of sector 185 (and contains BOX/FIRE/FIRE2 sprites in the original map).

No BSP and no pixel Z-buffer were added. Static E1L1 map data is unchanged at 10,481 bytes. The new renderer uses additional SRAM for branch windows, two-visit state, and one-sector wall ordering; bots remain compiled out in the default renderer-test build.
