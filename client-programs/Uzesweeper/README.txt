Uzesweeper - Uzenet co-op, 2026-12-26 r6

Copy ONLY uzesweeper.uze to SD. All runtime data is embedded in this single
padded UZE. No SPI RAM or separate runtime data file is needed. Both clients
must use this r6 release; its late-join handshake is isolated from older builds.

Starting a game
----------------
Choose LOCAL GAME or UZENET ONLINE on the title, with LEVEL selected beforehand.
Up/down selects; A or START confirms; left/right changes level. Mouse users click
an option. In the web emulator, load Uzesweeper, connect online or play as guest,
then select UZENET ONLINE inside the cartridge.

In the waiting dialog, press A/START or click START PLAYING to play while waiting.
B/right click returns to the title before starting. After play begins, SELECT
or right click on the face exits. The open board accepts a late joiner without
resetting its minefield, reveals, marks, questions or timer. A percentage shows
the one-time transfer. Host clicks remain responsive and queued during it, then
confirm on both consoles. The canonical timer pauses during this transfer.
If both clients started boards, the red board is used. Once paired, shared
restart/exit rules apply; leaving ends the shared session.

Controls and records
---------------------
D-pad/mouse moves locally. A/left-button release reveals or chords a number.
B/right-button press cycles flag/question/covered. Dual mouse buttons chord the
original cell. START/face-left starts a shared board; SELECT/face-right leaves.
Browser defaults: arrows move, S is A, A is B, Enter is Start, Space/Tab is Select.
The emulator may auto-enable the ROM's mouse; F6 cycles mouse mode back to pad.

Online/co-op scores do not write EEPROM, including time spent alone on an open
online board. Only solo preset best times are persistent, through the SCORE menu.

Hardware online play uses provisioned custom Uzenet UART-v4 firmware at 115200
baud with a saved authenticated Room connection. Existing server/firmware
protocols are used; this release requires no shared server or firmware changes.

Validation
-----------
2240 sanitizer-checked snapshot round trips cover both source seats/codecs,
four sizes, empty/active/won/lost boards, exact layers/counters/PRNG/timer and
malformed metadata. Preview/sync/rebind tests cover host clicks during handoff.
The actual Win guard skips EEPROM score paths for online/co-op and preserves
solo score behavior. Published-catalog browser runs passed late join with retained
flags/questions/time, a 1.5-second delivery hold and one dropped packet, responsive
handoff clicks, delay/outage recovery, shared
restart and clean leave. Current published checks are in validation.json and
the source verification folder; earlier reports retain their original hashes.
Physical-console timing remains unqualified.

ROM SHA-256: ea9c16986a2d94252d59d208980de3122f6e729174b1bc64bdbe62730478a48b
ROM size: 90,325 bytes (512 header + 61,440 padded program + 28,373 payload).
