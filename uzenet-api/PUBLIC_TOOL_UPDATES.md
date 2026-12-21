# Public UzeNet Tool bootstrap updates

The enrollment TLS listener (34568, or 34569 during CA rotation) accepts
`UZTOOL1 UNTOOL00\n` and `UZTOOL1 UNTOOLC3\n`. This request requires no
client certificate, account, guest signup or Room permissions and does not
spend enrollment or guest rate-limit counters. UNTool installs its bundled
public trust roots and verifies the server certificate and hostname.
Compatible ESP firmware and working WiFi are required.

The server replies `UZTOOL1 OK\n`, then accepts existing tunnel-5 binary
CATALOG and GET frames. Only the requested tool's selected, published official
release is exposed, after validating the full file SHA-256 and program CRC.
Room login, other ROMs, imported files, account data and PKI data are excluded.
The official filenames are UN_TOOL.UZE for UNTOOL00 and UN_TLC3.UZE for
UNTOOLC3; the wire catalog advertises UN_TOOL.UZE for the local updater.

GET ranges cover only the active 4,256,768-byte bundle region. Windows are
limited to 64 KiB and payload rate to 24,000 bytes/sec (legacy `cmd=3` sends
64-byte chunks; opt-in `cmd=4` sends 240-byte chunks). Published staging/journal
bytes must be erased; the client reconstructs them for its full-file CRC.
Four public sessions can run concurrently, with a 45-second idle timeout and
30-minute session deadline. Withdrawal/replacement applies on the next request.
This bootstrap endpoint remains public independently of the general web-ROM
download setting. Client keys and saved connection settings are retained;
temporary transport settings are reset after the operation.

Publish a reviewed full bundle as the `uzenet` service user:

```sh
python3 publish_tool_update.py /path/UN_TOOL.UZE --build BUILD --actor FOUNDER_ID
```

The command validates the image, requires an existing founder as the audit
actor, and retains releases through the official-ROM catalog. It needs no
account password or device pepper. Unpublish the corresponding official ROM
to disable its public downloads. Normal installation copies both Python
modules with the API directory; restart the enrollment listener after changes.

Test with `python3 tests/test_public_tool_update.py`. The regression uses real
verified TLS with no client certificate, disabled guest registration and
exhausted enrollment limits, and checks that account/certificate/invite and
rate-limit rows remain unchanged.

## Startup version manifest

`UZTOOLVER1 UNTOOL00\n` (or UNTOOLC3) returns exactly 28 bytes and closes:
`UZVER001` (8), requested tool ID (8), build (uint32 LE), complete file size
(uint32 LE), and full-file CRC32 (uint32 LE). It uses the same verified,
selected official release and four-session bound as downloads. An unsupported,
withdrawn or invalid release yields no manifest. The request does not create
accounts/certificates or spend signup limits. UNTool offers an optional updater
shortcut only when the manifest build exceeds its embedded UZROMID1 build.
