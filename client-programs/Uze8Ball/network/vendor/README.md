# Uzenet UART v4 client

`un_minimal.[ch]`, `un_wire.[ch]`, and `un_diagnostics.h` are copied unchanged
from this checkout's `demos/MarbleMadness/network/` client. They implement PA7
entry/flow control, escaped CRC-8 framing, transaction tags and retry encoding.
The game-specific integration lives in `pool_net.c` and `pool_net_avr.c`.
No server, account credentials, or Wi-Fi settings are embedded in the game.
