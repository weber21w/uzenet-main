"""Public account presence with account-wide visibility preferences."""
import hashlib
import struct
import time

RULIV1_MAGIC = b"RULIV1\0\0"
RULIV1_MAX_RECORDS = 32
LIVE_STATE_WEB = 0
LIVE_STATE_WAIT = 1
LIVE_STATE_PLAY = 2
LIVE_STATE_RADIO = 3


def _clean_ascii(text: str, max_len: int) -> bytes:
    cleaned = "".join(ch for ch in str(text or "") if 32 <= ord(ch) < 127)[:max_len]
    return cleaned.encode("ascii", "ignore")


def _clean_rom_id(raw) -> str:
    s = str(raw or "").strip()
    if not s or set(s) <= {".", "\0", " "}:
        return ""
    cleaned = "".join(ch for ch in s if 32 < ord(ch) < 127)[:8]
    return cleaned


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

    def _visible_users(self, room_status):
        now = int(time.time())
        connected = set()
        room_clients = []
        room_matches = []
        if room_status.get("available") and not room_status.get("stale", True):
            clients = room_status.get("clients", [])
            if isinstance(clients, list):
                room_clients = [c for c in clients if isinstance(c, dict)]
                for client in room_clients:
                    uid = client.get("uid")
                    if type(uid) is int and 0 < uid < 65535:
                        connected.add(uid)
            matches = room_status.get("matches", [])
            if isinstance(matches, list):
                room_matches = [m for m in matches if isinstance(m, dict)]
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
        return names, room_clients, room_matches

    def public(self, room_status):
        names, _, _ = self._visible_users(room_status)
        visible = sorted(names.values(), key=str.casefold)
        return {"count": len(visible), "users": visible[:200], "truncated": len(visible) > 200}

    def live_binary(self, room_status, limit=RULIV1_MAX_RECORDS):
        """Pack compact RULIV1 live-players payload for Bootloader 6 (0 B AVR flash)."""
        names, room_clients, room_matches = self._visible_users(room_status)
        matches_by_id = {}
        matches_by_rom = {}
        for m in room_matches:
            mid = m.get("id")
            if type(mid) is int and mid > 0:
                matches_by_id[mid] = m
            rid = _clean_rom_id(m.get("rom_id"))
            if rid:
                prev = matches_by_rom.get(rid)
                m_state = str(m.get("state", "")).lower()
                m_prio = 2 if m_state in ("open", "waiting", "lobby") else 1
                p_state = str(prev.get("state", "")).lower() if prev else ""
                p_prio = (2 if p_state in ("open", "waiting", "lobby") else 1) if prev else 0
                if not prev or (m_prio, int(m.get("players", 0))) > (p_prio, int(prev.get("players", 0))):
                    matches_by_rom[rid] = m

        # Activity priority for multi-connection users: WAIT > PLAY > RADIO > WEB
        prio_map = {
            LIVE_STATE_WAIT: 3,
            LIVE_STATE_PLAY: 2,
            LIVE_STATE_RADIO: 1,
            LIVE_STATE_WEB: 0,
        }
        client_info = {}
        for c in room_clients:
            uid = c.get("uid")
            if type(uid) is not int or uid not in names:
                continue
            rid = _clean_rom_id(c.get("rom_id"))
            rsvp = c.get("rsvp_id")
            match = matches_by_id.get(rsvp) if (type(rsvp) is int and rsvp > 0) else None
            if match is None and rid:
                match = matches_by_rom.get(rid)
            if rid.upper() == "UZRADIO1":
                state, players, slots = LIVE_STATE_RADIO, 1, 0
            elif match is not None:
                m_state = str(match.get("state", "")).lower()
                state = LIVE_STATE_WAIT if m_state in ("open", "waiting", "lobby") else LIVE_STATE_PLAY
                players = max(1, min(255, int(match.get("players", 1) or 1)))
                slots = max(0, min(255, int(match.get("slots", 0) or 0)))
                if not rid:
                    rid = _clean_rom_id(match.get("rom_id"))
            elif rid:
                state, players, slots = LIVE_STATE_PLAY, 1, 0
            else:
                state, players, slots = LIVE_STATE_WEB, 0, 0
            cand = (rid, state, players, slots)
            prev = client_info.get(uid)
            if prev is None or (prio_map[state], players) > (prio_map[prev[1]], prev[2]):
                client_info[uid] = cand

        sort_order = {
            LIVE_STATE_WAIT: 0,
            LIVE_STATE_PLAY: 1,
            LIVE_STATE_RADIO: 2,
            LIVE_STATE_WEB: 3,
        }
        entries = []
        for uid, display_name in names.items():
            rid, state, players, slots = client_info.get(uid, ("", LIVE_STATE_WEB, 0, 0))
            entries.append((sort_order[state], display_name.casefold(), display_name, rid, state, players, slots))
        entries.sort(key=lambda item: (item[0], item[1]))

        max_cnt = max(0, min(int(limit), RULIV1_MAX_RECORDS))
        shown = entries[:max_cnt]
        total_online = min(len(entries), 65535)
        out = bytearray(struct.pack("<8sHBB", RULIV1_MAGIC, total_online, len(shown), 0))
        for _, _, display_name, rid, state, players, slots in shown:
            name_b = _clean_ascii(display_name, 15).ljust(16, b"\0")
            rid_b = _clean_ascii(rid, 8).ljust(8, b"\0")
            out.extend(struct.pack("<16s8sBBBB", name_b, rid_b, state, players, slots, 0))
        return bytes(out)
