# Try catalog firmware audit: candidate changes, not a completed rollout

The audit checked all 132 published catalog entries (79 games, 45 emulators,
8 apps) against firmware sources pinned at `68aac37a20727ca1359b12779c7e404caea49979`.
During this audit Uzesweeper was independently published from build 5 to 6.
The source and original hash index use the saved build-5 catalog; installed
metadata records the later build 6. Latest main `5e3d0225` was reviewed again: its LAN-room work changes the
firmware endpoint/status and room helpers, while the pinned AVR client/wire
sources and coprocessor core remain byte-identical. See
`latest-firmware-verification.json`.

All 132 installed files match their catalog SHA-256. This verifies file identity,
not runtime compatibility. KittyBros build 4 was published separately after PR #46 merged as `73e27ee3`.
Its installed download and source archive hashes match the tested artifacts.
Builds 1–3 remain retained. The wider migration in this draft is not deployed.

## Changes staged

- Refresh 142 vendored shared transport/helper files across 70 projects using
  the canonical client files. Preserve game protocols and optional feature choices.
- Pin KittyBros's included client sources, use PA7 binary startup, negotiate
 149148 baud with a 115200 fallback, retain request buffers through serialization,
 retry entry ACKs, and preserve warm cancellation/rejoin. Preserve saved names,
 the pre-match roster, bots, and mid-game admission.
- Import seven supplied local source projects missing from the pinned commit:
 U5200, UAquarius, UAstrocade, UElectron, UOdyssey2, UPCE, UChip8. Replace their
 reachable retired AT+COPROC startup with the canonical binary-open helper.
 Use 895 kbaud to prevent observed AVR receive overruns at 1.79 Mbaud, and
 verify the returned arena capacity before uploading VM data.
 These imports remain candidates requiring runtime/profile qualification.
 Original ROM input files are excluded from this patch.
- Keep the seven candidates as padded single UZE cartridges using packrom's
 dependency support. The appended four-byte format marker forces padding for
 these otherwise flash-resident clients; no separate runtime SD file is needed.
- Refresh Contra's ABI digest only after checking the AVR layout, offsets and
 consumed constants against the original header; they are unchanged.

## Validation and outstanding work

KittyBros native gameplay/rendering/link/network checks passed. Four consoles
with local player counts 2,2,1,1 passed the current local TLS/UDP Room endpoint
integration with names, paused admission and packet loss. Ten selected AVR
render deadline samples missed zero deadlines (minimum margin 4585 cycles).
Its source archive and GitHub CI reproduce the tested padded ROM byte for byte. These checks
do not establish physical module qualification. Two independent browser AVR
clients also passed through the public Room service, showing guest names and
bot seats before readying and advancing together during live play.

Of 70 shared-client build commands, 66 passed; one of those is Joust's host
build rather than an AVR release. Three additional v6 input-stream clients and
all seven binary-startup imports compile. A build pass does not qualify a release.

Release blockers include:

- FrogFeast: 942 bytes over the tested flash budget.
- MarbleMadness: over the flash budget; no receive-path protection was disabled.
- MegaBomber: map 2 is 2202 bytes over the 60 KiB program budget.
- GoldenAxeWarrior: actor extraction assertion fails with the supplied asset input.
- Joust: AVR build needs an original asset input absent from this snapshot.
- 3dBilliards: full test gate finds pre-existing frozen-kernel hash mismatches.
- BlockAttack: full tests need missing asset fixtures.
- Megatris: full tests expose a stale input-stream fixture API.
- The seven migrated coprocessor clients pass ESP32 cold startup at 895 kbaud.
  The selected candidates preserve Wi-Fi. ESP8266 rejects insufficient arena
  memory with error 2; full online compatibility remains unresolved.
  The user explicitly requires live netplay on both ESP8266 and ESP32-C3.
  Offline memory fallbacks were tested and excluded because they stop Wi-Fi.
  Resolving the heavier clients needs memory/rendering work, not a larger
  emulator heap limit. For example, Electron's 32 KiB guest RAM alone exceeds
  the tested 28 KiB ESP8266 online heap, before its framebuffer and VM state.
  Physical hardware and complete gameplay remain unqualified.

The server currently contains retired AT+COPROC strings in all seven migrated
client ROMs. UNTool's provisioning AT commands are a separate supported use case.
Seventy-nine installed images do not match the strict padded length/dependency
header convention; reconcile their packaging before marking them compliant.
That result alone does not establish a runtime failure.

Fourteen other catalog entries map only to supplied local source roots. Those
sources and installed-release provenance need reconciliation with GitHub.
Nine original tracked ROM hashes match the saved public catalog without other
automatically detected source findings. This is not source-to-binary proof or
runtime certification; all deployments remain unqualified by this source scan.

The maintenance connection is available through the existing trusted
`uzenet-maintenance` SSH alias. Access is not the remaining blocker.

## Repeating the source checks

Save `/api/roms` JSON separately. The audit tool never downloads ROM payloads.
Run it against a clean snapshot with `--source`, `--commit`, `--catalog`, and
`--output`. Add supplied local roots with `--extra-root` if needed.
For a modified candidate, supply the original clean audit as `--release-index`;
newly built ROMs must not be mistaken for original tracked releases.

Run `tools/sync_uzenet_clients.py` only against an isolated source snapshot. It
emits an exact patch and provenance manifest. Build, test, check the memory
budgets, and qualify each release before merging or publishing. Release
artifacts must be single padded UZE files with concatenated asset/data payloads.
