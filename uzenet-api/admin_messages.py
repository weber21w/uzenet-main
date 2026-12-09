"""Administrator inbox. Messages never confer federation permissions."""
import time
from account_store import ValidationError


class AdminMessages:
    def __init__(self, store):
        self.store = store

    def post(self, key, title, body, kind='notice', expires_at=None):
        if kind not in ('notice', 'trust_request'):
            raise ValidationError('Invalid message kind.')
        for value, limit in ((key, 240), (title, 160), (body, 4000)):
            if not isinstance(value, str) or not value.strip() or len(value) > limit:
                raise ValidationError('Invalid message text.')
        if expires_at is not None and type(expires_at) is not int:
            raise ValidationError('Invalid expiry.')
        with self.store.connect() as db:
            db.execute('BEGIN IMMEDIATE')
            db.execute("UPDATE admin_messages SET state='expired' WHERE state='open' AND expires_at<=?", (int(time.time()),))
            row = db.execute("SELECT id FROM admin_messages WHERE event_key=? AND state IN ('open','dismissed')", (key,)).fetchone()
            if row:
                return row['id']
            return db.execute('INSERT INTO admin_messages(event_key,kind,title,body,created_at,expires_at) VALUES(?,?,?,?,?,?)',
                              (key,kind,title,body,int(time.time()),expires_at)).lastrowid

    def withdraw(self, key):
        with self.store.connect() as db:
            db.execute("UPDATE admin_messages SET state='withdrawn' WHERE event_key=? AND state IN ('open','dismissed')", (key,))

    def listing(self, uid):
        with self.store.connect() as db:
            db.execute("UPDATE admin_messages SET state='expired' WHERE state='open' AND expires_at<=?", (int(time.time()),))
            unread = db.execute("SELECT count(*) FROM admin_messages m WHERE state='open' AND NOT EXISTS (SELECT 1 FROM admin_message_reads r WHERE r.message_id=m.id AND r.user_id=?)", (uid,)).fetchone()[0]
            rows = db.execute('SELECT m.*, r.read_at FROM admin_messages m LEFT JOIN admin_message_reads r ON r.message_id=m.id AND r.user_id=? ORDER BY (m.state=\'open\') DESC,m.id DESC LIMIT 100', (uid,)).fetchall()
        return {'messages': [dict(row) for row in rows], 'unread': unread, 'trust_actions_available': False}

    def action(self, mid, action, uid, ip):
        if action not in ('read', 'dismiss'):
            raise ValidationError('Only read and dismiss are available; federation trust is not implemented.')
        with self.store.connect() as db:
            db.execute('BEGIN IMMEDIATE')
            row = db.execute('SELECT * FROM admin_messages WHERE id=?', (mid,)).fetchone()
            if row is None:
                raise ValidationError('Message not found.')
            now = int(time.time())
            if action == 'dismiss':
                if row['state'] != 'open' or (row['expires_at'] is not None and row['expires_at'] <= now):
                    raise ValidationError('This message is no longer pending.')
                db.execute("UPDATE admin_messages SET state='dismissed',decided_by=?,decided_at=? WHERE id=?", (uid,now,mid))
            db.execute('INSERT OR IGNORE INTO admin_message_reads(message_id,user_id,read_at) VALUES(?,?,?)', (mid,uid,now))
            self.store._audit(db, 'admin_message.'+action, uid, ip, str(mid))
