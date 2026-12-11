# uzenet.us deployed configuration

A copy of what uzenet.us uses on 2026-12-11, kept so the running setup can be
rebuilt or compared. It is not installed by any script here.

* `systemd/`: every `/etc/systemd/system/uzenet-*` unit, timer and drop-in.
* `Caddyfile`: `/etc/caddy/Caddyfile`.

`UZENET_DOOM_BOT_PINS` is replaced by `<redacted>`. Paths to certificates and keys
are real paths only; no key material is stored here. Files named by
`EnvironmentFile=` (for example `/etc/uzenet/api.env`) hold secrets and are not
copied.

See `LIVE_RECONCILE.md` at the repository root for how this compares with the
code in `main`.
