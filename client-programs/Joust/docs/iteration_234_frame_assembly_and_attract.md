# Build 104: assembly frame sequencing and two-player attract

The idle title/high-score cycle now starts two AI-controlled players on wave
20 (internal level 19, BCD display value 0x20). It uses the original wave and
skill tables: Beginner/Intermediate/Advanced/Expert start 8/6/6/8 enemies.
Both player slots therefore join six to eight enemy slots. Scores start at
zero, both players retain the normal demo AI, and demo scores are not saved.

Initialization follows normal new-game setup, selects the later wave, then
spawns its enemies immediately. It cancels the obsolete first-wave lava entry
routine and delayed wave initializer so neither can initialize the scene a
second time. The selected skill is preserved. Input from either seat returns
to the title; the existing timer also ends attract play. A subsequent normal
game still starts at wave one with the selected player count.

`Frame()` is now a 40-byte standalone assembly function. It retains the NMI,
front-end gate, game-ending delay, object update, event scheduler, message,
display initialization and commit order, including both early-return paths.
The 806-byte front-end gate remains C and is explicitly callable rather than
being inlined into `Frame()`. Attract initialization is a separate 72-byte
assembly routine; retained C implementations serve as independent test
references. No new persistent SRAM is allocated.

The complete program uses 61,294 flash bytes (146 free), 2,128 fixed SRAM
bytes and 54 × 32-byte RAM tiles, leaving the required 240-byte stack reserve.
Worst measured preparation is 77,404 cycles, 18 more than build 103 after
separating the C state gate. Worst compositor time remains 100,956 cycles.
There is no heavy/light frame amortization; all stress scenes meet their
deadlines with stable 60 Hz scanout and 30 Hz composition.

Verification includes 1,024 AVR callback-order/full-RAM parity cases, host
front-end regressions at all four skills, 18 SPI-audio video scenes including
actual attract gameplay, and a synthesized-audio full-pool scene. Actual
attract reaches eight normal birds and admits eight for rendering. The full
UI test verifies natural idle entry, both players moving, P2 input exit,
timeout exit, unchanged SD/EEPROM scores, and a normal wave-one new game.
The two-console test verifies late join, names, BACK/QUIT, prediction motion,
and unchanged shared simulation state. Hardware was not tested.

`default/native/iteration234-verification.json` contains the results; the
compact build/evidence archive is `default/native/iteration234-build104`.
The chat firmware dependency from build 103 is unchanged. Shared firmware and
the shared Uzebox kernel have not been edited. This build is not published.
