## Radio live baud support - 2026-11-03

Automatic AT detection and terminal baud selection now include 223460, matching
Radio's temporary UART_CUR setting. The existing escape-before-probe sequence
also runs at that rate; 9600 remains the persistent setup/handoff default and
ROM flashing stays at 115200. No interrupt masks or UART service paths change.
460800 and 921600 remain excluded.

At 28,636,363 Hz, U2X with UBRR=15 gives approximately 223,721.6 baud (0.117%
above the requested 223460), or 1280 CPU cycles per 8N1 byte. Two received bytes
cover the 1820-cycle scanline plus the checked foreground mask of at most 18
cycles. This is the existing two-slot service's timing budget, not a physical
throughput measurement under every possible foreground/duplex workload.

Host tests check detection at 223460 with the required escape/guards, terminal
rate cycling, rejection of 460800 detection and the actual AVR register divisor.
The full host suite and both linked HSYNC/flash/SRAM checks pass. Physical ESP
validation at the new terminal/probe rate remains pending.

## Known-state Home reset - 2026-11-03

Fresh main-ROM startup and explicit Home now perform the existing open-drain
normal hardware-reset sequence before firmware/baud checks. GPIO0 stays released;
reset is held low for two frames and released for the 120-frame boot window.
This recovers temporary title baud/custom-mode state before opening at 9600.
Bundled helper returns still bypass startup, preserving their handoff. The
read-only SSL verification subsequently soft-reboots to test saved reconnect.
The reset regression verifies pin levels/order, untouched GPIO bits and no AT
probe as part of the reset-only helper. AVR HSYNC/size/SRAM checks pass. The final
AVR build passes `tests/test_home_emulator.py`: both the B shortcut and selectable
Home rerun startup, menu scrolling keeps Home visible, and returning to Tools
works. Screenshots and result are in `build/home-reset-validation-20261103`.
The extended helper/CRC/return emulator regression also passes in
`build/home-handoff-validation-20261103`.

A successful ESP reset should restore saved UART_DEF=9600. Temporary UART_CUR
alone does not explain a failure after a successful reset. Physical diagnostics
are still needed to distinguish absent AT communication from a real firmware
identity mismatch or an incorrectly saved UART default.

## Home navigation and raw-link status handoff - 2026-11-03

Tools now includes a selectable `Home` item and a B/Home shortcut, both rerunning
the initial firmware/connection screen without discarding the draft. The tools
list scrolls to keep the final items inside the 24-row display.

The Home SSL check previously escaped to AT for CIPSTATUS and stayed there even
when displaying Active. It now resumes passthrough and proves raw ping/pong again
before reporting success. Home suppresses background AT clock requests while
that tunnel is active. Choosing Tools or Setup explicitly escapes back to AT;
a ROM boot directly from Home therefore inherits raw passthrough. Baud probing
now escapes at every candidate rate, so returning from a title at a temporary
higher UART rate can recover command mode before checking firmware.

The actual UART/parser regression checks that successful status leaves raw data
mode and a following title can receive pong without a reset or AT command. Failed
resume/prompt checks cannot report Active and restore AT where possible. The full
host suite and both linked HSYNC/flash/SRAM checks pass. The current Radio source also hardware-resets the ESP before its first connection,
so leftover AT mode cannot alone explain failure after that reset. Physical Radio
handoff remains to be verified; the reported network-state changes are not established
as solely this issue.

## Startup SSL autoconnect status - 2026-11-03

Directly below `Firmware compatible`, startup now displays
`SSL Auto-connect Checking...`, then `SSL Auto-connect Active` or
`SSL Auto-connect Not Active - Run setup`. The existing server status and setup
choices remain. Active requires a successful ESP reboot, an unsolicited saved
raw connection answering Room ping/pong, and an SSL connection-zero report from
`AT+CIPSTATUS`. The check never opens a socket or configures a saved link.
It restores AT mode for UNTool's existing idle/menu operations. Failure to restore
AT preserves the existing unavailable status. The UART is reopened at the saved
9600 default after reset.

ESP-AT 2.3 documents SAVETRANSLINK as set-only and taking effect after reboot:
https://docs.espressif.com/projects/esp-at/en/release-v2.3.0.0_esp8266/AT_Command_Set/TCP-IP_AT_Commands.html#cmd-savet

`tests/saved_link_test.c` exercises the actual UART command parser and requires
both automatic raw reconnect and SSL status. Disabled autoconnect, TCP transport,
missing pong and failed AT restoration cannot produce Active. The full host suite
and linked main/helper HSYNC, size and SRAM checks pass. Physical validation of
the new startup status remains pending.

## Saved SSL handoff after enrollment - 2026-11-03

Certificate verification identifies `UNTOOL00` on the saved Room socket. That
moves Room out of initial ROM login; a subsequent Radio boot sends its own
ROM identity and expects a fresh RSVP, while link ping alone still succeeds on
the old selected socket. Previously enrollment left this verification session
open after success.

After the certificate proof, UNTool now escapes passthrough, reboots using the
persisted ESP settings, reopens UART at 9600 and verifies only raw link ping/pong.
The newly connected TLS socket remains in initial login for the next ROM.
Failures to escape, reboot or reconnect prevent setup success. This addresses
the direct setup-to-title handoff; it does not prove the reported hardware error
has this cause or establish success after a physical power cycle.

`tests/uzenet_assoc_host_test.c` verifies the original certificate proof followed
by a second reset and ping-only handoff, plus post-proof reset/reconnect failures.
The full host suite, AVR size/SRAM guards and both linked HSYNC checks pass.
The full SD bundle is rebuilt; the card was not mounted for copying.

## Live guest enrollment check and visible rejection - 2026-11-03

A TLS connection to `uzenet.us:34568`, verified with the bundled trust roots
and hostname, sent one `UZPAIR2 GUEST` request. The server returned status 1
and `TOO MANY GUEST REGISTRATIONS.`. This proves guest starts are enabled:
the disabled path would return status 4 and `GUEST REGISTRATION DISABLED`.
No certificate was requested or downloaded. The source rate limit is three
guest starts per source IP per day. This result does not establish a successful
new certificate issuance, deployed radio permissions, or permanent log retention.

The enrollment UI now shows the server's error explanation instead of discarding
it behind a generic invitation/unavailable error. It displays bounded chunks of
the complete error text, including disabled-guest and quota reasons, and does
not display credential/bootstrap payloads as errors. Enrollment metadata starts
zeroed. Download regressions cover both exact rejection messages in main/helper
configurations; the full host suite passes. Default AVR build and both HSYNC
checks pass. The menu label is `GUEST (LIMITED ACCESS)`.

## WiFi scan redraw fix - 2026-11-03

The SPI-backed AP selector previously cleared and repainted every list row on
every iteration, including idle frames. It now draws only when the page changes,
replaces one row per video frame without clearing the page first, and updates
only the old/new selection markers for movement within a page. Status and footer
text are updated only when their state changes; cancelling BSSID confirmation
restores the selection footer.

`tests/wifi_scan_capture_test.c` verifies unchanged VRAM and no additional SPI
record reads while idle, unchanged AP text when moving the cursor, and one AP
row write per frame while drawing both the initial and a changed page.
`bash tests/run_host_tests.sh` passes. The default AVR build passes flash/SRAM,
SPI timing and HSYNC checks for main/helper ROMs. The full SD bundle is rebuilt
at `default/UNTool-SD/UN_TOOL.UZE`. Physical display verification is pending;
the SD card was not mounted when this build completed.

# Staggered QWERTY keyboard validation - 2026-11-03

Main text fields and the bundled console now share physical US QWERTY geometry:
13 number keys, 13 QWERTY keys, 11 home-row keys, 10 bottom letter keys and a
spacebar. The four-character key spacing permits the standard quarter-key row
stagger: Q, A and Z start at columns 9, 10 and 12, respectively. Z remains the
leftmost bottom-row letter. Up/Down choose the nearest key center in the next
row and clamp to actual keys; zero-filled row padding cannot be selected.

Shift provides the corresponding uppercase letters and shifted punctuation.
Invitation entry shares the geometry with letters in Caps mode and unshifted
digits, retaining the existing code-character validation. All 95 printable
ASCII characters remain accessible in ordinary fields and the console.

Passed: full host suite; exact main/console render positions, shorter-row
navigation, spacebar navigation, shifted characters and all printable ASCII.
Actual AVR emulator evidence is in `build/qwerty-validation-20261103/`:
`main-qwerty.png`, `console-qwerty.png`, `console-shift-qwerty.png` and
`invite-qwerty.png`. The emulator enters z/Z through D-pad navigation in both
ROMs, verifies deferred UART transmission, and measures exact 1820/910-cycle
console sync intervals. `RESULT.txt` records the completed run.

Packaging guards pass for both images. Main flash: 52,594/61,440 bytes; helper:
60,708/61,440 bytes. This layout change does not alter HSYNC or UART service.

# UART line editor and baud detection validation - 2026-11-03

The terminal now keeps a visible 76-character draft for both controller and
physical keyboards. A adds, X inserts a space, R deletes and Y/Enter submits the
line followed by CRLF. Submitted lines are recorded locally with a `> ` prefix,
so RX echo is not required to see typing or sent text. Start preserves the draft
while changing the keyboard viewport. Other physical control bytes remain raw.

Entry automatically probes supported AT rates after guarded passthrough escape
at each rate. B skips detection; failed detection restores the previous supported
local baud. Both terminal and common AT sweep exclude rates above 115200.
460800 exceeds the two-RX-bytes-per-scanline service capacity. No persistent
ESP baud or Wi-Fi configuration command is sent by console detection.

Checks passed:

- Full host suite; console editor also passed ASan/UBSan checks for deferred TX,
  local visibility, deletion, held-button edges, line limit, baud cycling and
  failed/skipped detection.
- Console baud fixture verifies `+++` and guard waits before AT at every rate,
  successful 9600 detection, unsupported-rate rejection and cancellation.
- Actual AVR emulator: `build/console-editor-validation-20261103/RESULT.txt`.
  A creates visible `12` with zero UART TX events; R edits locally; Y emits
  exactly bytes 49, 50, 13, 10. Local TX transcript and return-to-menu work.
  `draft-12.png`, `sent-12.png` and `uart-tx.json` retain the evidence.
- Console sync trace retains exact 1820/910-cycle intervals while drawing its
  keyboard. Packaging guards pass for both ELFs, including generated CLI gates.
- Main: 52,082/61,440 flash bytes. Helper: 60,376/61,440 flash bytes,
  3,011 static SRAM bytes, 1,085 bytes of linked stack/runtime headroom.

Physical adapter/ESP and television validation remains separate from these
host and AVR-emulator checks.

# HSYNC and saved-link feedback validation - 2026-11-03

The ESP8266 build now budgets the null mixer at 208 cycles, including a
66-cycle UART service on every branch. Its equalization and HSYNC low pulses
measure 68 and 136 CPU cycles. A local assembly wrapper preserves the kernel's
four-cycle video-mode CALL against linker relaxation, which previously shortened
the first rendered scanline by one cycle.

Foreground display/callback transactions observe a changed HSYNC counter,
require the normal HSYNC phase and TCNT1=256..511, then mask for 10-18 cycles.
Counter reads and keyboard consumption no longer require atomic blocks.
The assembler gate also covers GCC/LTO stack-pointer critical sections;
local GCC frame helpers retain their offset-entry ABI. The final ELF guard
rejects unguarded runtime CLI instructions, changed UART paths and video CALL
relaxation. Startup with interrupts already off, the unreachable C exit path,
and the resident bootloader's own initialization are distinguished from this
foreground audit. The application bootloader handoff itself uses the HSYNC gate.
No shared kernel sources were modified.

Registration (phone/PC, guest, account and invite) now runs in the bundled helper,
preserving settings through the existing SPI RAM handoff. This provides space
for the timing guards without changing the fixed SD bundle offsets. The selected
server still comes from the persisted preferred-server configuration.

Saved-link verification now shows a spinner and elapsed seconds during command
and retry waits. A missing raw pong and a missing certificate Room response have
different results. The old "Saved TLS link not ready" message covered both, so
that message alone cannot establish the cause of the reported hardware failure.
No live-device TLS connection or server-side diagnosis was performed.

Evidence under `build/hsync-validation-20261103/`:

- `waveform/SYNC-RESULT.json`: production menu and progress each have 1,011
  measured 1,820-cycle line intervals and 72 910-cycle half-line intervals;
  pulse widths are 136, 68 and 774 cycles, with no skew or outliers.
- `roundtrip/`: production screenshots and CRC/terminal/registration-helper
  regression results. These exercise the resident bootloader and actual AVR
  code, with no live ESP/server connection.
- Full `tests/run_host_tests.sh`: passed, including spinner movement, verification
  wait callbacks, distinct missing-pong/Room-proof failures and new handoff actions.
- `tools/verify_video_timing.py` checks both main and helper ELFs at packaging.

Build command uses the installed AVR GCC 7.3 toolchain:
`make -C default CC=/home/datastream/.local/share/joust-dev/avr/bin/avr-gcc`.
Main flash is 52,082/61,440 bytes; helper flash is 58,666/61,440 bytes.
Physical TV timing and complete ESP enrollment still require hardware testing.

# EspSetup custom firmware and browser pairing validation — 2026-10-20

Current AVR build: **58,870 bytes** of flash (61,440-byte application limit),
**2,696 bytes** static SRAM, leaving **1,400 bytes** before runtime stack use.
The program/ELF bytes match and packrom's truncation guard passes.

Passed checks:

- Full host suite: ROM SLIP framing, firmware rejection, sanitized enrollment
  parsing, UART request lengths, trust-root and credential writes, saved TLS setup.
- Real local TLS pairing: browser signup, authenticated approval API with CSRF
  and explicit confirmation, secret-bound polling, expiry, denial, rate limits,
  no duplicate approval and repeat delivery of the same staged credential.
- Real server responses passed through production EspSetup C pairing and
  certificate parsers; production QR rendering checked for its quiet zone.
- QR decoded to the correct page/code from an actual CUzeboxEX Mode 80 screenshot.
  This visual test injects the production renderer's VRAM output while the game
  waits for input; it does not claim the complete AVR network flow ran.
- Actual single-file SD installer validated by production C firmware/CA code,
  including fallback without UZCA.BIN, SD offset streaming and bad metadata rejection.
- Existing server signup, permissions, Identity, revocation, administrator invites,
  and invitation-to-certificate activation regressions passed. The invitation
  regression used the repository's test SQLite header and installed runtime library
  because this WSL environment lacks the SQLite development package.
- Pair-page JavaScript syntax and core-install shell syntax passed.

Evidence:

- `../../build/browser-pairing-20261020-133451/RESULT.txt`
- `../../build/browser-pairing-20261020-133451/qr-emulator.png`
- `../../build/espsetup-provisioning-20261020-133742/RESULT.txt`
- Local-only single-file installer:
  `../../build/espsetup-provisioning-20261020-133742/SD-LOCAL-TEST/ESPSETUP.UZE`
- Installer SHA-256:
  `5a538e655b518db4791e49854c02cd3d50f451ab3790cbfab6f9a6af6bd1afb7`

The embedded roots in this test installer belong to the isolated local TLS
fixture, not the production server. Build a production release with that server's
trusted UZCA.BIN. The custom application remains SHA-256
`0aac7fc73bcafdea8e578f454ce59dafc6e16d7bed03fd8b9c3b59ac1f078c05`.

No server deployment or physical ESP flashing was performed. Host UART/flash/SPI
operations are mocked where noted. Full AVR GUI provisioning through the emulator
remains unavailable because it does not implement the entire ESP ROM loader/PKI
lifecycle. Hardware flash, boot, Wi-Fi and final Room verification remain required.
## Guest Room proof follow-up, 2026-11-03

Live Room logs confirmed guest 272 authenticated at 09:41:29 UTC despite
UNTool reporting certificate proof failure. Later attempts from the same
hardware IP included TLS handshake failures and another TLS connection at
09:44:13 UTC. This does not establish the cause of reconnect failures.
The verification error path does not erase PKI partitions or saved settings.

The proof reader now waits up to 300 frames for the complete ten-byte mode-zero
RSVP, tolerates fragmented delivery and preceding idle bytes, and rejects a
marker-only reply. The failure screen explains that credentials remain installed.
The full host suite and AVR build pass, including delayed/fragmented proof tests,
flash/SRAM limits and HSYNC timing checks. Both full SD bundles were rebuilt;
the SD reader currently reports zero capacity, so no card copy was performed.
Hardware reconnect remains unresolved; a longer proof deadline alone is not a
verified fix for Radio's SSL-link error.

## Preserving application update candidate, 2026-11-03

Built `build/tls-memory-update/UN_TOOL.UZE` and `UZTLS2.UPD`. The new main-ROM
tool validates package/header CRCs and size, exact device partition-table CRC,
and SDK-compatible OTA selector CRCs before any nonzero erase. It updates the
selected application slot, retains the selector, and requires the expected
diagnostic build ID (`431eb04d`) after reboot. Public SPI reads are restricted
to the partition table and OTA selectors; PKI/NVS are never read by this path.

The full host suite passes, including both layout fixtures, active OTA slots,
unchanged protected-region canaries, corrupt/truncated packages, mismatched
layout, read/erase/write failures, and wrong/missing post-boot build replies.
The actual 2 MiB candidate package passes the updater host model. AVR main is
56,872 bytes with 1,278 bytes of linked SRAM headroom. Helper remains 60,764
bytes. HSYNC/UART timing and gated interrupt-mask checks pass. Emulator entry,
confirmation cancellation and Home menu checks pass in
`build/app-update-menu-validation-20261103`.

The physical SPI read/write mechanism is not yet verified on the user's module.
The TLS memory change is not a confirmed fix. The 1 MiB build exceeds its slot;
no `UZTLS1.UPD` was produced. The card was absent, so nothing was copied or
flashed during this step. Hardware flash-capacity confirmation is pending.



## Certificate-free tool update bootstrap, 2026-11-03

The updater now authenticates only the server using bundled enrollment roots,
with temporary `CIPSSLCCONF=2,0,0` and enrollment TLS port 34568 (34569 rotation
fallback). It sends `UZTOOL1 UNTOOL00` instead of a Room identity/login. No
client certificate, account, guest registration or Room permission is required.
Existing staging, normalized CRC and recovery journal logic is retained.

- ASan/UBSan updater host test passed, including CA failure, rejected public
  handshake, TLS rotation fallback, torn writes and recovery.
- Public endpoint regression passed over verified TLS with no client cert,
  disabled guest signup and exhausted enrollment limits. It checks official
  tool allowlisting, bounded ranges/rate, byte contents, withdrawal, corrupted
  files, symlinks and unchanged account/certificate/invite/rate-limit rows.
- The exact minimal patch of the live enrollment variant passed that regression.
- Existing invitation and guest-enrollment regression tests passed.
- AVR build, SRAM and fresh-HSYNC interrupt/timing gates passed. Main program
  is 57,984 bytes; helper is 61,350/61,440 bytes (90 bytes remaining). Static
  SRAM headroom remains 1,280 main / 1,085 helper bytes.
- Live uzenet.us:34568 test negotiated verified TLS 1.2 without loading any
  client key/certificate, matched catalog CRC and start/end download windows
  against the local release, and rejected a different ROM ID.

Published UNTOOL00 build 2026110301, version 1.0, 8,514,048 bytes. SHA-256:
`42699a14146f932047c2d2eb274576f0df181f75b7886c2a2af44ebac74d0894`.
The server validates the complete published file SHA before serving. The live
test sampled two ranges, not a complete hardware download/install.

Only the enrollment listener was restarted. Its original script is retained at
`/var/backups/uzenet/enroll-before-public-tool-update-20261103.py`; Room services
and existing guest registrations/certificates were preserved. Local enrollment
source has other unreleased changes, so the deployed script was generated from
the previously running version with only the public-update extension.

SD card was absent after building; updated local distribution and
`build/tls-memory-update/UN_TOOL.UZE` are ready for the one-time PC replacement
needed to reach the new bootstrap path from older tools. Physical ESP8266
download/install remains to be tested.


## Main-screen version manifest and update shortcut, 2026-11-03

UzeNet Tool v1.1 embeds UNTOOL00 build 2026110302 using UZROMID1. After a WiFi
address is present, startup queries the published official tool manifest over
server-authenticated TLS with no client certificate or registration. It compares
only a complete, correctly tagged 28-byte manifest for its target and fixed
bundle size. Only a strictly newer build enables `(X)[3] NEW UPDATE AVAILABLE`.
Equal/older builds display Current; failed/offline checks display Unavailable
and preserve ordinary setup actions. No download starts automatically.
The ESP is hardware-reset and command mode reacquired before the saved SSL
check, so the temporary metadata connection cannot be reported as saved SSL.

Validation:

- Full host suite passed, including ASan/UBSan. New parser tests cover newer,
  equal, older, zero, wrong target/size, fragmented/truncated replies, missing
  trust roots, failed writes, failed TLS, rotation fallback and absent prompts.
- A host harness executes the production setup_start function verbatim. It
  checks X gating, offline/current behavior, normal exit, and reset/command-mode
  ordering before SSL autoconnect and updater handoff.
- Both ESP target IDs pass the manifest client host test. Physical C3 support
  remains unverified; only the ESP8266 bundle was built/published here.
- Public TLS regression and the exact minimal live enrollment variant passed,
  including certificate-free manifest requests and unpublished/other-ROM denial.
- AVR build and UART/video/fresh-HSYNC interrupt gates passed. Main 61,110 /
  61,440 bytes, helper 61,350 / 61,440 bytes; static SRAM headroom 1,247 / 1,085.
- Native emulator Home/Tools/scrolling/app-update-confirm navigation passed with
  the v1.1 bundle. Its offline ESP model does not exercise the live TLS check.
- Live uzenet.us:34568 verified TLS 1.2 without any client certificate. Both the
  manifest and public updater catalog match build 2026110302, file size and CRC.
  Enrollment/Room/Identity/ROMs services remain active.

Published 8,514,048-byte UN_TOOL.UZE SHA-256:
`2c7ef0e26f53bc1872656dc2500c368fd6ada3318b2faea438bf495e46cbc465`.
The preceding v1.0 publication remains retained in official release history.
Deployment preserves the live enrollment variant and backs it up at
`/var/backups/uzenet/enroll-before-version-check-20261103.py`.
Local release distribution and TLS-candidate bundle were refreshed. SD card
was absent; the new startup behavior still needs physical ESP8266 validation.


## Confirmed ESP transport mode indicator, 2026-11-03

Build 2026110303 (v1.1) adds ESP:AT / ESP:TUNNEL / ESP:ROM / ESP:UNKNOWN to
the bottom bar, separate from the tool counter and controls. Single-line
progress screens reserve columns 70 onward for it and clear that copy when
returning to the full display. Stage counts and workspace bytes remain isolated.
The optional foreground UI hook adds no UART probes and no interrupt masks.

AT is confirmed by command replies, passthrough by a CIPSEND prompt/raw pong,
and ROM by successful sync plus matching chip identity. Hardware reset, UART
reopen and unverified manual traffic invalidate prior state. The terminal
accepts replies only for commands issued from known AT mode, distinguishes
AT+CIPSEND from length-limited sends, and leaves reset/restore/baud commands
Unknown. A new ROM starts Unknown rather than inheriting stale certainty.
This is the last observed mode, not a continuous monitor of external resets
or proof of account authorization/SSL readiness.

The helper is near its application size limit. Diagnostic wording was shortened
without dropping error causes, and the terminal submit function uses alignment
padding before the existing Mode 80 video tables. Final AVR main/helper sizes
are 61,110 / 61,416 bytes, within 61,440; static SRAM headroom 1,246 / 1,075.

Validation:

- Full host suite passed with ASan/UBSan, including new terminal-mode and mode
  display tests; UART reopen, baud detection, ROM identity and raw link tests
  explicitly check the mode notifications.
- Final progress cleanup/label edits passed focused mode/footer and progress
  tests again. Fresh-HSYNC CLI, UART 66-cycle, mixer 208-cycle and 68/136-cycle
  sync gates passed for both final ROMs.
- The extended native console run verified CRC, terminal/keyboard footer and
  registration helper/return, then exited with signal 15 before its final
  startup checks. It is not recorded as a full pass.
- A focused final-bundle native smoke test passed tools -> terminal -> keyboard
  -> tools, checking actual footer VRAM and restored program bytes. Terminal
  displayed ESP:AT; the returned ROM correctly displayed ESP:UNKNOWN. Screens
  and RESULT.txt are in build/mode-status-smoke-20261103. Physical ESP8266
  state transitions still require hardware validation.
- Published UNTOOL00 build 2026110303 and verified its live manifest over TLS
  1.2 without a client certificate; build, file size and CRC match the local
  bundle. No service restart was needed. Earlier releases remain retained.

UN_TOOL.UZE SHA-256:
`99937dbef1a4dc90e5806f2b3ce8752c142b23528e07f2fd567c223eaf38f69c`.
Local distribution and TLS-candidate bundle refreshed. SD remains absent.

2026-11-03 firmware ID display (v1.1 build 2026110304):
- Main status reads page-zero AT+UNDIAG while command mode is confirmed, before
  the public update check or saved TLS probe. Shows the running firmware build
  in hexadecimal, or unavailable; does not reset or replace certificates.
- Reused the updater diagnostic reader; requires a valid eight-digit build,
  the full 58-character page-zero record, and a terminating OK. Tests cover
  matching/mismatched IDs, malformed hex, missing OK and ERROR replies.
- Main startup screen tests cover the visible build and unavailable fallback.
- Full host suite passed; updated app-update and startup tests also passed.
- AVR flash main 61110/61440, helper 61416/61440. SRAM headroom 1246/1075.
  UART, video timing and fresh-HSYNC interrupt gates passed unchanged.
- Shortened tool descriptions to fit the additional diagnostic code in flash.

2026-11-03 update failure diagnostics (build 2026110305):
- Automatic manifest TLS timeout increased from 5 to 30 seconds per endpoint.
- Updater reports its last stage after failure; installed-file protection unchanged.
- Public download deadline increased from 30 minutes to two hours; 45-second
  socket idle timeout, request/range/rate/session limits retained. TCP_NODELAY
  avoids delayed-ACK stalls between small paced frames.
- Server records completed windows and final bytes, offset, duration and error
  class without recording payloads or credentials. Root cause of the reported
  hardware failure remains unconfirmed; the previous session lacked end logs.
- Public verified-TLS tests including audit events, updater ASan/UBSan failure
  and recovery tests, version check and startup tests passed. Video/UART/CLI
  gates passed. Flash main 61110, helper 61438; SRAM headroom 1246/1051.

2026-11-03 SPI UART scrollback (build 2026110306):
- 768 x 76 characters in bank 0 (58,368 bytes); bank 1 return marker untouched.
- Tests cover ring overwrite, anchored incoming output during history view,
  paging/clamping, live return, keyboard resize, wrapping, RAM failure and bounds.
- Physical paging keys are consumed locally, never transmitted as UART bytes.
- Added terminal ROM and fixed slot with header/CRC/range/padding validation;
  existing shared helper redirects terminal actions for older main ROM callers.
- Host suite passed. Updated package corruption, terminal input and handoff
  tests passed separately after extending their coverage.
- Main flash 61110, shared helper 58834, terminal 34064 bytes. SRAM headroom
  1246, 1085, 1418 respectively. UART/video/fresh-HSYNC CLI checks passed.
- Final native AVR smoke passed: main -> dedicated terminal -> virtual keyboard
  -> main, with actual mode-footer VRAM assertions and restored main flash bytes.
  Evidence: build/scrollback-final-smoke-20261103/RESULT.txt and screenshots.
- Build 2026110306 published as SHA256
  380f568ca4846b7e0c9671f32d796af778367949dbc64331eb5c643f82bf0491.

2026-11-03 updater timeout and result diagnostics (build 2026110307):
- Confirmed GetVsyncCounter reads low/high bytes separately on AVR. Updater
  timing now samples until two readings agree, preserving HSYNC interrupts.
- Regression demonstrates a torn future start causing unsigned immediate
  timeout, then verifies the consistent sample. Counter wrap behavior retained.
- Added complete UpdateRun foreground tests through confirmation, reconnect,
  staging, journal, installation and success handoff. Corrupted transfer tests
  exercise the result screen and preserve the installed image.
- Download result records UART/framing/window, SD staging and CRC failure causes
  plus received and written byte totals. SD-write fault verifies stored count.
- Focused full-flow ASan/UBSan test passed, including the actual release bundle.
  Build and UART/video/fresh-HSYNC CLI gates passed; helper 59346 bytes, SRAM
  headroom 1075. Main/terminal unchanged except build marker.
- Hardware root cause remains unconfirmed. Server sent 3506176/4256768 bytes
  on the reported build-306 attempt, then hit its idle timeout. Earlier build-305
  card inspection proved installation complete despite the reported failure.

2026-11-03 startup network readiness and IP display (build 2026110308):
- Bounded WiFi readiness polling, with no extra reset and B exit, replaces the
  one-shot query that could report disconnected while DHCP was in progress.
- Main screen displays the validated station IPv4 address. Tests cover delayed
  readiness, no IP, malformed addresses, max-width IPv4 and stale-value clearing.
- Saved-link proof uses the caller's completed hardware reset, without escaping
  and software-resetting again. Immediate first ping verified; delayed boot
  connection, missing/incorrect SSL, prompt errors and AT restore remain covered.
- Enrollment retains its existing initial cold software-reset wait. No keys,
  certificates or saved WiFi settings are changed by these startup fixes.
- Full host suite passed. Flash main 61110, shared helper 59848, terminal 34064;
  SRAM headroom 1230/1059/1418. Video/UART/fresh-HSYNC CLI gates passed.
- Hardware TLS reliability remains to be measured; these fixes remove startup
  races and redundant restarts rather than establish the TLS failure cause.
- Startup cancellation and 20-poll bound passed the final focused test.
- Immutable final-bundle native smoke passed main -> terminal -> keyboard ->
  main, with actual footer VRAM and restored main-flash checks. Evidence:
  build/ip-startup-verified-smoke-20261103/RESULT.txt and screenshots.

2026-11-03 dual-stack client (build 2026110309):
- Separate IPv4/IPv6 address fields, strict global/ULA IPv6 readiness, compressed
  and full-address vectors, malformed/unspecified/loopback/link-local/multicast
  exclusions, maximum-width replies, dual-stack and IPv6-only status tests.
- Shared TLS opener verifies hostname inputs, preserves caller authentication
  settings, tries IPv4 then IPv6 only when available, closes failed sockets,
  records the successful family, and uses bounded per-attempt timeouts.
- Enrollment/update checks/downloads share this opener. Saved setup persists
  SSLv6 with IPv6 enabled if enrollment succeeded using IPv6. Existing IPv4
  setup behavior and CA/CN/SNI/mutual-TLS authentication remain unchanged.
- Native saved-link tests accept SSLv6 CIPSTATUS (including a long IPv6 remote
  address) while still rejecting TCP, missing pong and bad AT restoration.
- Complete host suite and additional parser/TLS family ASan/UBSan tests passed.
- Real verified local TLS public-update tests passed on IPv4 and IPv6 loopback,
  with no client certificate, preserving protocol and signup isolation.
- Main/terminal native launch/keyboard/return smoke passed. New WiFi helper
  handoff preserves the saved configuration; package geometry/corruption and
  EEPROM/SPI handoff tests include it.
- Flash main 56574, shared 60670, terminal 34064, WiFi 41490. SRAM headroom
  1216/1017/1418/1369 respectively. UART/video/fresh-HSYNC CLI gates passed.
- No public server IPv6 infrastructure changed. ESP hardware IPv6 handshake
  remains unverified; production uzenet.us is currently IPv4 only.
- Final new WiFi helper smoke passed with a main-flash restoration check:
  build/dual-stack-final-wifi-smoke-20261103/RESULT.txt. Final main/terminal/WiFi
  bytes match the native-tested image; the last change only affects shared-helper
  saved-family repair selection, covered by its host regression.
- Build 309 published and copied to UZEBOX with SHA256 verification:
  d3a4e6bfdeb611d228fd3368f38997f7ccd9fb6a2c48b58f005aea10d322f61a.
  Live certificate-verified public manifest matched build 2026110309.

2026-11-03 IPv6 preference (build 2026110310):
- Shared enrollment/update TLS opener now attempts available IPv6 before IPv4.
  Single TLS socket means sequential fallback, retaining the caller's timeout;
  this does not implement concurrent Happy Eyeballs or full RFC 6724 selection.
- ASan/UBSan regression asserts attempt order (6 then 4), IPv6 success, IPv4
  fallback, each single-family network, disabled IPv6 and both-family failure.
- Complete host suite passed (/tmp/untool-ipv6-first-tests.log). AVR build and
  UART/video/fresh-HSYNC CLI gates passed; no interrupt behavior changed.
- Published and verified public TLS manifest build 2026110310. Copied to UZEBOX
  with clean journal and SHA256 readback verification:
  ac0f70dd37c9f2a6ffe022d280ea0dc399b9fac240842122576118985f39bf28.
- Physical ESP8266 IPv6 handshake remains unverified; server IPv6 configuration
  and saved-link single-family behavior are unchanged.

2026-11-03 bootloader display / embedded BootJacker (build 2026110311):
- New enrollment/version/download TLS connections attempt IPv4 only; IPv4
  failure never attempts SSLv6. Existing IPv6 settings and saved-link recognition
  are retained. Host regression asserts no CIPV6 command or IPv6 open attempt.
- Main status and upgrade prompt read the installed API signature/version from
  flash 0xF002..0xF007. Unrecognized signatures show raw bytes. BL5 launch gating
  shares the same decoder; identification does not validate the entire loader.
- Upgrade Bootloader is tool 21 of 21. Launch needs confirmation and a full
  embedded-ROM CRC check. Missing/corrupt metadata, bounds, header, SD reads and
  ROM corruption prevent launch. Missing BL5 API shows boot-menu instructions.
- BJTOV5.UZE embeds freshly rebuilt Bootloader5 5.0.13 (payload CRC d8e23cb1).
  It retains independent device/fuse/lock/timing/payload checks and START+A hold
  confirmation. UNTool does not perform boot writes. Unsupported existing V5
  loaders may require ISP; this remains a legacy-to-V5 updater.
- Added UZBOOT01 dependency metadata at 304 and ROM at 512+3 MiB+192 KiB.
  Package validation checks program CRC, whole-ROM CRC, bounds and padding.
  Standalone BJTOV5.UZE and BL5.TXT remain available for legacy boot-menu use.
- Complete host suite passed (/tmp/untool-bootloader-tests.log), including
  signature decoding, corrupt-ROM rejection, cancellation, legacy guidance,
  packaging corruption and existing update/enrollment regressions.
- Final native main -> confirm -> cancel -> confirm -> embedded BootJacker
  source-selection test passed; all 4096 installed bootloader bytes unchanged.
  Evidence: build/bootloader-final-native-smoke-20261103/RESULT.txt/screenshots.
  Physical bootloader writing has not been tested or performed.
- ASan/UBSan UpdateRun regression passed against the final actual release bundle.
- AVR flash main/shared/terminal/WiFi: 58512/60556/34064/41490 bytes. Static SRAM
  headroom 1216/1017/1418/1369. UART/video/fresh-HSYNC CLI gates passed.
- Final build published with verified public TLS manifest and copied to UZEBOX
  after a clean journal check, atomic replacement, fsync and SHA256 readback:
  2448e001b11e1cb5d748da5d8ba3433baba7a6aceb3e0fdcbfe7e7edc9471411.
  Standalone BootJacker and guide also copied/verified; previous card BootJacker
  retained at build/bootloader-card-before-copy-BJTOV5.UZE.

2026-11-04 saved SSL startup trace (build 2026110401):
- Added animated elapsed stage/total timing for IP acquisition, public version
  AT operations and automatic raw reconnect -> escape -> SSL socket status ->
  passthrough resume -> final server reply. Active still needs automatic raw
  proof, SSL/SSLv6 status and a second raw pong; no ROM identity is selected.
- Automatic startup gets twelve bounded attempts (~29 sec reply/backoff), while
  enrollment keeps eight. Hardware reset/reconfiguration behavior is unchanged.
  AT restore/status/no socket/no automatic reply/resume/prompt/TX/reply failures
  are distinct. A TX drain failure stops raw retries. No certificate re-upload.
- Startup AT result instrumentation records command class, result and RX count;
  unknown command arguments and all raw reply contents are excluded. No password,
  certificate or credential payload is retained by the trace.
- 360 checked 8-byte records plus checked header at bank 1 0xD400 survive helper
  loads and Main Screen. Range excludes the 3989-byte addressing-test probes,
  tool marker 0xC000 and enrollment buffer 0xE000. Cold startup starts a new trace.
- New bundled diagnostics ROM at dependency 512+3 MiB+256 KiB, UZDIAG01 at 336;
  helper action 128. Tool 22 scrolls records and saves an existing supplied 32 KiB
  UN_DIAG.TXT. Exact allocation/prefix checks precede writing; read/write/flush
  failures report failure. No FAT allocation or ROM/staging/journal changes.
- Complete host suite passed (/tmp/untool-diag-final-tests.log), including safe
  trace retention/wrap/bounds/metadata, command argument exclusion, SD export
  preflight/write/flush failures, fifth-ROM packaging CRC/geometry, existing
  enrollment/updater regressions. Focused ASan/UBSan saved-link test also proves
  delayed 25-second auto-connect succeeds without a new reset.
- Final actual AVR diagnostic helper launch, scroll, SD text export/readback and
  return passed with trace preservation and restored main flash. Evidence:
  build/diagnostics-final-native-smoke-20261104/RESULT.txt and screenshots/report.
- ASan/UBSan updater regression passed against the final actual release bundle.
- AVR flash main/shared/terminal/WiFi/diagnostics: 60712/60556/34064/42514/33460.
  SRAM headroom respectively 1173/1017/1418/1363/1423. All UART/video/fresh-HSYNC
  CLI gates passed. No new interrupt masking was introduced.
- Firmware-compatible hardware SSL path remains to be exercised on the physical
  ESP8266. These traces distinguish observed failure stages, not the underlying
  CA/cipher/expiry/transport cause; no claim that the hardware issue is resolved.
- Published build verified through certificate-verified public TLS manifest.
  UZEBOX ROM journal clean; atomic replacement/fsync/SHA256 readback passed:
  dd2ba8dfb81fdbf33666846b2ddfbaeb71ab7ad57a6e858d88cdd7a7bb11b7fc.
  Reserved UN_DIAG.TXT copied and verified. Existing diagnostic files are retained
  when rebuilding release directories and when preparing an already-equipped SD.

2026-11-15 startup latency (build 2026111501):
- The normal Home path no longer opens a public update connection. The catalog
  check is on demand via X/3 or Tools. It still asks before downloading.
- One-reset reuse of the boot-opened SSL socket requires CIPSTATUS, successful
  passthrough entry and a Room reply. Missing or unusable sockets retain the
  existing cold-reset proof path. Host suite covers reuse, absent/wrong socket,
  missing reply, cold fallback, offline startup and explicit update handoff.
- Complete host suite and AVR flash/SRAM/UART/HSYNC checks passed. Single padded
  packrom bundle copied to UZEBOX after checking the pending-update journal,
  then verified by readback. No additional SD files deployed.
- ESP8266 development firmware build 8f6402c8 linked and packaged. AT+UNSSL?
  exposes boot-relative station IP, DNS, TCP and TLS stage timings and results.
  Verified the final ELF calls the timing hook from ESP-TLS; the pinned AT
  archive references the synchronous ESP-TLS entry point. No ESP was flashed;
  physical timing and the startup speedup remain unmeasured.

2026-12-04 controlled UNTool network OTA trial preparation:
- Added an optional NETWORK_OTA_TEST_DIR build mode (not a production updater).
  The final menu entry requests the ESP's existing AT+USEROTA path. Compile-time
  URL/host/port/build pin one same-image test; no runtime URL editing. Build mode
  content stamping prevents a cached test menu surviving a normal rebuild.
- Pinned archive: 1c2b813c, 895616 bytes, SHA256
  1124c1aaf4f786ae966c49d0bb1587bd3a25fdcde6470ab7cbebc744501702de.
  Source: build/radio-underrun-isolation-20261129/fixed-depth-20261130/firmware.
- The initial private-LAN URL was replaced after the user reported ESP IP
  10.83.244.4 (possibly 10.83.224.4), outside the PC's 192.168.0.x LAN.
  Exact-path temporary HTTP origin created on uzenet.us, with a 30-minute limit
  and owned-route cleanup. External host GET independently matched the entire
  archive. This does not authenticate the image on the ESP; UI labels the test
  as HTTP / unauthenticated. Existing Room client cert does not secure this OTA.
- Engine requires expected running build, IP readiness and exact host TCP
  reachability, then waits for USEROTA prompt and sends the exact URL length
  with no CR/LF. No SD firmware stream, ESP ROM entry, PKI/WiFi provisioning or
  CIUPDATE command. A missing/uncertain completion never triggers a retry/reset.
  On completion it checks the running ID and saved SSL/Room reply.
- Complete host suite passed (/tmp/untool-network-ota-public-tests.log), with
  dedicated ASan/UBSan cases for URL bytes, fragmented replies, error/missing
  prompt/timeout, 16-bit timer wrap, postboot identity, and SSL verification.
- Native actual AVR menu/confirmation/cancellation and unsupported-firmware
  preflight rejection passed: build/network-ota-test-20261204/public-native-smoke.
- Test main flash 60140/61440; SRAM headroom 1140; UART/video and fresh-HSYNC
  CLI gates passed. Single padded UZE uses packrom dependency=.
- Firmware transfer to the physical ESP is NOT yet claimed. User controller
  confirmation and capture are pending. The server's host validation GET must
  not be mistaken for an ESP OTA download. Evidence and ISP files are under
  build/network-ota-test-20261204; existing bootloader/EEPROM/fuses retained.


## Remote Help v1.2 (2026120402, December 4 2026)

Built and deployed the read-only Remote Help MVP. `build/remote-help-20261204/`
contains the release, source patches against the exact live server baseline,
production build/test/activation records, browser screenshot, emulator screenshots,
and `RESULT.json`. The complete single `release/UN_TOOL.UZE` is 8,514,048 bytes,
SHA-256 `e6ab23d78a628b3ec1db44b4ffe8caf605d85636ced7bc6a05244556f20599d0`.
Main flash is 57,996/61,440 bytes, static SRAM 2,890 bytes. The combined
diagnostics/help helper uses 39,798 bytes flash and 2,705 bytes static SRAM.
Flash/SRAM limits and UART/HSYNC/compiler-CLI/SPI timing gates pass.

The full UNTool host suite passes, including the actual RemoteHelpRun client
regression. Real mTLS/Identity/Room tests pass for certificate binding, anonymous
rejection, fragmentation, validated trace records, status, EOF cleanup and clean
CLOSE→ping reuse. C/Python API interoperability, CSRF/admin permissions, competing
claims, cursors, rate/event limits and expiry tests pass. Real-browser tests pass
for incremental traces, claims/close and access-loss clearing. The native emulator
loads the helper from the padded UZE, displays consent, cancels with B and restores
the original main ROM. Use the emulator's `/home/datastream/dev/cuzebox-ex/Bootloader.hex`
resident loader; an unrelated old emulator-status loader did not boot this setup.

Legacy certificate login/bind/revocation, admin roles/invitations, schema migration,
ROM catalog and updater-download regressions pass. The broad API suite stops in
existing CA recovery because it calls chown(root) without root privileges. The
registration fixture also has a pre-existing exact `/api/config` expectation that
omits browser-guest keys; the same line-164 assertion was reproduced in an isolated
API copy with every Remote Help change removed. These do not establish a clean
full API suite pass.

The live Room source baseline differs from the development checkout; only the new
support include and authenticated pre-ROM dispatch were patched into that exact
baseline. The first activation restored files when a 40s restart deadline proved
too short for dependent Radio's existing 90s stop timeout. Retry waited for that
transition. Room, API, Radio, ROMs, Score and Lichess are active with no pending
systemd jobs. The admin support API returns 401 anonymously and the new page/JS
return 200. Backup and deployment evidence remain on the server under
`/home/ubuntu/releases/remote-help-20261204`.

No ISP/ESP flash or SD write was performed for this feature. The physical help
session still needs testing with the complete new UZE; main-only ISP flashing
would retain an older helper on SD. The official ROM manifest was not published.


## Persistent Remote Help (development validation, December 5 2026)

Implementation is complete locally; server activation is pending maintenance
access restoration. See `build/remote-help-resume-20261205/RESULT.json` and
`DEPLOYMENT_PENDING.md`. No production state was changed in this turn.

- Validated 32-byte, versioned CRC16 record at bank 1 D300; bounds, prime-stride
  presence probes, torn/invalid records, fresh-boot trace cursor and Tools-return
  flag tests pass. End clears its signature immediately.
- Actual client tests pass for same-code automatic RESUME after transport failure,
  original expiry validation, retained consent, Tools detach, explicit End, stale
  and expired session rejection, fragmented replies, in-flight acknowledgements,
  and Vsync wrap. The complete UNTool host suite passes.
- Actual mTLS Room/Identity tests pass for both legacy v1 and v2: immutable code,
  expiry/admin claim, certificate binding, DETACH/ping reuse, operation echo,
  stale connection leases, and closed/expired sessions never recreated.
- C/Python API tests pass for old-schema migration, lease ownership, offline admin
  closure, no extra registration on resume and existing authorization/CSRF rules.
  Real browser support controls also pass, including offline closure.
- The native emulator passes MAIN SCREEN/ESP reset automatic return to the help
  helper from a valid retained record, without another consent prompt, and B/End
  clears the record. Earlier attempts to model a complete AVR restart via the
  emulator RESET/reload/register controls entered its bootloader/generated-coderom
  path; they do not establish a physical full-AVR-reset pass. That remains a
  hardware check after the paired server deployment.
- AVR flash/SRAM, UART/HSYNC, compiler CLI and SPI timing gates pass. The new
  input/expiry hooks run only in foreground waits, not HSYNC/ISR callbacks.

Release: one padded UN_TOOL.UZE, 8,514,048 bytes, SHA-256
`4a89f361b905dd3871e6dec5d7726d50e864b421d27bafb53921d9cdf9fb5e59`. Full power-cycle persistence and arbitrary-ROM remote
control are outside this powered-SPI, read-only implementation. The current live
server still needs its v2 patch, and this ROM has not been installed/published.
