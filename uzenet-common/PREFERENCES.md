# UzeNet centralized user preferences

UzeNet services store account preferences in one versioned file per UID:

```text
/var/lib/uzenet/preferences/00123.prefs
```

The format is deliberately dependency-free TSV:

```text
UZENET-PREFERENCES\t1
account.timezone\tUTC
lichess.board_theme\tclassic
radio.auto_resume\ttrue
radio.quality_policy\tbalanced
radio.volume_percent\t100
```

## Rules

- Keys are lowercase ASCII and must include an application namespace, such as
  `radio.volume_percent` or `lichess.board_theme`.
- Values are UTF-8 text up to 255 bytes and may not contain controls, tabs, or
  newlines.
- Services must preserve keys outside their namespace.
- Updates use a per-UID advisory lock and atomic rename.
- Files are sorted by key when written, making manual inspection and diffs easy.
- New applications add keys; they do not revise the file format for ordinary
  preference changes.

The shared directory is group-writable by the `uzenet-preferences` system group.
A service that writes preferences should list that group in its systemd
`SupplementaryGroups=` setting.

## Command-line administration

```sh
uzenet-pref get 123 radio.volume_percent
uzenet-pref set 123 radio.volume_percent 80
uzenet-pref list 123 radio
uzenet-pref delete 123 radio.tone
```

Set `UZENET_PREFERENCES_ROOT` or use `--root PATH` for tests and alternate
installations.

## Python services

`account.timezone` stores a validated IANA timezone name, defaulting to `UTC`.
The authenticated account API exposes `GET`/`PUT /api/account/timezone`; writes
require CSRF protection and affect only the current account. Radio reads the
setting at each clock refresh. The account API's `UZENET_PREFERENCES_ROOT` and
the native services' configured preference root must point to the same directory.

`uzenet_preferences.py` implements the same format, locking, validation, and
atomic update rules for Python services:

```python
from uzenet_preferences import PreferenceStore
store = PreferenceStore()
store.set(uid, "lichess.board_theme", "classic")
radio = store.namespace(uid, "radio")
```

## Security boundary

This store is for non-secret account preferences. Do not place API tokens,
passwords, device codes, private keys, or other credentials in it: services in
the shared preference group can read the complete per-user file. Secrets remain
in their dedicated protected stores.
