# Build 102: incoming UzeNet chat footer

Incoming channel-0 chat uses the bottom eight existing scanlines (176–183).
The private Mode 13 scanout draws 26 six-pixel-wide font cells, with a black
two-pixel margin on each side. The existing uppercase font supplies the glyphs;
there is no additional font bitmap, scanline, or RAM tile allocation.
The footer covers the lava while a message is visible and then reveals the
current playfield again. It remains visible during the pause menu.

This is reception only. There is no controller text-entry or send interface.
An external client must send chat through the existing firmware OOB channel.
Lowercase becomes uppercase; supported glyphs are letters, digits, dash and
angle brackets. Other characters appear as spaces.

The existing firmware protocol has all required commands, but its drop-in
join handler currently acknowledges every pending OOB message, including chat.
Reception therefore requires the small channel-filter fix supplied in
`patches/firmware-dropin-chat.patch`. Shared firmware has deliberately not been
edited. The paired reception test uses a private emulator copy with that fix;
the unmodified firmware discards chat before the AVR sees it.

The AVR keeps at most 28 characters in 21 bytes of six-bit glyphs and five
control bytes. Longer messages stay in the ESP and are fetched in 14-byte
chunks. Each page enters from the right and advances by one character every
six video fields. Only after it scrolls out does NEXT advance the firmware
cursor. The final NEXT consumes the message. UART work is limited to one chat
transaction per confirmed gameplay step. Chat state is excluded from game
hashes, prediction and late-join snapshots.

The decoder, glyph mapper, scroll controls and scanline renderer are standalone
assembly, with retained C references for parity testing. The scanout preserves
the enclosing video loop's line counter and maintains nine cycles per pixel.
The build places the font remap on a known flash page and asserts that the
64-entry lookup cannot cross that page.

Resource use is 61,440 application flash bytes, 2,128 fixed SRAM bytes and
54 × 32-byte RAM tiles, leaving the required 240 bytes for stack. There is no
remaining application flash or SRAM headroom. The delivered UZE remains a
single 187,904-byte file with appended sample audio and score sectors.

Verification evidence is recorded in `default/native/iteration232-verification.json`.
This is a local development build; publishing is a separate action.

The shared-firmware patch can be checked from the UzeNet repository root with:

```
git apply --check --ignore-whitespace --directory=custom-firmware client-programs/Joust/patches/firmware-dropin-chat.patch
```

The private test emulator is built using
`tools/build_chat_test_emulator.py SOURCE DESTINATION --preserve-chat`.
Its sender uses the normal authenticated OOB transport; the only firmware fix
is to leave channels other than the join handler's `0xcf` pending for the game.
The unpatched emulator reproduces discarded chat while gameplay stays in sync.
