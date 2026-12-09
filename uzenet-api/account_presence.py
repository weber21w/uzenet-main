"""Public account presence with account-wide visibility preferences."""
import hashlib
import time


class AccountPresence:
    TTL = 90

    def __init__(self, store):
        self.store = store
        with store.connect() as db:
            db.executescript("""
                CREATE TABLE IF NOT EXISTS account_presence_settings (
                    user_id INTEGER PRIMARY KEY REFERENCES users(id) ON DELETE CASCADE,
                    hidden INTEGER NOT NULL DEFAULT 0 CHECK(hidden IN (0,1))
                );
                CREATE TABLE IF NOT EXISTS account_presence_sessions (
                    session_hash TEXT PRIMARY KEY,
                    user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
                    last_seen INTEGER NOT NULL,
                    expires_at INTEGER NOT NULL
                );
                CREATE INDEX IF NOT EXISTS presence_last_seen
                    ON account_presence_sessions(last_seen);
                CREATE INDEX IF NOT EXISTS presence_user
                    ON account_presence_sessions(user_id);
            """)

    @staticmethod
    def _session_hash(session):
        return hashlib.sha256(session["csrf"].encode("utf-8")).hexdigest()

    def hidden(self, uid):
        with self.store.connect() as db:
            row = db.execute("SELECT hidden FROM account_presence_settings WHERE user_id=?", (uid,)).fetchone()
        return bool(row and row["hidden"])

    def set_hidden(self, uid, hidden):
        with self.store.connect() as db:
            db.execute("INSERT INTO account_presence_settings(user_id,hidden) VALUES(?,?) "
                       "ON CONFLICT(user_id) DO UPDATE SET hidden=excluded.hidden", (uid, int(hidden)))

    def touch(self, session):
        now = int(time.time())
        with self.store.connect() as db:
            db.execute("DELETE FROM account_presence_sessions WHERE last_seen<=? OR expires_at<=?",
                       (now - self.TTL, now))
            db.execute("INSERT INTO account_presence_sessions VALUES(?,?,?,?) "
                       "ON CONFLICT(session_hash) DO UPDATE SET last_seen=excluded.last_seen",
                       (self._session_hash(session), int(session["uid"]), now, int(session["exp"])))

    def leave(self, session):
        with self.store.connect() as db:
            db.execute("DELETE FROM account_presence_sessions WHERE session_hash=?", (self._session_hash(session),))

    def public(self, room_status):
        now = int(time.time())
        connected = set()
        if room_status.get("available") and not room_status.get("stale", True):
            clients = room_status.get("clients", [])
            for client in clients if isinstance(clients, list) else []:
                uid = client.get("uid") if isinstance(client, dict) else None
                if type(uid) is int and 0 < uid < 65535:
                    connected.add(uid)
        names = {}
        with self.store.connect() as db:
            connected.update(row[0] for row in db.execute(
                "SELECT DISTINCT user_id FROM account_presence_sessions WHERE last_seen>? AND expires_at>?",
                (now - self.TTL, now)))
            ids = sorted(connected)
            for start in range(0, len(ids), 400):
                batch = ids[start:start + 400]
                rows = db.execute(
                    "SELECT u.id,u.display_name FROM users u "
                    "LEFT JOIN account_presence_settings p ON p.user_id=u.id "
                    "WHERE u.status='active' AND COALESCE(p.hidden,0)=0 "
                    "AND NOT EXISTS (SELECT 1 FROM user_permissions g "
                    "WHERE g.user_id=u.id AND g.permission='browser.guest') "
                    "AND u.id IN (" + ",".join("?" for _ in batch) + ")", batch)
                names.update((row["id"], row["display_name"]) for row in rows)
        visible = sorted(names.values(), key=str.casefold)
        return {"count": len(visible), "users": visible[:200], "truncated": len(visible) > 200}
