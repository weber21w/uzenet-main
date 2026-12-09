# First-time setup

Use a 2.4 GHz Wi-Fi access point supporting WPA2-PSK. This guide covers the
bundled ESP8266 firmware; ESP32-C3 has a separate build.

1. Copy only **UN_TOOL.UZE** to the SD card root and start it. Keep the filename.
2. If firmware is missing or stock AT firmware is detected, press **A / Install
   UzeNet firmware**. From Tools, the same action is **Install Uzenet FW**.
   Read the warning, then **A / install**. This erases Wi-Fi and certificates.
   **B / cancel** returns without installing.
3. Wait for **SUCCESS: UzeNet firmware detected after reboot**. A successful
   write without that runtime check is not a verified installation. Press **A**
   to continue into Wi-Fi setup. If custom firmware was already compatible,
   use **A / Set up WiFi** from the main screen instead.
4. Choose **A / Setup**, then **A / Scan**. Select the AP with arrows and **A**.
   Release the button; choose **X / Auto** at the BSSID prompt for normal use.
   The selected SSID appears during password entry. Use **A** to add a character,
   **B** to delete, **Select** to change case, and **Y / Done** to finish.
   A physical keyboard can type directly; **Enter** finishes.
5. At **Save WiFi and connect?**, press **A / connect**. Wait for the station
   IPv4 address and MAC. If already configured, **B / Keep** uses saved Wi-Fi.
6. Choose **A / Register**. The registration screen offers **B / GUEST (LIMITED
   ACCESS)**, **A / Phone / PC**, or **X / Account tools**. Select the appropriate
   account path. For guest setup, confirm the intended server, normally
   `uzenet.us`, and complete its enrollment flow. The server can refuse guests
   or rate-limit new registrations; its response is shown on the console.
7. Wait through credential installation and **Setup 5/5: Verify saved TLS link**.
   Only **SETUP COMPLETE - 5/5 verified / Saved TLS ready** confirms completion.
   You can now start UzeNet Radio.

The main screen offers Wi-Fi setup when no IP is available, registration/SSL
setup when Wi-Fi works but saved SSL is unverified, and diagnostics when AT
communication is unavailable. A verified saved link shows **Setup 5/5 verified**.
Use **B / Tools** for advanced actions; **MAIN SCREEN** is the first tool.

## Check flash capacity before migration

Use **B / Tools → ROM Info → A**, then read **Detected … flash**. The current
bundle contains a 2 MiB factory image, suitable for compatible 2/4 MiB modules.
For a 1 MiB module, stop and report that capacity. A smaller compatible image
must be supplied separately by the developer. No flash operation is authorized
by a failed or unknown flash-ID probe; installation rejects an image that does
not fit before erase/write.
