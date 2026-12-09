# FujiNet lab moved

The original server checkout, version manifest, patches, and integration now
live under [`../../fujinet/`](../../fujinet/README.md).

The Python entry points here forward to the new implementation, so existing
commands still work. Generated output now lives in `build/fujinet/fujitzee/`.
The older `build/fujinet-lab/` output is retained but is no longer used.
