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
| Live status | Lose and regain Wi-Fi / server reachability while idle | Ages advance; no AT in tunnel; two missed raw replies degrade status; later proof recovers | Host regression passed; physical pending |
| Saved Wi-Fi reconnect | Reconnect from displayed target SSID | No password read/re-entry, no enrollment/PKI write; IP checked before SSL | Host regression passed; physical pending |
| ROM re-entry | Repeat read-only ROM probes after cold and warm resets | Boot-mode digit, GPIO0 sample and retry recorded; full flash unchanged | Dec 12: four reset/UART comparisons passed on 4 MiB; initial intermittent sync failure; post-flash case pending |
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

## Bench findings, December 11, 2026

On the connected physical 4 MiB module, a full original-image restore wrote
all planned data but its immediate verification failed at ROM synchronization.
After a power cycle, an independent read-only full-flash digest matched the
archived original. Original AVR EEPROM/bootloader and unchanged fuses were also
verified. This establishes recovery of that device, not a passing 1.7.x
UNTool migration or physical coverage for 1/2 MiB modules.

SD initialization returned zero command replies with the ISP target connected;
the recovery file became readable with that cable disconnected after power-off.
The electrical cause remains unproven. The bench now refuses SD actions through
a directly attached ISP by default; automatic SD matrices require separately
verified SPI isolation. Idle bench buttons perform a read-only ROM probe.

## Read-only reset comparison, December 12, 2026

The bench preserved and independently verified the existing AVR program,
bootloader, EEPROM and fuse readings before testing. One diagnostic attempt
reported ESP ROM boot mode 1 and GPIO0 low but did not synchronize, even after
its longer-reset retry. A subsequent idle-high UART trial succeeded. A controlled
four-run comparison then passed for both diagnostic and native production reset
paths, with the experimental UART change off and on. All five successful full
4 MiB digests matched the archived original; no ESP erase or flash-data commands
were issued. The exact pre-test AVR program/bootloader and EEPROM were restored
and verified, and fuses were unchanged afterward.

These results establish repeatable read-only access in that comparison, not a
proven cause or fix for the intermittent failure. They do not cover immediate
verification after an ESP firmware write, stock 1.7.x migration, or other flash
capacities. The UART experiment remains private to bench builds.
