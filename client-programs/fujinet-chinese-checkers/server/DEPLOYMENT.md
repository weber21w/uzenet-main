# Chinese Checkers deployment

Production is already published; see [PUBLISHED.md](PUBLISHED.md). The release
script intentionally refuses an existing FNCHNCK1 catalog entry. Do not rerun it
to update build 2. A later code release needs a new build number and a reviewed
update/publication procedure.

## Current service

`/opt/uzenet/chinese-checkers/` contains `checkers_service.py`, `checkers_engine.py`,
`checkers_bots.py` and `geometry.json`. The systemd unit runs as user `uzenet`
on 127.0.0.1:8097. It uses no hardware adapter. The UzeNet bridge module is
`/opt/uzenet/fujinet/chinese_checkers_adapter.py`; the pre-existing Checkers
module is separate and was preserved.

Caddy forwards `/chinese-checkers/*` after removing that prefix. Public GET
`https://uzenet.us/chinese-checkers/session` creates a token; requests use
`https://uzenet.us/chinese-checkers/request?session=TOKEN&data=HEX`. See
[PROTOCOL.md](PROTOCOL.md). Caddy logs redact query strings, and the game service
does not log request URLs. Its systemd network policy allows only localhost;
FujiNet lobby registration is disabled.

## Release evidence and recovery

`default/deploy/live/` is the downloaded pre-deployment routing/gateway snapshot.
`default/deploy/release/manifest.json` records before/after file hashes. The
remote release directory retains the uploaded files, receipt, and `before/`
backups with a restricted SQLite backup. Its deployment script rolls back
service/routing failures before catalog publication. Never restore the database
backup over concurrent player/account activity merely to undo a deployment.

For a manual routing rollback, first stop the Chinese checkers unit, restore the
specific gateway/routing files from `before/`, validate Caddy, then reload the
systemd configuration and restart the FujiNet/browser services. This can
interrupt active game connections. Catalog visibility should be handled through
the normal catalog management path; do not replace the whole database.

The runtime state has no persistence. Deploying a new game-service version loses
its active tables. The public smoke test uses an ordinary temporary browser
guest plus a direct HTTP participant, leaves its table, and records only public
release data. It does not bypass authentication or save session tokens.
