Uzenet Browser v0.1.0 - build 1 (2026-12-14)

Room ROM ID: UZWEB001
SHA-256: b13c84e0f3c5f8ef614c5bcf972e22e263e5ae23932cf3ca1fc824ab81ef0987

Copy only UZEBROWS.UZE to the SD-card root and retain this filename.
The padded UZE contains its complete startup image payload. No separate runtime
data file is needed. Requires Bootloader 5 and at least 128 KiB SPI RAM, plus a
provisioned ESP8266 running compatible Uzenet firmware for online browsing.

The dedicated server service uses tunnel 11 and requires room.use/browser.use.
It does not use game matchmaking or consume a game session. Chromium runs on
the server; the console receives 64-column text and eight-color picture bands.

D-pad up/down: scroll. Left/right: select item. A: open. B: back.
L/R: page. X: enter URL. Y: picture. START: reload. SELECT: keyboard.
Keyboard: arrows choose, A types, B deletes, START submits, X cancels.

Initial development release. Dedicated browser service on tunnel 11 with browser.use permission. Includes all SD assets in one padded UZE. Native emulator rendering and server protocol checks passed; physical hardware qualification remains pending.

Native screenshots are actual emulator PORTC captures. Server page/picture
preview commands were injected through the diagnostic mailbox; that preview
does not itself establish full UART/ESP transport coverage. See validation.json
for the precise checks. Physical hardware qualification remains pending.

Build from source: extract source.tar.gz, install AVR GCC/binutils and a host
C++ compiler, then run make in UzenetBrowser. Server requirements and setup are
documented in server/README.md. The website emulator's UNOS adapter is separate.
