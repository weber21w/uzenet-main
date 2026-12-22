# Local build 134: life-icon formatting in assembly

`tools/native_hud_lives_avr.S` replaces the remaining compiled-C
UpdatePlayerLivesDisplayed implementation. The original helper and public body
are retained without production compilation in `docs/reference/hud_lives.c.txt`.
Score-digit formatting remains C and is a separate future conversion.

DemoMode is checked on entry. An active call writes four glyphs at HUD offset 7,
then four at offset 20, with icon codes 11 and 22. Each glyph subtracts the live
life-counter byte from the descending index 3..0 and tests bit 7 of the wrapped
result. This preserves the original behavior even for nonstandard raw counts.
The helper reloads the life counter after every callback, retains the caller's
registers, and does not recheck DemoMode mid-call. Temp5E is reset at each seat
boundary; individual writes still belong to the existing nibble HUD writer.
No persistent SRAM or interrupt masking is introduced.

The fixture passes 139264 comparisons: 8192 mixed callback-mutation cases,
all 65536 pairs of life bytes, and 65536 DemoMode/counter/script combinations.
It compares the entire 1037-byte RAM image and all glyph callback snapshots
against retained C. Callbacks mutate life counts, DemoMode, Temp5E and another
RAM byte, and clobber caller-saved registers. Boundary canaries and r1 are
checked. Every timing batch has a lower maximum; the worst fixture call is
922 cycles versus 1020 for the reference C. These timings describe the fixture
with its mock writer, not a whole frame or a direct timing of the old linked ROM.

The production helper shrinks from 110 to 72 bytes. Two two-byte flash lookup
tables become unused, so the full program shrinks 42 bytes to 61132, leaving
308 before appended audio. SRAM remains 2000 fixed bytes, 60 tiles of 32 bytes
and a 176-byte stack reserve. The state map and 1040-byte Room payload are
unchanged. Compatibility ID advances to 134; displayed version is v1 development.
The packaged ROM remains 187904 bytes, with audio and score sectors identical
to build 133. Old/new production disassemblies are archived.

96 deterministic fixtures match all 1037 physical game-state bytes and carry
through 384 actual AVR Frame updates against build 133. Portable packed/unpacked
parity passes 19200 frames. All 9220 video fields pass, with independent source
pixel checks for every slot 0..59 on both audio backends. Worst preparation is
79082 cycles, two more than build 133; composition remains 100949. Sync, cadence,
compositor-overrun and retained-image checks pass. Peak stack remains 150,
leaving 26 untouched. Every runtime ROM test explicitly enforces a 16-byte guard.

Attract, offline builds, SPI-loaded audio and synthesized fallback pass. Explicit
no-SPI boots with and without BL5 pass scope checks for all 19 effects.
Paired play matches 138 states through 178 steps per seat, covering late join,
prediction, names, both-seat reentry and BACK/QUIT.
Hardware has not been tested. No shared firmware, shared kernel or shared CUEX
executable was changed. The private kernel source also remains unchanged.

CUEX remote HEAD remains 70a80ad5dff491d4dab2b171fa5c2160883f5085. Tests use the
clean isolated OpenSSL/Timer1/GPIO build, binary SHA
68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727.
Compact-HUD and flag comparison reports are retained explicitly as build-133
baseline evidence. Live automatic TLS remains build-128 historical evidence;
score submission remains unverified because the emulator score adapter is absent.
Nothing was published; public build remains 106.

`default/native/iteration264-verification.json` records results and hashes for
every file under `default/native/iteration264-build134/`, including final
artifacts, source snapshots, comparison reports, disassemblies and logs.
