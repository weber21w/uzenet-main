# Official ROM release management

The official ROM catalog has one stable 8-byte Room ROM ID per title and a
selected current release. Each uploaded replacement creates a retained release
record containing build, version, release notes, filename, size, SHA-256 and the
stored verified payload.

## Admin behavior

- **Update with a new file**: build must be greater than every retained build.
- **Metadata-only update**: build stays unchanged; selected release metadata is
  synchronized without changing bytes.
- **Unpublish**: removes the title from public `/api/roms`, latest-set ZIP,
  Room dashboard official-build matching, and tunnel-5 updater results. Files
  and release history are retained.
- **Select historical release**: changes the current release explicitly. This
  may move the advertised build backward; already-installed higher-build clients
  are intentionally not auto-downgraded.
- **Delete release**: allowed only for a non-current retained release and removes
  its stored file.
- **Delete permanently**: removes the catalog title and all retained releases.

All mutations are administrator/founder-only, CSRF protected, and audited.

## Public web downloads

Downloads are anonymous by default when no explicit setting exists. A stored
opt-out still requires sign-in and `roms.download` or `updater.use` permission.
In **Admin → Official ROMs**, check **Allow published ROM downloads without signing in**
and save to allow anonymous catalog, Room-ID lookup, individual downloads, and latest-set ZIP access.
Unchecking restores the sign-in requirement immediately. Only selected, published releases
are exposed; unpublished files and administrative release history remain private.
This setting does not change Room/tunnel authentication or certificate downloads.

The value is stored in the account database (`site_settings`), defaults to true,
and survives restart. `GET /api/admin/settings` reads it; CSRF-protected
`PUT /api/admin/settings` accepts `{"public_rom_downloads": true}` or `false`.
Both require administrator access; changes are audited as `admin.public_rom_downloads`.

## UZROMID1

New UzeNet-capable clients should use `uzenet-uzebox-client/uzenet_rom_identity.h`.
The exact marker is 20 bytes:

    UZROMID1 | room_rom_id[8] | build_le32

The client `official-rom.json` build should be read by
`tools/uzenet_rom_metadata.py` and injected by the Makefile. UzeSpy and UzeNet
Radio both use this shared contract. The API regression compares the Python
parser against the canonical C header so magic/size drift fails tests.

The admin page locally scans selected UZE files and pre-fills Room ID/build when
the marker is present. Server-side validation remains authoritative.

## Direct HTTPS updater downloads

`GET /api/roms/updater/catalog.rum` serves the explicitly staged binary catalog.
`GET /api/roms/updater/NAME.EXT` serves only files listed in that catalog, using
bounded 64 KiB reads, Content-Length, and HTTP byte ranges. HEAD is supported.
Both follow the same public_rom_downloads switch. Administrative uploads and
private files (including catalog.sqlite) are never exposed by this endpoint.
Default directory: `/var/lib/uzenet/rom-updater`; override with
`UZENET_ROM_UPDATER_DIR`. Copy a reviewed immutable staged release there as a
unit. API deployment does not automatically publish the downloaded archive.

RomUpdater's default source is https://uzenet.us/api/roms/updater/catalog.rum.
An absent setting defaults to public access; an existing explicit false is
preserved. Use Admin → Official ROMs to enable public access on such an instance.
The published imported catalog currently has a separate staging workflow from
web-admin official release history; it must be explicitly replaced/withdrawn there.

## Featured downloads page

`uzenet-site/roms.html` contains curated static release cards. Updating the official
ROM catalog does not update those cards. Before completing publication, update
the featured card version, date/build, checksum, summary and release links to
match the selected catalog entry. Install matching release notes, checksums and
source/verification assets under `/downloads/untool-BUILD/` before switching the
page. Retain prior release directories. Verify the public card and every linked
asset in addition to the anonymous ROM download and hardware TLS manifest.
