UzeNet Tool v1.8 - build 2026120903 (2026-12-09)

Copy only UN_TOOL.UZE to the SD card root and retain the filename.
All firmware, browser page, helpers and required data are embedded.

Fixes: removes mandatory SYSSTORE/IPv6 checks after a successful WiFi join;
shows IPv4 and station MAC on the stock-firmware screen and after setup;
adds a shared three-character inset on every screen for Omega/SCART overscan; does not offer
registration on unsupported stock firmware. Existing LAN terminal remains.

UI_TEXT_SHIFT defaults to 3 extra character columns across the UI (build range 0-6).

First setup from stock ESP8266 firmware
1. Start this ROM. Open Tools -> ROM Info and note Detected ... flash.
   This release embeds a 2 MiB image suitable for compatible 2/4 MiB modules.
   If detected flash is 1M, stop and report it: this file has no 1 MiB image.
2. Select Install Uzenet FW (initial migration, not Update ESP app).
   Confirm installation. This replaces firmware and erases WiFi/certificates.
   Wait for SUCCESS: UzeNet firmware detected after reboot.
   If it fails, report the exact final message and detected flash size.
3. Choose WiFi setup -> Setup -> Scan. Highlight the 2.4 GHz WPA2-PSK AP
   press A / Select; on the next prompt choose X / Auto. Enter its case-sensitive password; Y or Enter finishes.
   Confirm Save WiFi and connect. Station mode, DHCP and auto-connect are set.
4. Check WiFi connected, the IPv4 address and MAC. On stock firmware, this
   status now appears too; lack of custom TLS firmware is a separate status.
5. For UzeNet Radio, choose Account / register, use an account or Guest
   (Limited Access) if offered, and complete certificate/saved SSL setup.
   Verify the saved TLS link before starting Radio.

LAN terminal: use its displayed local URL and approve the browser on the TV.
The included firmware already supports it after the initial factory install.
Software/host and AVR timing checks pass. Physical hardware validation pending.

Bytes: 8514048
SHA-256: f8463dd2000c1d2f1b31ac4ad4a4222e357f0059011c7ff6528acc2bd77bdda9

The optional source archive contains source, build inputs and verification.
LAN_TERMINAL=1 reproduces the enabled published tool. No source/data sidecars
are needed on the SD card. ESP32-C3 and 1 MiB LAN builds are not included.
