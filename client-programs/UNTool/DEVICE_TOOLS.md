# Device status, repair, and BL5 recovery

Choose **Account / register → (X)[3] Account tools → (X)[3] Device status / repair**.
Choose **Account devices / repair** and sign in with the existing UzeNet player name and password.
**Guided diagnostics (this ESP)** is also available here before signing in. This sign-in only
opens a ten-minute management session; it does not add a device or issue a
certificate. Signup policy does not disable existing-account management.

The screen lists account device IDs and pending invitation IDs. Device details
show the name, account, certificate serial, public-key SHA-256, expiry, last use,
enrollment state, renewal state, and whether a replacement is pending. Dates
come from the server and are shown in UTC. Unknown dates remain unknown.

- **Rename** changes the account label for the selected device. The account
  website also provides a Rename button beside its certificate serial. Names
  are metadata; key material, serials, and expiry dates are unchanged.
- **Repair/renew** asks for confirmation, creates a replacement for the selected
  device, and installs it on the ESP connected to this console. The device name
  is preserved. The old credential stays valid until the new one proves
  possession through the existing saved-TLS verification flow.
- **Resume invite** takes a pending invitation ID from the list. It retrieves
  the same staged certificate bundle, rather than generating another device or
  key. This works for both initial enrollment and pending replacements while
  the invitation and its bundle remain valid. Expired, revoked, and completed
  invitations cannot be resumed. If expiry removed a replacement candidate,
  select the original device and start a new repair.
- **Guided diagnostics** tests the ESP attached to this console. See below.

Before repair, UNTool compares the selected account entry's public-key SHA-256
with the client-certificate public key observed by Room on a fresh mutual-TLS
connection. A fresh server challenge binds the reply to this check. A confirmed
mismatch blocks repair. This checks the certificate key; a reissued certificate
using the same key has the same identity.

If the check is unavailable (for example an expired certificate or older Room),
UNTool reports that identity is unverified and requires typing the selected
device ID before the normal repair confirmation. A failed restoration of ESP
settings stops the flow and requests an ESP restart. Select the correct entry
carefully when using this recovery path. Certificate installation still uses
the existing SPI-RAM staging, PKI validation, and ESP partition flow.

## Guided diagnostics

Diagnostics reports each stage with a suggested next action: AT communication,
firmware compatibility, WiFi station address, UTC clock, DNS, enrollment TCP
reachability on ports 34568/34569, authenticated enrollment TLS, and runtime
mutual TLS with Room on port 34567. Port 34569 is the optional rotation bridge;
its absence alone does not mean normal enrollment is broken. A runtime TLS
connection without an identity reply is distinguished from a TLS failure, but
TLS failure alone cannot identify a precise certificate or server problem.

The probes never read private keys or write PKI partitions. They temporarily
set `AT+SYSSTORE=0` and restore its prior value, preserving saved TLS settings;
account requests in the helper use the same protection. If the store mode cannot
be read, the probe stops before changing settings. This follows the
[ESP-AT SYSSTORE behavior](https://docs.espressif.com/projects/esp-at/en/release-v2.3.0.0_esp8266/AT_Command_Set/Basic_AT_Commands.html#at-sysstore-query-set-parameter-store-mode).
Temporary sockets are closed. Restart the ESP before games to resume its saved
link and settings. A successful certificate connection can update server last-use
metadata or complete a pending replacement through normal proof of possession.

## Missing Bootloader 5

Native account tools, console, and updater require BL5 5.0.6+. The main program's
phone/PC, guest, and invitation paths remain available without that helper API.
If the API/version check fails, UNTool points to `BJTOV5.UZE` and `BL5.TXT`.

The build bundles a trusted BootJacker ROM and its guide when the configured
Uzebox checkout contains `tools/bootjacker/default/BJTOV5.UZE`. `make sd-release`
requires it; override `BOOTJACKER=/path/to/BJTOV5.UZE` if needed. Packaging checks
the UZE geometry and program CRC and records hashes for the ROM and guide.

Launch BootJacker from the **installed bootloader's game menu**, following
[`BL5.TXT`](BL5.TXT). UNTool cannot use a missing BL5 API to launch it. BootJacker
keeps its hardware/payload checks and explicit hold-to-install confirmation.
No bootloader write is performed by UNTool. Unsupported hardware/locks/fuses or
interrupted writing can require an ISP programmer.

## Server and protocol

Deploy the updated Room and API/enrollment sources. Restart Room and both the normal and any
active rotation-bridge enrollment service. Existing database initialization
preserves device/certificate records. Console management sessions are stored as
token digests, expire after ten minutes, and require an active account on every
operation. Web renaming requires an active owner session and CSRF validation.

The optional `UZACCOUNT2` extension adds these individually hex-encoded fields:

```text
MANAGE player-name password
DEVICES management-token
STATUS management-token device-id
FINGERPRINT management-token device-id
RENAME management-token device-id new-name
REPAIR management-token device-id
RESUME management-token invitation-id
```

`FINGERPRINT` returns status 11, an eight-byte `PUBKEY__` label, no recovery
code, and exactly 40 payload bytes: fresh nonce (8) followed by the owner's
selected certificate SPKI SHA-256 (32). Ownership and active status are checked
before issuing it. Room accepts opcode `0x39` plus nonce (8) on an authenticated
certificate connection before ROM login or in the lobby; its reply is `UZID1`
plus echoed nonce (8) and the TLS peer SPKI SHA-256 (32). It emits no identity
reply during gameplay. Unassociated and absent client certificates are rejected.
No ESP firmware change is required; older Room cannot provide this check.

Management sign-in and repair/resume return a private 43-byte token with the
existing status-6 response. Reports return status 10, an eight-byte `DEVICES_`
label, no recovery code, and at most 3072 bytes of bounded ASCII text. The
helper's parser handles reports; the main program retains its older enrollment
parser to fit the existing 60 KiB flash boundary. `UZPAIR2` verifies the approved
private token and redeems its linked invitation, including resumed sessions,
without revealing or replacing the original invitation code.

## Verification

Both ESP8266 and C3 AVR builds pass flash/SRAM guards with AVR GCC 7.3.0.
The main image is 61,416/61,440 bytes; the helper is 56,058/61,440 bytes, with
1124 bytes of static SRAM headroom for stack/runtime use. This is not a measured
hardware stack high-water mark.

Focused tests cover real TLS peer identity before and after ROM login, nonce
binding, mismatches, explicit unverified-device confirmation, fragmented and
malformed replies, stage-specific diagnostic failures and temporary-setting
restoration, owner/CSRF checks, certificate metadata preservation during
rename, native status/rename/repair confirmation/cancellation, password clearing,
same-bundle resume, replacement ownership and preservation of the old device,
expired sessions, trusted recovery packaging/CRC rejection, and the production
C parser reading a real local TLS management report. Existing invitation,
pairing, guest, schema-upgrade, and Identity replacement-proof tests are included
in regression checks. No live deployment or hardware bootloader/ESP writes were
performed. The existing broad site contract test still has a stale revoke-copy
assertion; the new device-render/rename test and JavaScript syntax checks pass.
