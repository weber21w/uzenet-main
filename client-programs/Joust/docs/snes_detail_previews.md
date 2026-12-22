# Native-grid SNES-inspired detail previews

Visual proposals only. Verified local build 54 and public build 50 remain
unchanged. No production palettes, generated shipping graphics or ROM were edited.

The tool tools/preview_snes_details.py reads the current generated asset pipeline,
assembles the actual native body/rider layers (rider at +1,+1), and draws enlarged
nearest-neighbor contact sheets and fixed-position source-scenery mockups.

Gameplay option A adds sparse highlight/shadow accents while retaining family
colors. B starts from A and adds warmer shared inks to P1/enemy necks and legs;
P2 retains its white neck. B approximates SNES browns with the existing palette
and can look reddish. The rider helmet/lance highlights are consistent between
all eight body frames. Every affected body/rider tile keeps exactly the original
transparency mask; horizontal mirrors are checked too. No extra colors, shape,
anchor, animation frame or background changes are introduced. These are authored
native-grid lighting ideas inspired by the SNES reference, not its sprites resized.

Title options: current two visible inks; original lettering with nine total
colors including black; and the SNES banner quantized to fourteen total colors.
The shaded original preserves its opacity silhouette and still needs 45 unique
logo tiles plus three border tiles. The resized SNES banner needs 46 plus three.
Both title mockups use a separate palette, reserve border slot 6, preserve white
font slot 12, and need full game-palette restoration on leaving the title.
Title UI placement/font are taken from current code; border shows one fixed phase.

Approximate artwork-only sizes: shaded original 1,255 extended-pair PackBits bytes,
versus 595 current two-bit compressed bytes (+660); SNES banner 1,070 (+475).
Decoder, palette, mapping, placement/alignment, runtime timings and actual flash
fit have not been built. Shared-row dictionary estimates before native partition
packing grow about 30 bytes for A or 90 for B. Logical unique sprite tile counts
stay the same in this study. These estimates are not final linked-ROM sizes.

Artifacts: default/native/snes-detail-previews/title-options.png,
bird-options.png, gameplay-options.png, player1-animation.gif, individual
native-resolution PNGs and preview-report.json. The report records the unchanged
production ROM SHA-256 and mask checks. These previews are outside source-release
archive inputs; only the regeneration tools/docs would be included.


Refinement pass: tools/preview_snes_refinements.py regenerates the preview set.
Original lettering now uses a consistent seven-color bevel without checker-like
interior blocks: 1,180 compressed artwork bytes (+585 versus shipping), 48 tiles
including the border. Warm P1/P2 legs share palette inks 9 and 4; their necks
remain distinct. Warm row-dictionary estimate is now +70 bytes.

background-options.png compares current scenery with recolored existing rock
pixels (2->4, 7->11, 9->10, 5->9), leaving lava and all pixel coverage unchanged.
This uses the current palette and no additional sprite RAM tiles, but its red
midtones approximate brown and are visibly pinker than SNES. A closer brown
would require a shared gameplay palette tradeoff. Scenery lookup/bridge variants
must be recolored consistently if adopted; this preview is not production code.

font-options.png extracts the observed 5x7 SNES title glyphs directly from
joust-title.png. It compares those shapes in our 8-pixel cells against original
6-pixel spacing. Only the sampled text is decoded, not a complete font. Wider
letters such as the observed M need individual checking but still fit 8 pixels.
Keeping current cells permits font substitution without changing layout; compact
6-pixel text would need a rendering/layout change and can span more tile cells.
No shipping ROM changes or timing/linked-size claims are made for these previews.
