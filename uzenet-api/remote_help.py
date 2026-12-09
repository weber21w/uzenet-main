"""Read-only remote support. No endpoint accepts UART commands or raw bytes."""
import re
import sqlite3
import time
from pathlib import Path
from account_store import ValidationError, ConflictError


class RemoteHelp:
    def __init__(self, path):
        self.path = str(path)
        Path(path).parent.mkdir(parents=True, exist_ok=True)
        with self.connect() as db:
            db.executescript(Path(__file__).with_name('support_schema.sql').read_text())
            db.execute('BEGIN IMMEDIATE')
            columns = {r['name'] for r in db.execute('PRAGMA table_info(support_sessions)')}
            for name in ('resumable', 'generation'):
                if name not in columns:
                    db.execute('ALTER TABLE support_sessions ADD COLUMN '+name+' INTEGER NOT NULL DEFAULT 0')

    def connect(self):
        db = sqlite3.connect(self.path, timeout=1)
        db.row_factory = sqlite3.Row
        db.execute('PRAGMA foreign_keys=ON')
        return db

    @staticmethod
    def expire(db, now):
        db.execute("DELETE FROM support_events WHERE code IN (SELECT code FROM support_sessions WHERE created_at<?)", (now-604800,))
        db.execute("DELETE FROM support_sessions WHERE created_at<?", (now-604800,))
        db.execute("DELETE FROM support_audit WHERE at<?", (now-604800,))
        db.execute("UPDATE support_sessions SET state='expired' WHERE state IN ('waiting','claimed','disconnected') AND expires_at<=?", (now,))
        db.execute("UPDATE support_sessions SET state='disconnected' WHERE state IN ('waiting','claimed') AND last_seen<?", (now-20,))

    def listing(self, code=None, after=0):
        with self.connect() as db:
            self.expire(db, int(time.time()))
            if code is None:
                rows = db.execute("SELECT code,user_id,tool_build,firmware_build,state,created_at,expires_at,last_seen,claimed_by,event_count,resumable FROM support_sessions ORDER BY created_at DESC,code LIMIT 100").fetchall()
                return {'sessions': [dict(row) for row in rows], 'read_only': True}
            self.validate_code(code)
            if type(after) is not int or not 0 <= after <= 720:
                raise ValidationError('Invalid trace cursor.')
            row = db.execute('SELECT * FROM support_sessions WHERE code=?', (code,)).fetchone()
            if row is None:
                raise ValidationError('Support session not found.')
            # Certificate fingerprint is an internal binding, not needed in the browser.
            info = dict(row)
            del info['certificate']
            events = db.execute('SELECT seq,received_at,record FROM support_events WHERE code=? AND seq>? ORDER BY seq LIMIT 720', (code,after)).fetchall()
            return {'session': info, 'read_only': True, 'events': [self.event(r) for r in events]}

    @staticmethod
    def validate_code(code):
        if not isinstance(code, str) or not re.fullmatch('[0-9A-F]{8}', code):
            raise ValidationError('Invalid support code.')

    @staticmethod
    def event(row):
        r = bytes(row['record'])
        return {'seq': row['seq'], 'received_at': row['received_at'],
                'tick': int.from_bytes(r[:2], 'little'), 'kind': r[2],
                'stage': r[3], 'result': r[4], 'value': int.from_bytes(r[5:7], 'little')}

    def action(self, code, action, uid):
        self.validate_code(code)
        if action not in ('claim', 'close'):
            raise ValidationError('Only claim and close are available. UART commands are not supported.')
        with self.connect() as db:
            db.execute('BEGIN IMMEDIATE')
            now = int(time.time())
            self.expire(db, now)
            row = db.execute('SELECT * FROM support_sessions WHERE code=?', (code,)).fetchone()
            if row is None or (row['state'] not in ('waiting','claimed') and not (row['state']=='disconnected' and row['resumable'])):
                raise ConflictError('This support session has ended.')
            if row['claimed_by'] is not None and row['claimed_by'] != uid:
                raise ConflictError('Another administrator has claimed this session.')
            if action == 'claim':
                db.execute("UPDATE support_sessions SET state=CASE WHEN state='disconnected' THEN state ELSE 'claimed' END,claimed_by=? WHERE code=?", (uid,code))
            else:
                db.execute("UPDATE support_sessions SET state='closed',closed_by=? WHERE code=?", (uid,code))
            db.execute('INSERT INTO support_audit(code,at,actor,event) VALUES(?,?,?,?)', (code,now,uid,'admin.'+action))
