# Build 103: chat punctuation and coverage-table sharing

Chat supports uppercase A–Z, digits 0–9, space, `-`, `<`, `>`, `?`, comma and
period. Lowercase ASCII becomes uppercase. Unsupported input bytes render as
`?`; spaces remain blank. UTF-8 is not decoded, so a multibyte character can
produce several question marks.

The firmware limit remains 128 bytes per message, with 26 characters visible
at once. The AVR retains 28 characters per packed page and scrolls through
longer messages as before. Six-bit storage provides 64 glyph codes; the new
punctuation uses codes 52–54 without increasing the 26-byte chat state.

Three ROM glyph tiles use the same white ink and five-by-seven grid as the
existing font. The native remap now retains three formerly blank font slots;
the background mapper's removed-gap count changes from 12 to 9. The score
bitmap font moves out of the background alignment gap to preserve palette
alignment without wasting an additional 256-byte flash page.

To make space, sprite opacity partition tables share identical top/bottom
mask pairs. A deterministic offline layout gives each bank a byte-indexed
window into 321 shared pairs. A two-byte flash pointer heads each bank's index
table. The generator reconstructs and verifies every original pair. This
saves 398 bytes of table storage; the assembly lookup adds a fixed 20 cycles
per coverage query, with no extra persistent SRAM or work deferred to a later
field. Independent AVR tests cover all 131 sprite tiles, every sub-tile X/Y
position, both orientations, and further clipping cases.

The complete application uses 61,234 flash bytes, leaving 206. Fixed SRAM
remains 2,128 bytes, with 54 RAM tiles and 240 bytes available for stack.
Measured worst preparation/compositor times are 77,386/100,956 cycles; the
stress suite preserves 60 Hz scanout and its 30 Hz composition cadence.

The build-102 firmware dependency remains: the join handler must preserve
non-`0xcf` OOB messages for `CHAT_READ/NEXT`. Shared firmware is untouched.
The paired test uses the private emulator with the supplied
`patches/firmware-dropin-chat.patch` equivalent applied. It sends
`hello, uzenet. ok? @` and verifies the normalized glyphs, including `@` → `?`,
then verifies final message consumption and synchronized gameplay.

Evidence is recorded in `default/native/iteration233-verification.json`.
This build is local and has not been published.
