Headless TLS cold-start survey
==============================
This is a temporary ISP diagnostic, not a Radio replacement. It renders no
video/audio and uses a polled UART/timer with interrupts disabled. Normal Radio
code and its enabled audio/video interrupts are unchanged.

Build with the repository AVR toolchain on PATH:
  make -C client-programs/UzenetRadio/tools/tls-startup

TLSSTART.UZE is one padded UZE containing protocol.json via packrom dependency=.
No separate runtime SD file is required. Do not run it from an ordinary card:
use the supervised tools/run_tls_startup.py runner and the checked bench handoff.

The program resets ESP with open-drain PD3, leaves PA7/GPIO0 released, and keeps
SD/SPI RAM deselected. Six approximately500-ms reset pulses are followed by
20seconds of untouched saved-profile startup. Only then does it escape to AT
and query UNSSL, SYSRAM and UNDIAG. No credential, hostname, SSID, packet payload
or saved-profile contents are requested. UART markers are sent while ESP reset
is asserted. The terminal marker lets the host finish capture deliberately.

The supervisor checks original AVR/EEPROM/fuses, installs the temporary UZE,
records both UART wires at2MS/s, and restores the AVR in finally. Read the
shared ownership ledger and active marker before any device operation. Use a
fresh output directory, the current EEPROM snapshot, and an expected firmware
build ID. This tool changes the AVR temporarily; it is not an offline analyzer.

Query replies require complete numeric UNSSL and terminal OK, zero framing
errors in the reply window, and the expected UNDIAG build identity for every
cycle. A missing query cannot borrow a later boot's reply. Original-state
restoration is a separate mandatory result. SYSRAM queries remain on the wire;
UNSSLERR records preserve up to four failures across later success until reset.

tests/test_tls_startup_analysis.py supplies independently generated8N1 waveforms
for successful parsing, retained failures after success, and missing-query
rejection. It opens no devices. No waveform or polled-UART result establishes
video sync or analog audio timing.
