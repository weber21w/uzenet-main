# Historical v3 AVR fixtures

These retain the predecessor client used for the 1,570-byte/128-byte baseline.
They are not a supported UART interface or firmware compatibility path.
Current clients use `client/un_minimal.h` and `PROTOCOL_V4.md`.

The isolated old helper probes remain useful codec size comparisons in check.py;
they do not establish a working game client for the installed firmware. The
old serial tests and frozen v3 codec are retained for reproducing that baseline.
