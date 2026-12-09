# UNFS application file service

This is the read-only file service on **Room tunnel 10**, separate from UNFS's
bootloader/SD installation protocol. It supports named exports, directories,
server-side search and offset reads. UzeMOD, UzePSG, UzeGBP, UzeVBP, UzeWSP, UzePOKEY and Uze2A03 use the same
small client and player browser. UzeSID retains its existing loader because of
its flash/RAM budget.

Room dispatches requests directly against a connection-owned session. File
replies never pass through UID-addressed sidecars or broadcasts. Entering UNFS
clears queued unrelated service messages and makes this connection file-only
until the next connection/ESP reset; UNMOUNT releases file resources, not this
receive bound. Other devices for the same account are unaffected. Clients
needing other services after a foreground load must reconnect/re-identify;
background service multiplexing is outside this tiny profile. Both mount
handles and file handles are invalid after reconnect. Room supplies the trusted
principal; the AVR cannot assert an account or guest identity.

## Configure a catalog

The Room build needs SQLite development headers (`libsqlite3-dev`, already in
the repository's dependency installer). Python needs its standard SQLite/FTS5
module. No extra daemon is necessary.

1. Put server-side source files in an export directory readable by Room's service
   account. These source files stay on the server, not on each player's SD card.
2. Copy `exports.example.json`, edit the absolute root path and access rules.
3. Build the catalog and rebuild Room:

```sh
python3 uzenet-unfs/index_catalog.py --config /path/to/exports.json \
    --output /var/lib/uzenet/unfs/catalog.sqlite3
make -C uzenet-room
```

The default catalog path is `/var/lib/uzenet/unfs/catalog.sqlite3`.
`UZENET_UNFS_CATALOG` overrides it; an empty value disables the service. The Room
installer reads the optional `/etc/uzenet/unfs.env` environment file. Rebuilding
source does not restart the installed service. Deploy/restart Room through the
normal server administration workflow after configuring readable exports.

`make -C uzenet-unfs install` installs the indexer and examples only; it does not
automatically publish files or change a running service's exports.

An export has these fields:

| Field | Meaning |
| --- | --- |
| `mount` | Exact logical name requested by a client, e.g. `/music/mod` |
| `root` | Administrator-configured absolute server directory |
| `members` | Allow authenticated accounts with Room access; default false |
| `guests` | Allow guests and accounts; default false |
| `users` | Additional numeric account IDs; never grants guests account access |
| `extensions` | Optional case-insensitive file extension allowlist |
| `metadata_csv` | Optional absolute path to curated metadata |

A `/music/mod` export is the UzeMOD default. Add `/music/sid`, `/roms/gb`,
`/roms/vb` or other logical mounts for other programs. No program-specific path
has special permissions. Clients cannot request arbitrary host paths.

The indexer walks recursively, excludes symlinks, and atomically replaces the
catalog. Each mount retains a read snapshot for stable ranked pagination. Access
policy is checked against the **current** catalog on every subsequent request:
revocation and removing/repointing an export invalidate an existing session.
Source files are opened relative to the export with `O_NOFOLLOW` on every path
component. OPEN pins a file descriptor/stat revision; changes return STALE.
The entire file's CRC32 is checked before UzeMOD starts playback.

## Search when MOD metadata is sparse

MOD's 20-byte title is just one source. The catalog indexes:

- Filename/path, with underscores and hyphens treated as word separators.
- Embedded MOD title and instrument names. Instrument text is a search hint,
  **not** an inferred author or verified credit.
- Curated title, author, collection and tags from CSV.

FTS5 handles case and diacritics; each plain search word matches a word prefix.
Multiple words narrow the results. Search traverses the selected directory's
subtree; an empty query browses its immediate children. Results are ranked by
FTS match quality, with deterministic ordering inside the mounted snapshot.

Examples: `dream off`, `author:alice`, `collection:1994`, `tag:chill`,
`title:dream`, `name:dream`. Field prefixes apply to the following word. FTS
operators supplied by a user are quoted as ordinary words, not executed.
The tiny client accepts at most 40 query bytes.

CSV columns are `path,title,author,collection,tags`; `path` is relative to the
export root. Unspecified files keep their embedded title/filename. An explicit
blank title falls back to the filename. Author stays unknown unless supplied.
Copy `metadata.example.csv` and set `metadata_csv` in the export JSON. Richer
archive metadata can be converted to this format without changing the AVR.
Neither online catalog scraping nor a guessed composer attribution is required.

## Player behavior

UzeMOD's Open control now offers SD or Network (L/R choose the source). The
network browser shows six results, author text, directories, paging and search.
The tiny browser supports six directory levels. D-pad selects rows/keyboard keys; A/Y opens/selects, X opens search (or deletes a
character in the editor), Start accepts search, Select clears it, B goes back.
The existing Super Mouse cursor works too. Search can find a descriptive catalog
title even when the short title shown during MOD playback is different.

Networking uses UNTool's saved certificate-authenticated link. UzeMOD resets the
ESP to restore the saved 9600 baud, identifies its `UZEMOD01` ROM ID, and changes
only live `UART_CUR` to 115200 for loading. Connecting can wait up to 30 seconds for the saved TLS link; B cancels the
bootstrap as well as ordinary file requests. It restores the saved baud afterward;
failed/partial exchanges reset the ESP rather than writing persistent settings.
Wi-Fi, host selection, credentials and TLS configuration remain UNTool's job.
Build with `PLAYER_NETWORK_BAUD=9600` for the simpler, slower no-baud-switch path.

Downloads run with audio silent and go directly into bounded SPI RAM. UzeMOD
checks size before transfer, each response's CRC16, the whole file's CRC32, and
its MOD structure before playing. Cancelling before download preserves the
current song; cancelling after an overwrite reloads the saved SD/bundled fallback.
There is no arbitrary SD-file creation or persistent network cache in v1.
Deployment still requires just the padded `UZEMOD.UZE`, with its bundled song
appended by packrom `dependency=`. Network songs require no loose SD files.

The protocol is intentionally simple: one outstanding request, <=96-byte payload,
64-byte data chunks and a 128-byte UART ring. It trades throughput for small,
measurable receive bounds. Request IDs, explicit offsets and bounded retries
handle corrupt replies. A timeout ends the session and restores the saved link;
it does not pipeline a retry behind a possibly delayed response. Bulk windows/background playback are future work; no
Internet throughput or physical-hardware timing claim is made by the fixtures.

## Wire format

Room envelope: `[0xFA][length8][payload]`.
All inner integers are little-endian. Every payload ends with CRC16/XMODEM
(poly 0x1021, initial zero, no final XOR) over all preceding payload bytes.

Common header: `op8 | version8=1 | request16 | status8 | flags8=0 | mount16`.
Requests have status zero; replies echo op/request/mount (MOUNT assigns mount).
Errors have no body. Constants and typed statuses are in
`uzenet-common/unfs_protocol.h`.

| Op | Request body | Successful reply body |
| --- | --- | --- |
| HELLO (1) | empty | packet_limit8, data_limit8, query_limit8 |
| MOUNT (2) | exact logical mount bytes (1..63, no NUL) | empty; header assigns nonzero mount |
| LIST (3) | directory32 (root=0), offset32, query_len8, query, optional maximum_size32 | next32, total32, optional entry |
| OPEN (4) | entry_id32 | file16, size32, content_crc32 |
| READ (5) | file16, offset32, count8 (1..64) | file16, offset32, count8, data |
| CLOSE (6) | file16 | empty |
| UNMOUNT (7) | empty | empty |
| CANCEL (8) | empty | empty; closes active file |

LIST returns one entry per bounded request. An entry is `id32 | size32 | kind8 |
label_len8 | label[0..40] | author_len8 | author[0..20]`. Kind 0=file, 1=directory.
No entry means end of results (`next==offset>=total`). Otherwise next=offset+1.
Labels are sanitized to printable ASCII for the tiny display; full Unicode
metadata remains searchable on the server. Files larger than the 32-bit size
space are omitted during indexing. One file may be open per connection.

A mount snapshots its listing/revisions, not the contents of every source file.
An administrator should rebuild the catalog after replacing source files. A
changed source must be reopened through a fresh catalog/mount rather than
silently changing bytes under the player's existing handle.

## Validation

```sh
make -C uzenet-unfs test
make -C uzenet-uzebox-client test
make -C uzenet-room test-un-browser test-radio-batch test-boot-exclusive test-browser-guests test-unfs-queue
```

The tests cover search and CSV metadata, pagination, directories, guest/account
grants and revocation, symlink replacement, stale files, checksums, bounds/EOF,
SDK parsing, and real TLS Room connections sharing one account. TLS fixtures use
an isolated test identity and ephemeral local certificates, not production
credentials. Optional CUzeBox integration tests model the saved UART/AT link
separately from TLS policy and verify actual AVR download/playback.

## Shared player exports and indexing

The VGM players mount `/music/vgm/psg`, `/music/vgm/gb`, `/music/vgm/vb`,
`/music/vgm/ws`, `/music/vgm/pokey` and `/music/vgm/nes`, respectively. Their
exports accept `.vgm`; POKEY downloads preconverted VGM streams. Access is
configured independently for each mount. Keep the existing `/music/mod` policy
when adding exports; no mount grants guest access implicitly.

GD3 supplies title, game, system, composer and date. The indexer also reads
bounded NSF, SID and SAP metadata. CSV values override embedded fields,
including explicit blanks. `composer:` aliases `author:`, `game:` aliases
`collection:`, and `system:` aliases `tag:`. Thus limited MOD metadata can be
augmented on the server without enlarging a player's parser or download.

LIST optionally appends a little-endian four-byte maximum file size after the
query. Files larger than it are omitted; directories remain navigable. Omission
retains legacy behavior. Replies and protocol version remain unchanged. Clients
retry legacy LIST when an older server returns BAD_REQUEST for the extension.

Catalog rebuilds reuse CRCs only for matching export/root/path and file stat
revision, and still atomically replace the database. Sessions cache the current
ACL database while checking its revision, principal and export-root identity on
every request. Revocations/repointing invalidate active sessions. LIST totals
are cached only for the current mounted snapshot, directory, query and capacity.

Validation: `python3 -m unittest discover -s uzenet-unfs/tests` and
`make -C uzenet-room test`. The native read fixture measured roughly 6.9 times
more requests per second after eliminating repeated SQLite opens; that measures
server processing, not UART or hardware transfer speed.
