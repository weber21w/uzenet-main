# Registered-user browser defaults

`browser.use` joins the original ten registration defaults. Phone, external
proxy, SSH, developer upload and administration permissions remain separate.
Normal website signups and account invitations receive the browser default.

The one-time `browser_defaults_v1` migration grants only `browser.use` to
existing registered accounts, including pending and suspended accounts,
without changing account status or existing grants. It excludes the bridge's
guest registry, guest permission markers, and physical guest enrollment
invitations. The physical guest invitation path also omits this new default.
An administrator can revoke browser access later; the migration marker
prevents a restart from restoring it. The historical v2 migration retains its
original ten defaults.

`prepare.py` applies checked anchors to the actual installed account-store
source and records before/after hashes. `staged/` preserves the reviewed
production candidate; local shared-source integration uses the corresponding
local candidate. Operational baselines, backups and account IDs are excluded
from public source archives.

`apply_defaults.py` defaults to a read-only preflight. On the target host:

```sh
sudo python3 apply_defaults.py --source staged/account_store.py \
  --manifest staged/manifest.json --actor 3
sudo python3 apply_defaults.py --source staged/account_store.py \
  --manifest staged/manifest.json --actor 3 --apply
```

Application stops only the API during the transaction so an old registration
handler cannot create an account after the backfill. It retains a private
source backup and the IDs receiving new grants, atomically installs the checked
source, grants the permission with one audit event and migration marker, then
starts the API and checks health. Room, Identity and browser services continue
running. No runtime secrets or environment files are read by the helper.
Its direct `AccountStore` construction bypasses credential initialization.

If deployment fails, the previous source is restored and the API restarted.
Grants roll back with a failed database transaction; grants committed before a
later service-health failure remain authorized and are retained for recovery.

Checks use temporary SQLite databases and mocked service management:

```sh
python3 permissions/test_defaults.py
python3 permissions/test_apply_defaults.py
```
