# UzeNet supported-core backup, restore, and ROM integrity

`install-uzenet-core.sh` installs one maintenance program under four names:

```text
uzenet-maintenance
uzenet-backup
uzenet-restore
uzenet-integrity
```

The short names select the corresponding maintenance operation automatically.
Run the live-server commands as root.

## What a backup contains

A normal backup is driven by an online SQLite snapshot, so the account database
can be copied consistently while UzeNet remains online. The ROM copy is then
built from the exact `official_rom_releases` rows in that database snapshot.
Extra files lying in the ROM directory are reported as orphans but are not
silently promoted into a backup.

The supported-core archive contains:

- `/var/lib/uzenet/accounts.db` using SQLite's online backup API;
- every retained official-ROM release referenced by that snapshot;
- `/var/lib/uzenet/preferences/` when present;
- `/var/lib/uzenet-radio/` state, favorites, tracks, settings, and health data;
- `/var/lib/uzenet/enrollments/` while an invitation is mid-enrollment, so the
  exact resumable credential bundle stays synchronized with the SQLite snapshot;
- `/etc/uzenet/api.env`;
- `/etc/uzenet/enrollment/`, including the enrollment CA/server identity needed
  to keep already-issued `UZCA.BIN` trust material valid after restore;
- `/etc/uzenet/server.crt` and `/etc/uzenet/server.key`;
- `/etc/uzenet-radio/stations.tsv` when present;
- a SHA-256/mode/owner manifest for every archived file.

It intentionally excludes:

- `/var/lib/uzenet/cert-downloads/`: one-time ESP certificate/key bundles are
  ephemeral and should disappear after successful download;
- `/run/uzenet/`: Room/Radio/updater dashboards and Unix sockets are live state;
- installed executables, systemd units, Caddy configuration, and application
  source, because the supported installer recreates them.

The archive contains API secrets, TLS private keys, and the enrollment CA private
key. A backup made during an in-progress invitation may also contain that
device's temporary private-key bundle. It is created mode `0600`; copy it only
to access-controlled or encrypted backup storage.

## Integrity check

Run before a release, upgrade, or backup:

```sh
sudo uzenet-integrity
```

It checks:

1. SQLite `integrity_check` and foreign-key consistency;
2. every retained release file exists;
3. file size and SHA-256 match SQLite;
4. the selected current release agrees with release history;
5. unsafe stored filenames;
6. unreferenced/orphan files in the ROM storage directory.

The default is read-only. Orphans can be explicitly moved aside instead of
being deleted:

```sh
sudo mkdir -m 0700 /var/backups/uzenet/orphans-2026-08-13
sudo uzenet-integrity \
  --quarantine-orphans /var/backups/uzenet/orphans-2026-08-13
```

Missing or corrupt referenced ROMs are never automatically deleted or repaired.

## Create a backup

With no filename, the live-server alias writes a timestamped archive under
`/var/backups/uzenet/`:

```sh
sudo uzenet-backup
```

Or choose an explicit destination:

```sh
sudo uzenet-backup /mnt/offsite/uzenet-2026-08-13.tar.gz
```

A normal backup aborts if SQLite or any referenced ROM is damaged. For forensic
capture only, `--allow-damaged` permits an archive to be made, but such an
archive is not considered a valid restorable snapshot.

## Daily database backup

`uzenet-backup` runs only when someone runs it. `uzenet-db-backup/` adds a daily
job for the accounts database alone. Each run:

1. takes an online SQLite snapshot, so UzeNet stays up;
2. runs SQLite's integrity check on it;
3. compresses it to `/var/backups/uzenet/daily/accounts-<UTC time>.db.gz` and
   reads it back to compare;
4. removes the oldest daily backups, keeping 7.

If any step fails, nothing is removed and the service shows as failed. It needs
free space for twice the database plus 1 GB, and stops before starting if that
is missing. It only ever removes files it named itself.

Install it, then make the first backup:

```sh
sudo install -o root -g root -m 0755 uzenet-db-backup/uzenet-db-backup.py /usr/local/sbin/uzenet-db-backup
sudo install -o root -g root -m 0644 uzenet-db-backup/uzenet-db-backup.service uzenet-db-backup/uzenet-db-backup.timer /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now uzenet-db-backup.timer
sudo systemctl start uzenet-db-backup.service
sudo journalctl -u uzenet-db-backup.service -n 5 --no-pager
```

`uzenet-restore` does not read these files. To look inside one, unpack it to a
private place and open that copy:

```sh
sudo sh -c 'umask 077; gunzip -c /var/backups/uzenet/daily/accounts-TIME.db.gz > /var/backups/uzenet/check.db'
sudo sqlite3 /var/backups/uzenet/check.db 'PRAGMA integrity_check'
```

To go back to one, stop every service that uses the database (`sudo fuser -v
/var/lib/uzenet/accounts.db` lists them), move `accounts.db` and any
`accounts.db-wal` and `accounts.db-shm` aside together, put the unpacked file in
place as `uzenet:uzenet` with the old file's mode, and start the services.
Everything written since that backup is lost.

These backups hold account data and sit on the same disk as the database. They
do not help if the server itself is lost: copy some elsewhere, to encrypted or
access-controlled storage.

## Verify without restoring

Verification performs safe extraction into a temporary directory, rejects
absolute/path-traversal links and special files, verifies every manifest hash,
and reruns SQLite/ROM consistency checks:

```sh
sudo uzenet-restore /var/backups/uzenet/uzenet-backup-....tar.gz
```

`uzenet-restore` is deliberately a dry run unless `--apply` is supplied.

The equivalent explicit command is:

```sh
sudo uzenet-maintenance verify BACKUP.tar.gz
```

## Restore

On an existing server:

```sh
sudo uzenet-restore BACKUP.tar.gz --apply
```

Before touching live state the restore:

1. fully verifies the archive;
2. creates another current-state backup in `/var/backups/uzenet/`;
3. records which API, enrollment, Lichess, Radio, Elo score, ROM updater, Room, and Identity services are actually active, then stops those services;
4. restores the supported persistent state;
5. reruns SQLite and ROM integrity checks;
6. automatically rolls the filesystem swaps back if that post-restore check fails;
7. restarts only the services that were active before the restore, in dependency order.

Use `--no-pre-backup` only when there is genuinely no usable live state to save.

## Fresh-machine disaster recovery

A simple recovery sequence is:

1. Install Ubuntu and a current UzeNet source checkout.
2. Run `install-uzenet-core.sh` for the intended hostname. This recreates users,
   binaries, systemd units, Caddy, and required directories.
3. Copy the protected backup archive to the machine.
4. Run `sudo uzenet-restore BACKUP.tar.gz` first and confirm it verifies.
5. Run `sudo uzenet-restore BACKUP.tar.gz --apply`.
6. Run `sudo uzenet-integrity` and the normal service status checks.

The restored `/etc/uzenet/server.crt` and `server.key` keep the server TLS
identity available immediately. Certbot's own ACME account/renewal database is
not included; on a replacement machine, reissue/configure renewal normally.
Device certificate associations themselves are in `accounts.db`. Client private
keys are normally absent after successful activation; only a resumable pending
enrollment can temporarily retain one under `/var/lib/uzenet/enrollments/`.

### Enrollment CA private-key disaster recovery

The supported backup set includes the enrollment CA private key.  If only
`/etc/uzenet/enrollment/enroll-ca.key` is lost, restore that file from a known-good
backup only after confirming its public key matches the currently distributed
`enroll-ca.crt`/`UZCA.BIN`.  If the key cannot be recovered, the existing TLS leaf
can continue until its own expiry and `sudo uzenet-enrollment recover-lost-ca-key`
starts a new-root overlap migration without trusting the missing private key.
See `UZENET_ESP_ENROLLMENT.md`; do not regenerate a private key in place for the
old CA certificate.

### Enrollment CA rotation state

Backups also include `/etc/uzenet/enrollment-next` and
`/etc/uzenet/enrollment-previous` when present. These are security-sensitive
because they may contain a private enrollment root during a prepare/rollback
window. The optional `uzenet-enroll-bridge.service` and
`uzenet-enrollment-cert-renew.timer` participate in live service-state
preservation so restore does not alter whether either lifecycle component was
active before maintenance.
