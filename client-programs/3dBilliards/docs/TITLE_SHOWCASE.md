# Table-first title screen

The title shows the full 3D table, cue ball and rack, with a large BILLIARDS
wordmark and a small 3D badge. The camera sweeps through the nine cached views
while idle. One selected option appears in the bottom bar with a small Up/Down
indicator; the felt is clear of menu paragraphs.

Local Match, Online Match, Practice, Race and Instructions remain available.
Up/Down or vertical mouse motion chooses an option. Confirm, race adjustment,
mouse controls and the direct Instructions shortcuts retain their behavior.
The detailed controls stay in Instructions. Leaving the title restores the
ordinary HUD and removes the presentation-only rack and logo.

The enlarged wordmark reuses the existing monochrome font and respects the
24-pixel RAM scanout margin. The scene reuses the existing table cache and
ball renderer. No static SRAM or runtime sidecar asset was added. One padded
.uze contains all runtime data and the appended dependency payload.

The only shared-source edit is a conditional title drawing hook in
DrawHudStatus. Removing that wrapper reproduces the prior shared source byte
for byte; shared-core.json records this reviewed presentation-only revision.
Title input handling, rules, ball/match records, physics and network code stay
unchanged. Compatibility remains 0x9f9e1acd, shared with Uze8Ball build 8.

Checks cover every enlarged glyph pixel in all nine views, a complete visible
cue/rack scene, idle camera movement, clean title/HUD transitions, atomic frame
publication and interrupted-SPI retry. Native tests exercise every title
option, Instructions, race settings, joypads and both mouse ports, and check
that the idle scene never alters ball or match records. Captures and receipts
are in docs/validation/title-showcase*. This title revision is included in build 3; the receipts identify the tested
cartridge before publication.

Program: 61,404 / 61,440 bytes. Static SRAM: 3,264 bytes, with the 64-byte guard
and 400-byte main stack intact. Cartridge: 61,992 bytes including its 40-byte
embedded dependency payload. Requires the existing 128 KiB SPI RAM.

A complete six-shot mixed 3D/2D match also passed on private verified TLS,
with matching ball and match state after every shot and an independent manual
camera check. This verifies the existing power-r1 crossplay contract.
