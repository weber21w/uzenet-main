Uzesweeper - Uzenet co-op, 2026-12-16 r3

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

Validation: the native syncing-HUD sanitizer cases cover short waits, exact
threshold, queue/in-flight handoff, maximum count, timer wrap and immediate
clearing, with unchanged protocol state. Independent board/preview/cache/input
and package checks pass. Two actual AVR consoles pass preview conflicts,
queued inputs, restart, quit/rejoin and disconnected-peer cleanup.
Two live browsers loading the published r3 ROM passed all 57 compared states,
real SYNC 4 rendering for four pending actions, no early display, and clearing
after confirmation. See validation.json and PUBLIC_BROWSER_TEST.txt. Physical consoles
remain unqualified.

ROM SHA-256: 8f54c647aa1c8f0b99806c4f436a70dfd0faeace4ad4255992ace4a11b1216d4
ROM size: 90,453 bytes (512 header + 61,440 padded program + 28,501 payload).

R3 adds SYNC N beside the control hint after roughly 200 ms of pending local
actions. It counts queued/in-flight clicks, excludes cursor/timer updates, and
clears when confirmed. Local reveal/flag feedback remains immediate.
