# Presentation polish — Pass93

Build2026122703 restores all eleven static information pages from unmodified
original-emulator captures: seven Learn pages, three points-earned pages and
the occupation explanation. Every7,680-byte HGR page is preserved, including
original wrapping, spacing, headings and color-adjust swatches. Source frame,
RAM and HGR hashes live in data/runtime/menu_pages/manifest.json. The occupation
explanation is held unchanged at source frames9240 and9360;9360 supplies its
recorded RAM snapshot. The dynamic occupation selector and other input screens
remain adaptations.

The pages compress to31,027 bytes in the cold portion of the same appended
payload. The existing resident SD reader and MECC PCK decoder display them;
none loads a new program. Existing line sets remain as read-error fallbacks.
The actual AVR menu tour checks all84,480 source bytes and guards programming/
SPM entry points, while comparing complete FLASH and EEPROM before and after
startup and journey information/menu tours.

The score page now follows WIN610..630: show base category points and total,
explain doubled carpenter or tripled farmer points, wait for acknowledgment,
then show the multiplied category points and total. Bankers have one score
page. The explanation remains on the final page, as in the original. A second
acknowledgment returns to the existing terminal score/name path. Displaying a
base score never edits party occupation, inventory or RNG. The score APIs share
quantity and scaled-category arithmetic to fit the resident raft program.

Original END/WIN fixtures verify1,313 cases,10,504 base category values,10,504
final values and10,504 display quantities, including serializer rounding,
half oxen, all occupations, health classes and rating boundaries. Actual AVR
checks observe numeric draw arguments and every quantity, description, point,
total and occupation-explanation glyph across all five score pages. Idle checks
verify separate confirmation gates; joypad starts the base page and keyboard
Space requests the multiplied page. The final records and ratings are checked
in EEPROM after name entry. FLASH/EEPROM and full party/RNG remain unchanged
through score display; only the existing terminal save writes EEPROM.

Release size:391,168 bytes. Menu45,700/61,440; journey61,348/61,440 (92 free);
raft61,268/61,440 (172 free). Static SRAM remains2,560/2,816/3,072. Resident
cache uses65,420 bytes, padded to65,536. Removing189 bytes of already-unused
hunting/old multiplier strings makes room for the explanation text. The retired
IDs are recorded in data/runtime/ui_retired_strings.json. Requires128 KiB SPI
RAM; only OREGON85.UZE is required on SD. SHA256:
cec7309ddf150c154451d735462ae70046a0e709f0446ba737846a1fd7b4deb1.

## Limits

This closes the listed static-page geometry and score reveal differences.
Original progressive printing, other dynamic menu geometry, physical hardware,
two physical online consoles and arbitrary gameplay histories remain unverified.
Accepted raft and hunting display timing, renderer fringes and analog colors
are unchanged. These visual comparisons do not establish exhaustive rule parity.
The prior river/hunting improvements and their scoped evidence are below.

## Historical Pass92

Build2026122702 restores the complete original hunting instruction page,
including its rifle artwork and text geometry. The static7,680-byte HGR page
comes from the unmodified original input-only capture; a2,014-byte MECC PCK
stream reuses the resident decoder. Two pad hints occupy verified blank space
beside the rifle. Every other framebuffer byte remains original. Capture and
source hashes are in data/runtime/hunting_instructions.json.

River results retain the completed crossing picture behind a wrapped dialog.
The loss list follows the wrapped message, uses nine-row spacing and places
(drowned) after the complete name. The redundant loss heading is removed;
source result messages include their own You lose suffix. Four original river
histories retain exact inventory, numeric/cache, name, condition and RNG state.
The3,640 bytes outside the dialog/footer region remain identical to each
completed crossing picture. The bank rasterization and dialog geometry are
still adaptations, rather than pixel-certified original crossings.

The final score page now includes original resource quantities, full health and
resource descriptions, correct singular/plural wording, half-ox rounding and
cash with cents. Nine-row spacing and a right-side points column replace the
shortened summary labels. Three original-rule fixtures check actual AVR numeric
arguments and every quantity/description/points glyph, plus totals, ratings and
terminal record persistence for all occupations. The scoring APIs are unchanged.
The single final summary still replaces WIN's base-then-multiplied reveal.

Matt's General Store uses nine-row item spacing. The final item and its price
no longer overwrite the green separator. Other menu wrapping and fine geometry
remain documented presentation work.

## Packaging and residency

Static endgame text/month names and the17 landmark picture/music lookup records
move to the existing resident payload. Every lookup is checked against the
original assets. This is data migration; ordinary menus and hunting stay in the
resident executable and request no program reloads. All runtime data/programs
remain inside one padded OREGON85.UZE through packrom dependency=.

Release size:359,936 bytes. Menu45,778/61,440; journey61,348/61,440 (92 free);
raft61,328/61,440 (112 free). Static SRAM remains2,560/2,816/3,072. Resident
cache uses65,506 bytes, padded to65,536; requires128 KiB SPI RAM. SHA256:
2cb92943abaa45cdb58e89b767a0ca9909ffa209f623f9b89a80bd855c64a156.

## Validation and limits

Full build/preflight,41 compression roundtrips, all17 original picture/music
pairs, the menu/color tour, four actual AVR river histories, all three occupation
score/save paths, repeated resident hunts and ROM-hint/chapter handoffs are
recorded separately with the tested ROM hash. The continuous original-route
regression also reaches Oregon with1,798 points,12 landmark picture/music checks
and no later state injections. See tests/results/polish92 and
its verification.json for the completed release checks. The hunt logical oracle
remains separate from display-field cadence and seed-clock phase.

Raft/hunting timing, renderer fringes and analog colors are unchanged. Physical
hardware, two physical online consoles, arbitrary gameplay histories, original
progressive score printing and exact remaining menu geometry are unverified.
No new rule-parity claim follows from these visual comparisons.
