Uzenet Browser server 0.3.0 - inline pictures and bounded connection metadata

The official build 3 cartridge remains compatible and unchanged. Only one
padded UZEBROWS.UZE is required on the console; assets stay embedded.

Inline previews appear in color bands between dense text paragraphs.
Click a picture to enlarge it.

Connection logs use compressed segments with a default 64 MiB cap and
60-day age ceiling. Old segments recycle first. Configure max_bytes,
retention_days and directory in /etc/uzenet/browser-log.json, then restart
uzenet-web. Records contain account/session and TCP destination/source-port
metadata. URL paths, query strings, headers and payloads are excluded.
See server/CONNECTION_LOG.md in the exact source archive for export, coverage
and failure semantics. This supports abuse investigations; it is not a claim
of CALEA certification.
