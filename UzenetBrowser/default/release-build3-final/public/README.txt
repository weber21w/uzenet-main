Uzenet Browser v0.2.0 - build 3 (2026-12-14)

Room ROM ID: UZWEB001
SHA-256: bbd45caead372d3ff787d5dcb06efba955ece29cda2f81955f71e09e5486b915

Copy only UZEBROWS.UZE to the SD-card root and retain this filename.
The padded UZE contains its complete startup image payload. No separate runtime
data file is needed. Requires Bootloader 5 and at least 128 KiB SPI RAM, plus a
provisioned ESP8266 running compatible Uzenet firmware for online browsing.

The dedicated server service uses tunnel 11 and requires room.use/browser.use.
It does not use game matchmaking or consume a game session. Chromium runs on
the server; the console receives 64-column text and eight-color picture bands.

D-pad up/down: scroll. Left/right: select item. A: open. B: back.
L/R: page. X: enter URL. Y: picture. START: reload. SELECT: keyboard.
Keyboard: arrows choose, A types, B deletes, START saves a field or opens a URL.
Activate the form's submit button after saving its fields. X cancels editing.
Joypad, mouse and UzeBus keyboard can operate together. Mouse left-click opens
an action on its text row; right-click goes back. A keyboard types directly into
an active URL/form field. Enter saves/opens, Escape cancels/goes back, arrows
navigate, Page Up/Down scroll, and Ctrl+L or F6 enters a URL.
When a connection fails, START retries immediately.
The service permits four independent registered-user sessions.

Website emulator: https://uzenet.us/try/browser/
Sign in with room.use and browser.use, then connect. The page runs the real
cartridge, with emulated SPI RAM and authenticated Room channel 11 networking.

Adds simultaneous joypad, mouse and UzeBus keyboard input using the shared UzeMOD polling sequence, direct text entry and mouse link selection. Production supports four registered users browsing concurrently with isolated sessions. All SD assets remain embedded in one padded UZE. Physical hardware qualification remains pending.

Native screenshots are actual emulator PORTC captures. Server page/picture
preview commands were injected through the diagnostic mailbox; that preview
does not itself establish full UART/ESP transport coverage. See validation.json
for the precise checks. Physical hardware qualification remains pending.

Build from source: extract source.tar.gz, install AVR GCC/binutils and a host
C++ compiler, then run make in UzenetBrowser. Server requirements and setup are
documented in server/README.md. The preview page links its exact emulator and
frontend sources separately.
