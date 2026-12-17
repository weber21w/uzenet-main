# Optional production deployment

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
