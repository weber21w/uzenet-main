# Production deployment

The static public release works offline. The Oregon online sidecar is a separate
production operation and is not installed by downloading or building the ROM.
The reviewed unit is `uzenet-oregon.service`; it runs two standard-library Python
files from `/opt/uzenet/oregon-trail`, connects to the existing Room socket and
stores durable trade decisions in `/var/lib/uzenet-oregon/trades.sqlite3`.
It adds no public listener and must preserve that database across upgrades.

After explicit operator authorization, install those Python files and unit as
root, validate the unit with systemd-analyze, and enable/start it. The catalog
publisher in `../tools/publish_catalog.py` uses the installed AccountStore API,
checks the ROM marker/hash and founder actor, and backs up the catalog before
creating the entry. It does not read service credentials. Static website/GitHub
publication and production service/catalog activation are separate actions.

## Activated2026-12-17

The operator explicitly approved production activation. uzenet-oregon.service
is enabled/running and its process has an established connection to Room.
Persistent trade storage is /var/lib/uzenet-oregon/trades.sqlite3. Catalog entry54
(OREGON85, build2026121603) is published; its public download was fetched and
verified against the release hash. A pre-publication catalog backup was saved
on the server with mode0600. No existing service was restarted.

An isolated on-host smoke test of the installed modules passed hello/nearby,
exact two-party confirmation, committed-state recovery after database reopen,
and retry/cancellation behavior. It used a temporary database and no production
player messages or transactions. This is not a paired physical-console test.

Public catalog download: https://uzenet.us/api/roms/54/download
