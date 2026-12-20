#!/usr/bin/env python3
"""Stage the browser default and one-time registered-account migration."""
from pathlib import Path
import argparse
import difflib
import hashlib
import json

MIGRATION = '''            self._migrate_browser_defaults(db)

    def _migrate_browser_defaults(
        self,
        db: sqlite3.Connection,
        actor_user_id: int | None = None,
        remote_ip: str | None = None,
    ) -> int:
        # Run once: an administrator may revoke this default after the upgrade.
        if db.execute(
            "SELECT 1 FROM schema_meta WHERE key='browser_defaults_v1'"
        ).fetchone():
            return 0
        registered = (
            "SELECT u.id FROM users u WHERE NOT EXISTS ("
            "SELECT 1 FROM user_permissions p WHERE p.user_id=u.id "
            "AND p.permission IN ('browser.guest','browser.guest.isolated'))"
            " AND NOT EXISTS (SELECT 1 FROM account_invites i WHERE i.user_id=u.id "
            "AND i.purpose='account' AND i.note='Guest device registration')"
        )
        # Guest identities are owned by the bridge. Its table may not exist
        # when a fresh API database is initialized before the first bridge run.
        if db.execute(
            "SELECT 1 FROM sqlite_master WHERE type='table' AND name='browser_guests'"
        ).fetchone():
            registered += (
                " AND NOT EXISTS (SELECT 1 FROM browser_guests g WHERE g.user_id=u.id)"
            )
        now = int(time.time())
        granted = db.execute(
            "INSERT OR IGNORE INTO user_permissions(user_id,permission,granted_at) "
            "SELECT id,'browser.use',? FROM (" + registered + ")",
            (now,),
        ).rowcount
        self._audit(
            db, "account.browser_defaults_migrated", actor_user_id, remote_ip,
            f"permission=browser.use;granted={granted}",
        )
        db.execute(
            "INSERT INTO schema_meta(key,value) VALUES('browser_defaults_v1','1')"
        )
        return granted

'''


def once(text, old, new):
    if text.count(old) != 1:
        raise ValueError('Unexpected account-store anchor: ' + old[:90])
    return text.replace(old, new, 1)


def transform(text):
    if 'browser_defaults_v1' in text:
        raise ValueError('Browser defaults migration is already present')
    text = once(text, 'DEFAULT_PERMISSIONS = KNOWN_PERMISSIONS[:10]\n',
                'DEFAULT_PERMISSIONS = KNOWN_PERMISSIONS[:10] + ("browser.use",)\n')
    text = once(text, '            db.executescript(self.schema_path.read_text(encoding="utf-8"))\n',
                '            db.executescript(self.schema_path.read_text(encoding="utf-8"))\n'
                '            db.execute("BEGIN IMMEDIATE")\n')
    text = once(text, '                        for permission in DEFAULT_PERMISSIONS\n',
                '                        for permission in KNOWN_PERMISSIONS[:10]\n')
    text = once(text, '                        ((user_id, permission, now) for permission in DEFAULT_PERMISSIONS),\n',
                '                        ((user_id, permission, now) for permission in DEFAULT_PERMISSIONS\n'
                '                         if permission != "browser.use" or current["note"] != "Guest device registration"),\n')
    text = once(text, '\n    def get_lichess_account(', '\n' + MIGRATION + '    def get_lichess_account(')
    compile(text, 'account_store.py', 'exec')
    return text


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('baseline', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    original = args.baseline.read_bytes()
    old = original.decode().replace('\r\n', '\n')
    new = transform(old)
    updated = new.replace('\n', '\r\n').encode() if b'\r\n' in original else new.encode()
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / 'account_store.py').write_bytes(updated)
    (args.output / 'account_store.patch').write_text(''.join(difflib.unified_diff(
        old.splitlines(True), new.splitlines(True), 'a/account_store.py', 'b/account_store.py')))
    (args.output / 'manifest.json').write_text(json.dumps({
        'before_sha256': hashlib.sha256(original).hexdigest(),
        'after_sha256': hashlib.sha256(updated).hexdigest(),
        'permission': 'browser.use', 'migration': 'browser_defaults_v1',
    }, indent=2) + '\n')


if __name__ == '__main__':
    main()
