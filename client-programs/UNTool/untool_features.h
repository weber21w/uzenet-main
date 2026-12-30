#ifndef UNTOOL_FEATURES_H
#define UNTOOL_FEATURES_H
/* Optional SD serial-capture logger (disabled by default to free ~2.2-4.5 KiB
 * flash and ~550 B SRAM per overlay for :6060 App Debug & headroom). */
#ifndef UNTOOL_SERIAL_DUMP
#define UNTOOL_SERIAL_DUMP 0
#endif
#if UNTOOL_SERIAL_DUMP != 0 && UNTOOL_SERIAL_DUMP != 1
#error UNTOOL_SERIAL_DUMP must be 0 or 1
#endif
/* Opt-in :6060 App Debug bridge (reuses BL6's ESP8266 HTTP server outside BL6).
 * Enabled by default whenever UNTOOL_SERIAL_DUMP=0. */
#ifndef UNTOOL_LAN_DEBUG
#define UNTOOL_LAN_DEBUG (!UNTOOL_SERIAL_DUMP)
#endif
#if UNTOOL_LAN_DEBUG != 0 && UNTOOL_LAN_DEBUG != 1
#error UNTOOL_LAN_DEBUG must be 0 or 1
#endif
/* Rich cert-enrollment diagnostics (ESP SSL/WiFi/NTP/PKI snapshot on failure
 * screens + Pairing/Cert lines in UN_DIAG.TXT). Enabled when SERIAL_DUMP=0. */
#ifndef UNTOOL_CERT_DIAG
#define UNTOOL_CERT_DIAG (!UNTOOL_SERIAL_DUMP)
#endif
#if UNTOOL_CERT_DIAG != 0 && UNTOOL_CERT_DIAG != 1
#error UNTOOL_CERT_DIAG must be 0 or 1
#endif
#endif
