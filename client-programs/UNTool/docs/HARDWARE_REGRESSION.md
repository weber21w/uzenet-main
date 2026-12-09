# Hardware regression checklist

Record date, operator, UNTool build, ESP firmware ID, flash capacity, adapter,
Uzebox/Omega revision, TV/cable, bootloader, AP security and expected server.
Use only a disposable test device/account for erase, interrupted-write and
credential replacement cases. Preserve a known-good ROM and recovery access.
Each case needs an observed result; an unchecked box is not a pass.

| Case | Procedure | Required observation | Result / evidence |
|---|---|---|---|
| Cold boot | Remove power, start tool three times | Consistent firmware/IP/SSL state; no guest creation | Pending |
| Warm reset | Reset AVR with saved Wi-Fi/TLS | Saved settings reconnect; displayed state is verified | Pending |
| Radio handoff | Boot Radio, then tool, then Radio | Correct UART recovery and SSL readiness each time | Pending |
| Stock migration | Start stock AT firmware, Install FW | Detected flash/image fit before final erase approval | Pending |
| Cancel install | Cancel final validated-image prompt | Normal boot; original Wi-Fi/certificate intact; no erase | Pending |
| Small/unknown flash | Use 1 MiB without matching image or unknown ID | Refusal before erase; no false success | Pending |
| CRC failure | Corrupt a copy of embedded firmware | Refusal before erase or final confirmation | Pending |
| WPA2 IPv4 | Scan AP, choose Auto BSSID, enter password | SSID visible; connection/IP/MAC verified | Pending |
| Bad Wi-Fi password | Enter wrong password | Join error, not TLS/certificate diagnosis | Pending |
| DNS failure | Block DNS on test network | Repair stops at DNS evidence; no enrollment/PKI write | Pending |
| TCP failure | Block server port 34567 | DNS passes, TCP fails; TLS not claimed tested | Pending |
| SSL failure | Test expired/untrusted credential on test server | Honest stage/result; no guessed cipher/expiry cause | Pending |
| Saved SSL repair | Damage saved connection settings only | Existing certificate works after reset; no new guest | Pending |
| Missing certificate | Repair never-enrolled test device | Verification fails; never silently creates guest | Pending |
| Interrupted tool update | Cut network/power at download/staging/commit | Installed file preserved or journal recovery; no truncated ROM boot | Pending |
| Firmware interruption | Interrupt erase/write on disposable adapter | No false completion; ROM recovery remains available | Pending |
| Overscan | Adjust 0, 3, 6; save and cold boot | Edges/cursor/password/QR/console fit; preference retained | Pending |
| Calibration cancel | Preview, then B; inject EEPROM save failure | Prior setting retained; failure shown | Pending |
| Summary | Open while TLS works | Recorded snapshot shown; no AT commands injected | Pending |
| Remote Help | Consent, view summary trace, reset, End | Same expiry; safe numeric facts; End clears consent | Pending |
| SD packaging | Fresh SD with only UN_TOOL.UZE | Installer, Wi-Fi, diagnostics and helpers all launch | Pending |

Attach screenshots, trace and server evidence as appropriate. Distinguish
software/host/emulator passes from these physical results. Never label a build
hardware-verified based solely on CI. Repair changes saved transport settings,
not Wi-Fi credentials or certificate partitions; verify these independently.
