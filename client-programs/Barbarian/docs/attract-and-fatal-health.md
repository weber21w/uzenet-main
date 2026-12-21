# Idle demonstration and decapitation health

Current 30-second ROM and checks: `build/attract-30-summary.json`.

The title advances the retained game's `GOTOU == 100` delay, extended to 1,500
game ticks at 50 Hz, about 30 seconds. Arena loading follows that threshold.
The previous 200-tick/four-second delay was increased at the user's request.
It then runs the
existing demonstration AI with the original forest/level-four settings.
There is no new idle timer or extra SRAM/SPI allocation.

Activity on either controller resets and suspends the title wait. Any button or
direction exits demonstration combat to the title. That input is consumed,
including held START+SELECT, so exiting cannot select a game, pause the demo or
join UzeNet. The source's round-return label cycles through the title and another
wait. Controls, connection screens and paused games remain outside attract mode.
Starting a normal match clears demo mode. B and Y remain action buttons.

The existing sword-hit callback now zeros the decapitated victim's health at
the hit, for either player and facing. It selects that victim's next HUD slot,
so the first subsequent life-bar draw clears the gauge in both framebuffers.
Ordinary hits retain the existing staggered HUD schedule. Kicks and headbutts
retain their previous staining/health behavior.

The callback is a 76-byte assembly leaf, compared with the prior 84-byte C
callback. It retains the independent C oracle and build-checked structure offsets.
It uses no stack, SPI or interrupt masking. Shared title/clock-reset helpers and
byte-sized pad handling keep the new features within the 60 KiB application.
The later 30-second adjustment changes only the title-delay constant and its
comment in `Barbarian.c`; it adds no runtime storage or code size.

The 30-second native check covers the full idle interval, live demo AI, twenty exits across
both controllers, held-input gates, the round-return label, readable controls,
normal match entry and paused-game exclusion. Prior verification of the original
attract/health implementation covered 4,096 hit-oracle cases
and 24 first-draw HUD cases; actual AVR gameplay fixtures include decapitations
of both players in both directions. Online Back/Quit, sync and 18-clock SPI
timing were checked on that implementation's ROM. All 107 PNGs and the appended graphics,
sound and music payload remain unchanged.

The original implementation's ROM SHA-256 is
`a8c5494eced003d35b1981ff9e23feb0bacf4a4dd4e7916b3c903f3331208a46`.
`tools/summarize_attract.py` records that exact-ROM evidence in
`build/attract-summary.json` and freezes the reports under `build/attract-evidence`.
Both ROMs use 61,432 / 61,440 flash bytes and 3,603 / 4,096 static SRAM
bytes. Native stack margins are 187 bytes offline and 214 bytes per online
console. All 86 native gameplay fixtures and the settled two-console checks pass.
