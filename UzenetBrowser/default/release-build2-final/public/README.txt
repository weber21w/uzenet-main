Uzenet Browser v0.1.1 - build 2 (2026-12-14)

Room ROM ID: UZWEB001
SHA-256: b752042f66b62f7c2d7281b6eb895025575b510168e3ab278cc2fb5f629d1f30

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
When a connection fails, START retries immediately.

Website emulator: https://uzenet.us/try/browser/
Sign in with room.use and browser.use, then connect. The page runs the real
cartridge, with emulated SPI RAM and authenticated Room channel 11 networking.

Adds a signed-in website emulator preview using Room authentication and browser.use. Shows connection stages, permission errors and a busy service on the console. Fixes editing forms with multiple fields and opening linked pictures. Includes all SD assets in one padded UZE. Physical hardware qualification remains pending.

Native screenshots are actual emulator PORTC captures. Server page/picture
preview commands were injected through the diagnostic mailbox; that preview
does not itself establish full UART/ESP transport coverage. See validation.json
for the precise checks. Physical hardware qualification remains pending.

Build from source: extract source.tar.gz, install AVR GCC/binutils and a host
C++ compiler, then run make in UzenetBrowser. Server requirements and setup are
documented in server/README.md. The preview page links its exact emulator and
frontend sources separately.
