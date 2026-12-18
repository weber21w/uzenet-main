UzeNet Tool v1.2 - build 2026121405

Adds SD Serial Dump on the main screen: Select / keyboard 5 enables or stops capture. Off on fresh starts; stays enabled between bundled tools. Automatically creates and clears a new numbered 8 MiB UNSnnnn.BIN file, recording binary TX/RX, baud changes, ESP resets, UART faults and helper gaps. Known capture losses and interrupted/full files are identified. Raw dumps can contain passwords/private keys. Includes a Python decoder in the source bundle. The single UN_TOOL.UZE retains all firmware profiles and installer diagnostics. Software checks passed; physical capture validation is pending.

Copy ONLY UN_TOOL.UZE to the SD card root and retain its filename.
Firmware, trust roots, helpers and required data are embedded.

First-time setup: see client-programs/UNTool/docs/FIRST_SETUP.md in source.tar.gz.
Factory installation erases WiFi and credentials.
Includes automatic 1 MiB and 2/4 MiB selection. ESP firmware OTA is disabled
on 1 MiB. Both sizes retain all UzeNet features, including LAN terminal and BL6;
MQTT, mDNS, WPS and SmartConfig AT services are omitted on both sizes.

Build selection:
network-ota-disabled
lan-terminal=1
ui-text-shift=3

Bytes: 8514048
SHA-256: 0143baae1d1534e42f7f9eac8b1a740e4c355ba9688452046d3f5c986e935906
Hardware validation is not implied by software checks.
