# Original dual-score HUD: local build 58

Replaces build 57's alternating 6x8 score plaque with the original 7800 layout:
seven score characters (including the trailing units zero), four life icons,
two empty characters, seven P2 score characters and four P2 life icons. Both
scores are visible simultaneously in two-player play. P1 uses existing pale
yellow slot 3 and P2 existing pale green slot 13; no palette slot is changed.
Single-player mode explicitly blanks the second player's entire field. Up to
four life icons are shown, matching the original; gameplay life counts are
unchanged. P1/P2 labels and L-number counters are removed from this small HUD.

Characters use original 7800 three-by-five numeral outlines in four-by-eight
cells. The complete two-player HUD spans x32..127 (96x8), compared with build
57's 72-pixel one-player-at-a-time plaque. Showing both full scores therefore
uses the original wider black panel again; this does not remove the black
background or recover additional rock behind the glyphs. Other UI text retains
the previously adopted SNES-style font. Title, scenery and bird art are intact.

A row-major 128-byte flash mask table contains the ten original digits, the
original life icon and empty/reserved cells. It is generated directly from the
supplied ROM's character page, discarding the black-detail ink from the life
icon. Direct scanout chooses the existing player color and emits all four
pixels with nine-cycle spacing. RAM/ROM rendering at x0..31 and x128..159 is
retained, along with ordinary rendering above/below the eight HUD scanlines.
The build-57 twelve-cycle selector and cycle-311 active-video phase remain;
width is still 1,440 active cycles and full fields 476,840 cycles. Shared kernel
sources remain untouched: only Joust's generated copy gains this assembly.

The original game already maintains both players' character strings. A C-ABI
AVR leaf, JoustPackScoreRow, snapshots them into the same twelve VRAM bytes
used by the old HUD. It normalizes P2's character IDs to the P1 shapes and packs
two four-bit IDs per byte. A guaranteed gap nibble is set to 15 as the raster
marker (a blank font entry); the low nibble preserves the adjacent life icon.
The helper zeroes P2's field when PlayerCount is zero. The native view no longer
builds the larger text HUD; the main background pass packs the completed score
row after drawing the scenery. This preserves the held image across the logic
field and consumes no RAM tiles, new SRAM or extra packer call-stack saves.
The non-native analysis renderer retains its existing HUD code path.

Program: 61,200 bytes, saving 114 versus build 57; 240 application bytes free.
Fixed SRAM: 2,288 bytes; 49 RAM tiles, 240 stack bytes. Native flash background
bank returns to 112 slots because the three restored score-side tiles required
by the narrower plaque are no longer needed. Audio remains appended to the
same single JOUST78.UZE with the same sample pack and metadata.

Validation passes: 14 standard scenes (5,720 fields), 300-field focused score
checks with each audio backend, and synthesized priority stress. All DAC/source
pixel checks, nine-cycle holds, sync, composition deadlines and cadence pass.
Each score fixture checks 150 packed rows against the original character buffer
while alternating single/two-player flags, then exercises all twelve normalized
glyphs in both colored fields with four live RAM edge cells and a white final
pixel. That covers 7,200 packed character positions across both audio modes.
All 88 original P0/P1 glyph-row pairs have matching silhouettes.

Paired-network testing passes 105 completed-state matches, 145 steps on each
peer, join at step 40, a 61-field transfer, both-seat quit/re-entry and solo
wave-1 restart. Mixed sample/synth audio and local-prediction isolation pass.
UART errors: zero; maximum line deviation: two cycles. Video fixtures retain
at least 54 untouched stack bytes; paired guards retain 48. Hardware testing
is not claimed. A final comment-only rebuild is checked to produce the same
ROM hash as the tested binary; it does not require repeating the tests.

Report: default/native/iteration187-verification.json.
Archive: default/native/iteration187-build58/.
Actual two-player capture: default/native/iteration187-build58/two-player-game.png.
ROM SHA256: b07adf4ac21982dfca5ff6413fef9a4e6cf4acc928c44ffd061b263f678e5203.
Source provenance: b1038ea113478f21d980c586ba07e48083e88ff2ac46352fbb45802a05d5de67.

Local only. Public UzeNet remains build 56.
