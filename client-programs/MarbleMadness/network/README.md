# Campaign Uzenet transport

This candidate uses game identity MMMV0001 with a generated compatibility
fingerprint. UART-v4 framing, admission, retries and CTS use the established
UnMinimal client. Prediction/rollback is disabled: every simulation step uses
the two inputs returned by the endpoint's grant, including delayed local input.

The client settles and compares canonical state checksums every 64 steps. A
terminal race can request the next course only after peer confirmation. At the
settled loading fence it exports the next request tag, seat, target and frame
into the CRC-checked campaign carry record. The module session remains open
while Bootloader 5 replaces the application. The new course imports that small
transport record, enters the two-peer loading barrier and confirms its first
post-load state before presenting play. Final-course restart follows the same
fence. Failed checks stop the client; cancellation closes the session before
returning to the menu.

The mixer polls RX/CTS in fixed-time scanline paths. HSYNC is 175 cycles,
equalizing is 66 and serration is 54; the HSYNC rise remains at cycle127.
Endpoint/loopback tests and ring-delivery fixtures are distinct from physical
module and Internet qualification. No networking keys or provisioned account
credentials are included in the game source or ROM.
