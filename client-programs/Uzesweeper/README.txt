Uzesweeper - Uzenet co-op, 2026-12-16 r2

Copy ONLY uzesweeper.uze to SD. All runtime data is embedded in this single
padded UZE. No SPI RAM or separate SD data file is needed. Both consoles should
use this release. Reload the browser play page to load its updated status script.

R2 reuses completed predicted mine generation when the agreed opening has the
same seed, clicked cell, dimensions and mine count. Other openings regenerate
normally. It also fixes the browser's stale E3 warning after successful rebind:
the banner restores Online after a real successful input RUN.

Online play requires provisioned custom Uzenet UART-v4 ESP firmware with a saved
authenticated Room connection and 115200 UART baud, using the normal PA7/GPIO0
connection. Choose ONLINE from both game menus. Red supplies board settings;
blue adopts them. The browser supports public guest connections.

Controls: D-pad/mouse moves the local cursor. A/left-button release reveals or
chords a number. B/right-button press cycles flag/question/covered. Dual mouse
buttons chord the original cell. Online START/face-left starts a shared board;
SELECT/face-right leaves. Either physical controller port can be used locally.
In the default browser mapping, S is A, A is B, Enter is Start and Tab is Select.

Local movement and provisional reveal/mark feedback proceed during network waits.
Incoming agreed actions reconcile both boards; conflicting remote actions can
correct a local preview. Eight actions can wait plus one in flight. The first
opening protects its surrounding 3x3 cells. Shared games do not write solo scores.

Validation: native sanitizer/oracle cases cover matching/competing openings and
cache keys, generation count, PRNG and fallback. Two AVR consoles passed first
opening conflict, queued input, restart, quit/rejoin and disconnect recovery.
First-opening flood/cursor checks passed real UDP delay/jitter and 30% loss.
Two browser clients loading the published r2 files passed delayed/held input,
67 exact matched committed board states, both cached openings and recovered
Online status. Local updates took 1..2 emulated fields. The report retains all
wall-time samples, including one 114.6 ms observation; median was 20.95 ms.
See validation.json and PUBLIC_BROWSER_TEST.txt for current exact-ROM evidence.
Physical consoles and native Internet play remain unqualified.

ROM SHA-256: 28235deb809db65a0895643f71adf94f446c0a418066fe6e32ff2dc97360d3b1
ROM size: 90,453 bytes (512 header + 61,440 padded program + 28,501 payload).
