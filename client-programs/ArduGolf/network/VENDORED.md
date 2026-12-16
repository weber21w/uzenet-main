# Uzenet UART-v4 transport

`un_minimal.c`, `un_minimal.h`, `un_cancel.h`, `un_wire.c`, `un_wire.h` and
`un_diagnostics.h` are copied from the locally available
[weber21w/uzenet-main custom firmware](https://github.com/weber21w/uzenet-main/tree/main/custom-firmware).
They are retained unmodified. GPL-3.0-or-later is included as `COPYING`.

`ArduGolfNet.c` adapts the reliable OOB carrier approach used by that repository's
MiniGolf client. It uses the shared Uzebox kernel's UART=3 receive fault tracking
and mixer-level PA7 pause. The game owns match state, turn validation, settlement,
scorecards and persistence; the carrier owns framed UART requests and reliable
message delivery. `compat.h` is generated during the build.
