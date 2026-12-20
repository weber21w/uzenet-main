Uzesweeper - Uzenet co-op, 2026-12-20 r5

Copy ONLY uzesweeper.uze to SD. All runtime data is embedded in this single
padded UZE. No SPI RAM or separate SD data file is needed. Both consoles should
use this release. Reload the browser play page to load its updated status script.

R2 reuses completed predicted mine generation when the agreed opening has the
same seed, clicked cell, dimensions and mine count. Other openings regenerate
normally. It also fixes the browser's stale E3 warning after successful rebind:
the banner restores Online after a real successful input RUN.

Online play requires provisioned custom Uzenet UART-v4 ESP firmware with a saved
authenticated Room connection and 115200 UART baud, using the normal PA7/GPIO0
connection. Choose UZENET ONLINE on both title menus. Red supplies board settings;
blue adopts them. The browser supports public guest connections: load the game, click Play as guest
or Connect online, then choose UZENET ONLINE inside the cartridge.

The title opens directly to LOCAL GAME, UZENET ONLINE and LEVEL. Up/down selects;
A or START confirms. Left/right changes the level; A on LEVEL cycles it. Mouse
users click an option. Online exit/cancel returns to the title. The old in-game
ONLINE shortcut remains available. The initial face click has been removed.

Controls: D-pad/mouse moves the local cursor. A/left-button release reveals or
chords a number. B/right-button press cycles flag/question/covered. Dual mouse
buttons chord the original cell. Online START/face-left starts a shared board;
SELECT/face-right leaves. Either physical controller port can be used locally.
In the default browser mapping, S is A, A is B, Enter is Start and Tab is Select.

Local movement and provisional reveal/mark feedback proceed during network waits.
Incoming agreed actions reconcile both boards; conflicting remote actions can
correct a local preview. Eight actions can wait plus one in flight. The first
opening protects its surrounding 3x3 cells. Shared games do not write solo scores.

Validation: native board/chord, preview/cache, input, rebind, syncing-HUD,
browser status and package checks pass. Real AVR pad and mouse packets on both
ports verify direct online selection, level choice, cancel/return and held-input
guards. Two browser candidate cartridges against the live Room service passed
56 matching committed states, immediate local clicks, packet delay/outage,
SYNC count/clearing, shared restart and return to the title. The published-catalog browser run passed 67 matching committed states and
verified both clients return to the title. Hardware timing remains unqualified.

ROM SHA-256: 84468188b4aa318afdf81a33c823c05993d72c412333b56a1585f10ab4b5fd85
ROM size: 90,325 bytes (512 header + 61,440 padded program + 28,373 payload).

R4 retains SYNC N after roughly 200 ms of pending local actions. It counts
queued/in-flight clicks, excludes cursor/timer updates, and clears when
confirmed. Local reveal/flag feedback remains immediate.

R5 removes the two control-instruction lines at the bottom of the title screen.
The mode caption and Local/UzeNet/Level choices remain. The current ROM passed
rendered-title, local-entry/held-control and single-file packaging checks; its
standalone build matches byte for byte. The network checks above describe r4.
