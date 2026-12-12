# First-time setup

Use a 2.4 GHz Wi-Fi access point supporting WPA2-PSK. This guide covers the
bundled ESP8266 firmware; ESP32-C3 has a separate build.

1. Copy only **UN_TOOL.UZE** to the SD card root and start it. Keep the filename.
2. If firmware is missing or stock AT firmware is detected, press **A / Install
   UzeNet firmware**. From Tools, the same action is **Install Uzenet FW**.
   This installation is offline: no Wi-Fi, account or server is needed.
   The tool first reads the flash identity and validates the embedded image.
   At **Ready to install**, check the detected flash capacity, selected profile
   and image size. A 1 MiB chip selects the single-slot image and displays
   **ESP firmware OTA disabled on 1 MiB**. A 2/4 MiB chip selects the 2 MiB image.
   **A / Erase and install** erases Wi-Fi and certificates; **B / Cancel**
   returns the ESP to normal boot without erasing or writing flash. Invalid
   flash IDs, an image that does not fit or a CRC failure never offer this
   final erase confirmation.
3. Wait for **SUCCESS: UzeNet firmware detected after reboot**. A successful
   write without that runtime check is not a verified installation. Press **A**
   to continue into Wi-Fi setup. If custom firmware was already compatible,
   use **A / Set up WiFi** when no IP is shown. If Wi-Fi is already connected,
   use **Y / Register / replace credentials** to start first-time enrollment.
4. Choose **A / Scan**, or **X / Manual** for a hidden SSID. In the AP list,
   **X / Rescan** refreshes the results. Empty and failed scans also offer
   **A / Rescan**. Select the AP with arrows and **A**.
   Release the button; choose **X / Auto** at the BSSID prompt for normal use.
   The selected SSID appears during password entry. Use **A** to add a character,
   **B** to delete, **Select** to change case, and **Y / Done** to finish.
   A physical keyboard can type directly; **Enter** finishes. Canceling password
   entry returns to network selection. **B / Back** in the AP list returns to
   the Wi-Fi choices without leaving the tool.
5. At **Save WiFi and connect?**, press **A / connect**. Wait for the station
   IPv4 address and MAC. **B / Back** returns to password entry before any join
   command is sent. If already configured, **Y / Check saved WiFi** checks the
   existing configuration with **Y / Reconnect saved WiFi**; no password needs
   to be entered again. The tool shows the target SSID and whether it is
   joining, waiting for DHCP, or disconnected. **B / Tools** explicitly leaves
   Wi-Fi setup.
6. After Wi-Fi connects, **A / MAIN SCREEN** checks the existing saved SSL
   setup. For a new device, choose **Y / Register**. The registration screen offers **B / GUEST (LIMITED
   ACCESS)**, **A / Phone / PC**, or **X / Account tools**. Select the appropriate
   account path. For guest setup, confirm the intended server, normally
   `uzenet.us`, and complete its enrollment flow. The server can refuse guests
   or rate-limit new registrations; its response is shown on the console.
7. Wait through credential installation and **Setup 5/5: Verify saved TLS link**.
   Only **SETUP COMPLETE - 5/5 verified / Saved TLS ready** confirms completion.
   You can now start UzeNet Radio.

The main screen offers Wi-Fi setup when no IP is available, a saved-SSL retry when Wi-Fi works but SSL is unverified, and diagnostics
when AT communication is unavailable. **Y / Register / replace credentials**
is the separate enrollment action; retrying a saved link does not create a
new guest or overwrite credentials. If AT is unavailable, **Y** retries the
connection and **A** opens diagnostics. A verified saved link shows **Setup 5/5 verified**.
Use **B / Tools** for advanced actions; **MAIN SCREEN** is the first tool.

The main screen refreshes Wi-Fi/IP and saved SSL status every five idle seconds
while AT mode is available. Once the tunnel is active, it checks only the raw
server reply and leaves the IP address as the last AT snapshot. Separate Wi-Fi
and SSL check ages make that distinction visible. Two missed tunnel replies
mark the link unready; a later reply can restore readiness without a reset.
AT commands and idle NTP requests are paused while a tunnel owns the UART.

## Check flash capacity before migration

Use **B / Tools → ROM Info → A**, then read **Detected … flash**. The bundle
contains both factory images and selects one automatically. A 1 MiB module uses
one application slot without ESP firmware OTA. All UzeNet features,
including LAN terminal and BL6, are retained. Both flash sizes omit the unused
MQTT, mDNS, WPS and SmartConfig AT services; modern TLS and RF diagnostics remain.
UNTool's own ROM updater and ROM-loader firmware installation remain available.
The 2 MiB image supports 2/4 MiB flash and also provides ESP firmware OTA.
The LAN terminal service stays off until explicitly started on either size. 512 KiB is unsupported.
No flash operation is authorized by a failed or unknown flash-ID probe;
installation rejects an image that does not fit before erase/write.

For a fresh known baseline on a module already running compatible custom
firmware, use **B / Tools → Install Uzenet FW**. This also works offline, but
factory installation erases existing Wi-Fi and certificates. Normal startup
retains an already compatible configuration rather than reinstalling each boot.
