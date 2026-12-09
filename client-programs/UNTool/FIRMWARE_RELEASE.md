# ESP8266 firmware refresh - 2026-11-03

The ESP8266 SD ZIP and default/UNTool-SD now embed UzeNet UART v4 rebuilt
from the portable source matching all 27 files pinned by CUEX. CUEX files
are LF; comparison normalizes upstream CRLF to LF without changing CUEX.

This includes join-stream v2 unknown-length receiver opt-in and streamed
join-buffer state missing from the older UNTool firmware. The application is
874,496 bytes with 43,008 bytes free in its unchanged OTA application slot.
The pinned ESP-AT 2.3.0.0 and SDK revisions, partition tables and AT command
families remain in use. No firmware was flashed or deployed.

The previous ESP build/package is preserved under custom-firmware's
upstream/esp-at/build-before-untool-20261103 and build/untool-refresh-20261103.
The latter also contains the frozen source and package report used here.
The in-progress un_browser.h added during the task is excluded as requested.

The archive includes firmware-manifest.json and release-parity.json for
application/image hashes and the full source fingerprints. These hashes
identify this build; +UZFW:4,1 alone identifies protocol compatibility.

Validation: minimal/endpoint/services/drop-in suites including ASan/UBSan;
join v2 length discovery, host rejection, ring wrap and completion;
firmware diagnostics regressions; compact scores; CUEX adapter with and
without OpenSSL; SDK image/slot and installed-overlay validation; UNTool
packaging/recovery regression and AVR flash/SRAM guards. Final ROM and ZIP
embedded images are checked against the rebuilt application and source manifest.
Physical ESP8266 testing remains outstanding. The C3 package is unchanged.
