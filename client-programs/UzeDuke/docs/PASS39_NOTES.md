# Pass 39 — render-only BSP

Pass 39 keeps the Pass 38 Build gameplay and fast sector/portal hitscan but adds a second, host-generated representation used only to order wireframe world edges. The BSP is built after compact-space wall simplification, deduplicates two-sided physical boundaries, and splits edges only when needed for a valid global front-to-back ordering.

The AVR first runs a conservative horizontal portal-window PVS. Each encountered Build sector activates a small generated list of BSP ranges. Reaching the same sector through another portal expands its existing screen window and requeues it only if that union changes. Generated range-parent links mark active BSP ancestors, letting traversal skip inactive subtrees. The normal 128-column aperture then receives geometry in BSP near/range/far order.

Split fragments retain their source Build wall and 0..128 endpoint parameters. This avoids a second vertex pool; runtime reconstructs rare split points with a multiply/shift. Vertical edge drawing is suppressed at artificial split endpoints so the BSP itself does not become visible in the wireframe.

`BSP=0` retains Pass 38 for direct speed/visual comparison.
