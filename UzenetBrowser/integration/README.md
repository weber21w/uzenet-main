# Shared Uzenet browser service

The seven staged shared source changes cover Room, Identity, the API and account
pages. Applying source files alone neither restarts services nor changes stored
account grants. The API performs its permission migration when initialized after
the upgrade.

The prepared integration allocates **tunnel 11**, `TUNNEL_WEB_BROWSER`, and
**`browser.use`**, `UZ_PERM_BROWSER_USE = 0x00008000`. Active shared service
definitions were checked: tunnels 0 through 10 were allocated, and permission
bit 15 was unused. Tunnel 9 remains UNOS/SSH; tunnel 10 remains UNFS.

The browser runs as an independent sidecar, sharing the certificate-authenticated
Uzenet transport with Radio. Both request forwarding and reply delivery require
`room.use` and `browser.use`. SSH, gameplay and matchmaking permissions do not
grant browser access. Browser frames are limited to 80 bytes at the router;
the browser service additionally validates its own request schema.

Browser replies cannot use Room's broadcast UID or the unregistered UID. They
are routed only to the specified account's authorized connections. The browser
protocol supplies MAC/session/sequence validation within that account routing.
The browser cartridge identity `UZWEB001` bypasses RSVP lookup and creation,
including existing reserved games; its normal probe reply has zero RSVP/token.
Radio and ordinary game probe behavior are preserved.

`browser.use` is registered in the API's known permissions and labeled **Web
browser** in the admin and account pages. New registered accounts receive it in
addition to the existing ten default permissions. A one-time
`browser_defaults_v1` migration grants only `browser.use` to existing registered
accounts; it leaves other permissions, existing grant timestamps and account
status unchanged. Pending or suspended accounts are not activated. Browser guest
identities and physical guest enrollment accounts are excluded from this grant
and from the new-account browser default. Later administrator revocations survive
restarts because the migration is recorded in `schema_meta`. Existing founder
policy continues to include every named permission through `UZ_PERM_ALL`.

## Review and apply

`staged/` contains complete replacement copies of seven shared source files.
Their original line endings are retained, including the CRLF Room header.
`manifest.json` records each original and replacement SHA-256;
`browser-service.patch` provides a normalized LF diff for review.

From the browser project:

```sh
python3 tools/apply_shared.py
python3 tests/test_room_integration.py
python3 tools/apply_shared.py --apply
```

The default helper invocation only checks hashes. `--apply` is idempotent:
already-applied files are left unchanged. Applying writes the reviewed shared
sources, preserving modes and backing up originals within `integration/backups`.
It does not install, restart or deploy any service and does not directly change
account grants. Initializing the updated API runs the one-time migration.
Shared source writes may require the workspace's normal escalation.
The tests use temporary overlays, fixture Unix socketpairs and an in-memory
account database. They also build the complete Room and Identity daemons with
warnings treated as errors. Each subprocess is bounded to 30 seconds. Source
hashes may match either the original or already-applied manifest state.

`prepare.py` regenerates staged copies from the original parent sources, using
`../permissions/prepare.py` for the shared API default and migration transform.
Before writing anything it checks an existing manifest: already-applied sources
are a no-op, while mixed or conflicting source states are rejected. Regeneration
from the complete original state uses exact anchors.

The website emulator bridge uses its dedicated channel-11 browser adapter and
the same account permissions as the physical ESP service transport. Its UNOS
tunnel-9 adapter remains separate.
