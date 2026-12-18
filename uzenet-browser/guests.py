"""Short-lived gameplay and radio identities owned by the browser bridge."""
import secrets
import time


class GuestError(ValueError):
    pass


class Guests:
    def __init__(self, store):
        self.store = store
        with store.connect() as db:
            db.execute("CREATE TABLE IF NOT EXISTS browser_guests (user_id INTEGER PRIMARY KEY REFERENCES users(id) ON DELETE CASCADE, expires INTEGER NOT NULL)")
            # Retain disconnected IDs for a day so old Room reservations cannot be inherited.
            db.execute("UPDATE users SET status='suspended' WHERE id IN (SELECT user_id FROM browser_guests)")
        self.reap()

    def reap(self):
        with self.store.connect() as db:
            db.execute("DELETE FROM users WHERE id IN (SELECT user_id FROM browser_guests WHERE expires < ?)", (int(time.time()),))

    def create(self, peer, lichess=False, web=False):
        settings = self.store.browser_guest_settings()
        if not settings['browser_guests']:
            raise GuestError('Guest access is disabled by this server.')
        now = int(time.time())
        limit = settings['browser_guest_hourly_limit']
        if not self.store.check_rate('browser.guest', peer, limit, 3600):
            reset = time.strftime('%H:%M UTC', time.gmtime(now - now % 3600 + 3600))
            raise GuestError(f'Guest limit: {limit}/hour per IP. Resets at {reset}. Sign in to connect now.')
        self.reap()
        now = int(time.time())
        with self.store.connect() as db:
            db.execute('BEGIN IMMEDIATE')
            # Reuse vacant IDs without consuming the finite 16-bit account space on each visit.
            used = {r[0] for r in db.execute('SELECT id FROM users')}
            uid = next((i for i in range(1, 65535) if i not in used), None)
            if uid is None: raise GuestError('Guest identities are full. Try again later.')
            name = 'Guest' + secrets.token_hex(4)
            db.execute("INSERT INTO users(id,display_name,display_name_10,display_name_7,display_name_4,password_hash,status,created_at,updated_at) VALUES(?,?,?,?,?,?,'active',?,?)",
                       (uid, name, name[:10], name[-7:], name[-4:], '!', now, now))
            permissions = ['room.use', 'gameplay.use', 'matchmaking.use', 'radio.use', 'browser.guest']
            if web:
                # The web guest cannot use gameplay, Radio, SSH or other tunnels.
                permissions = ['room.use', 'browser.use', 'browser.guest']
            elif lichess:
                permissions.append('lichess.use')
            if not settings['browser_guests_registered']:
                permissions.append('browser.guest.isolated')
            db.executemany('INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(?,?,?)',
                           [(uid, p, now) for p in permissions])
            db.execute('INSERT INTO browser_guests VALUES(?,?)', (uid, now + 86400))
        return {'uid':uid, 'exp':now + 7200, 'guest_settings':settings}, self.store.get_user(uid)

    def close(self, uid):
        with self.store.connect() as db:
            db.execute("UPDATE users SET status='suspended' WHERE id=? AND id IN (SELECT user_id FROM browser_guests)", (uid,))
            db.execute('DELETE FROM user_permissions WHERE user_id=? AND user_id IN (SELECT user_id FROM browser_guests)', (uid,))
