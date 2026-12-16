Uzesweeper - Uzenet co-op release, 2026-12-16

Copy ONLY uzesweeper.uze to your SD card. All required runtime data is
embedded in this single padded UZE. No SPI RAM or separate data file is needed.
Both consoles must use this release.

Online play: provision custom Uzenet UART-v4 ESP firmware with an authenticated
Room connection and saved 115200 UART baud. The normal PA7/GPIO0 connection is
required. Choose ONLINE in both consoles' game menus. Red supplies board settings;
blue adopts them. See UZENET.txt for setup and full behavior.

Controls: D-pad/mouse moves the local cursor. A/left-button release reveals or
chords a number. B/right-button press cycles flag/question/covered. Dual mouse
buttons chord the original cell. Online START/face-left starts a shared board;
SELECT/face-right leaves. Either physical controller port can be used locally.

Local movement and provisional reveal/mark feedback proceed during network waits.
Incoming agreed actions reconcile both boards, so conflicting remote actions can
correct a local preview. Up to eight actions can wait plus one in flight. The
first opening protects its surrounding 3x3 cells. Shared games do not write solo
high scores. UDP rebind now retries the retained input instead of aborting it.

Validation: two actual AVR emulators passed 80 +/-20, 150 +/-50 and 300 +/-100 ms
injected UDP delay with 5%, 15% and 30% packet loss. Both boards converged through
conflicting marks and four-click outage backlogs. Local feedback took 1..2 video
fields overall, one field for every impaired-network action. A first-opening
flood/cursor test also passed under the strongest impairment. Physical consoles
and live Internet gameplay have not been qualified. See validation.json.

ROM SHA-256: 38e60328e705ccc316e70ac5a266edf8aa4a3f5feb5fb3be2f8d562b58733e57
ROM size: 90,453 bytes (512 header + 61,440 padded program + 28,501 payload).
