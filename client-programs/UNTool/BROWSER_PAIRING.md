# Browser pairing and single-file trust roots

This is an optional extension beside `UZENROLL2`, using the same authenticated
TLS enrollment endpoint. Legacy invitation requests and successful credential
responses remain unchanged. UNTool continues to use server-generated device
keys and the existing activation/revocation system.

## Trust roots inside UN_TOOL.UZE

Dependency base is absolute UZE byte 61952. The active image ends at 4256768;
reserved update storage brings the fixed total UZE length to 8514048.
The last 8192 bytes of the dependency slot are reserved for the server's public
ESP-AT two-root PKI image. Firmware payloads may not overlap this reserved area.
Dependency header extensions (little-endian integers):

| Offset | Length | Meaning |
| --- | --- | --- |
| 144 | 8 | ASCII `UZCAEMB1` |
| 152 | 4 | CA offset relative to dependency base, fixed at dependency size minus 8192 |
| 156 | 4 | Actual CA image length, 32..8192 and divisible by four |
| 160 | 4 | CA CRC32 checked by host packaging/validation tools |

All unused bytes stay FF. Original firmware length/CRC/SHA cover only firmware.
The client validates the embedded PKI structure and streams it from this offset
through named SYSFLASH writes. For `uzenet.us` online setup always uses the
embedded roots (`UzenetCaValidateForHost`). For any other server a nonempty
external `/UZCA.BIN` takes precedence; malformed/empty overrides fail closed. These checks detect invalid packages;
they are not a signature system. Obtain the installer/trust override from a trusted
source. No trust-on-first-use network download is performed.

## Optional 1 MiB recovery image

Dependency-header bytes 208..215 contain `UZFW1M01` when the 1 MiB image is
present. Little-endian fields at 216, 220 and 224 contain its dependency-relative
offset (`512 + 2 MiB`), exact length (`1 MiB`), and CRC32. The image ends at the
embedded terminal slot, so total UZE size and the terminal/CA offsets stay fixed.
The primary image must end before this image. Packaging validates both images;
the AVR validates the selected image completely before any erase command.
Missing metadata on a 1 MiB chip or an invalid size/offset is rejected.
The separate build moves the customization table and disables firmware OTA;
it cannot be substituted with the first megabyte of the standard image.

## Enrollment requests

- `UZPAIR2 START\n`: create a 600-second session.
- `UZPAIR2 <43-character-device-secret>\n`: poll at five-second intervals.

START returns the existing ten-byte `UZE2`, version 2 header with status 6,
name length 8, recovery length 0 and payload length 280. The eight-byte name
field carries the human TV code. The payload contains:

| Offset | Length | Meaning |
| --- | --- | --- |
| 0 | 43 | URL-safe unpadded encoding of a random 32-byte secret |
| 43 | 65 | HTTPS verification page URL, ASCII, NUL padded |
| 108 | 172 | 37x37 QR v5-L bits, row-major, MSB first; remaining bits zero |

The QR encodes `verification-page#TV-CODE`, never the device secret. The client
adds a four-module white quiet zone. The browser fragment avoids putting the TV
code in the page request or Referrer header. The page sends the code only to the
same-origin approval API after the user's explicit approval.

Pending polls return an ordinary bounded error envelope with status 7 and
`PENDING`. Approved polls return the existing status-0 UZP2 credential response.
Expired/denied/invalid/rate-limited sessions return existing error statuses.
Status 6 is accepted by the updated client only with the exact layout above.
Other UZENROLL2 clients never receive statuses 6 or 7.

## Browser authorization and lifecycle

`POST /api/device-pairing/approve` requires an active browser session, its CSRF
header, JSON `code`, and `confirm: true`. Optional `deny: true` rejects a pending
session. Approval atomically creates a normal device invitation and binds it to
the session. It cannot replace a previous approval. Account device limits and
pending-invitation limits apply. No device secret or credential is returned to
the browser. An internal invite is derived using a server-keyed HMAC, and only
its ordinary invite digest is stored with the invitation.

The random device secret's SHA-256 is stored, never the secret itself. Approval,
start and enrollment endpoints are rate-limited. Polling uses a stored five-second
minimum interval. Credentials can be re-delivered to the same secret before
activation and expiry, allowing transient network retries without duplicate keys.
Existing Identity activation makes the invitation terminal. Expired database
sessions are pruned on subsequent starts, and normal invite pruning handles
staged private bundles. Console reset currently discards its session secret.

This follows the device authorization pattern but is not a complete OAuth 2.0
implementation. No deployment is performed by the local tests.
