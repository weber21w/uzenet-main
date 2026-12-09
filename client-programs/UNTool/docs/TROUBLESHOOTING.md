# Troubleshooting

Check the main screen's firmware build, Wi-Fi address, saved SSL result and
failure reason separately. A ping proves IP connectivity, not certificate/TLS
readiness. Stock AT firmware can configure Wi-Fi but cannot provide the custom
saved UzeNet link required by Radio.

- **Firmware update did not take:** use **Install Uzenet FW** for migration from
  stock firmware. **Update ESP app** and network OTA are different operations.
  Report the detected flash capacity and exact final installation result.
- **E09 Wi-Fi failure:** note the failed command stage, Result, Join and RX.
  Result 1 means ERROR, 2 means timeout. Join 1 means timeout, 2 password,
  3 AP not found, 4 connection failed. Check the selected SSID, WPA2 password
  and 2.4 GHz availability before repeating enrollment.
- **Saved TLS link not ready:** keep the final reason visible. Credentials can
  remain installed after a failed verification; avoid repeatedly creating guests.
  Use **A / Retry saved SSL** on the main screen first. This repeats the
  connection proof without enrolling another guest or writing credentials.
  **Y / Register / replace credentials** is separate. Open **Tools → Startup
  diagnostics** or request Remote Help if the retry still fails.
- **AT mode unavailable:** the primary action opens diagnostics. Report the
  transport mode and recent trace, rather than assuming certificates were lost.
- **Screen cropped:** builds default to a three-character inset across the UI.
  Use **Tools → Display calibration**, Left/Right to preview, **A** to save
  or **B** to cancel. The saved inset survives power cycles and helper launches.
  `UI_TEXT_SHIFT=0..6` sets the build default; the usable width shrinks to fit.

The SPI RAM trace stores numeric stages/results and timestamps, firmware ID,
Wi-Fi failure details and changes between UNKNOWN, AT, TUNNEL and ROM modes.
It does not retain Wi-Fi passwords, command arguments, certificate keys or raw
UART text. Helper handoffs preserve the trace; removing power does not.
Remote Help can relay the trace during an approved support session. Its original
expiry remains in force across reconnects. **End Remote Help** clears consent.

SD diagnostic export is optional: it writes only an already allocated correctly
sized diagnostic file. It is never required for setup or ordinary ROM use.
See [device and diagnostic tools](../DEVICE_TOOLS.md) for further details.

Use **Repair saved SSL** when Wi-Fi and the existing certificate should work but
saved transport settings are wrong. Read and confirm the target server. It checks
DNS resolution with an IPv4 response and TCP connection evidence before saving
SSL settings. It never calls enrollment or writes certificate partitions. If DNS
or TCP is not verified, it stops at that stage; if SSL proof later fails, the
precise TLS/certificate cause may still require server logs. It does not promise
that a missing or expired certificate can be repaired without enrollment.

**Device summary** shows recorded tool/firmware build, IPv4, detected flash,
transport and last SSL result. Missing records say so. It does not treat the
configured/default flash capacity as a measured value. **X** opens Remote Help,
which relays the same safe trace records. The snapshot may be older than the
current network state; use MAIN SCREEN to refresh startup checks.
