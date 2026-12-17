"""Durable immutable two-party exchanges. The Room UID is the only actor ID.

The database records the decision before a reply is sent. A missing reply never
means abort: clients query the same transaction until its decision is known.
"""
import sqlite3
import struct
import time

TERMS = struct.Struct('<BHBH')
# Per-view: transaction, other UID, decision, confirmations, outgoing/incoming.
VIEW = struct.Struct('<IHBB')
OPEN, COMMITTED, ABORTED = range(3)


class TradeStore:
    def __init__(self, path, clock=time.time):
        self.clock = clock
        self.db = sqlite3.connect(path, isolation_level=None)
        self.db.execute('PRAGMA journal_mode=WAL')
        self.db.execute('PRAGMA synchronous=FULL')
        self.db.execute('''CREATE TABLE IF NOT EXISTS trades (
            id INTEGER PRIMARY KEY AUTOINCREMENT, a INTEGER NOT NULL, b INTEGER NOT NULL,
            terms BLOB NOT NULL, state INTEGER NOT NULL DEFAULT 0,
            ca INTEGER NOT NULL DEFAULT 0, cb INTEGER NOT NULL DEFAULT 0,
            aa INTEGER NOT NULL DEFAULT 0, ab INTEGER NOT NULL DEFAULT 0,
            touched REAL NOT NULL)''')

    def close(self):
        self.db.close()

    def begin(self):
        self.db.execute('BEGIN IMMEDIATE')

    def row(self, tid):
        self.db.row_factory = sqlite3.Row
        return self.db.execute('SELECT * FROM trades WHERE id=?', (tid,)).fetchone()

    @staticmethod
    def valid_terms(terms):
        if len(terms) != TERMS.size:
            return False
        give, qty, take, count = TERMS.unpack(terms)
        return give < 7 and take < 7 and give != take and 0 < qty <= 9999 and 0 < count <= 9999

    def busy(self, uid):
        return self.db.execute('''SELECT id FROM trades WHERE
            (a=? OR b=?) AND (aa=0 OR ab=0) AND state!=2
            ORDER BY id DESC LIMIT 1''', (uid, uid)).fetchone()

    def propose(self, uid, peer, terms):
        if not 0 < uid < 65535 or not 0 < peer < 65535 or uid == peer or not self.valid_terms(terms):
            return None
        self.begin()
        try:
            current = self.busy(uid)
            if current:
                r = self.row(current[0])
                # Retry of the same immutable proposal returns its original ID.
                result = r['id'] if r['a'] == uid and r['b'] == peer and r['terms'] == terms else None
            elif self.busy(peer):
                result = None
            else:
                cursor = self.db.execute('INSERT INTO trades(a,b,terms,touched) VALUES(?,?,?,?)',
                                         (uid, peer, terms, self.clock()))
                result = cursor.lastrowid
                if result > 0xffffffff:
                    raise OverflowError('Transaction ID space exhausted')
            self.db.execute('COMMIT')
            return result
        except BaseException:
            self.db.execute('ROLLBACK')
            raise

    def confirm(self, uid, tid, shown_terms):
        self.begin()
        try:
            r = self.row(tid)
            if not r or uid not in (r['a'], r['b']):
                self.db.execute('COMMIT')
                return None
            expected = self.terms_for(r, uid)
            if shown_terms == expected and r['state'] == OPEN:
                column = 'ca' if uid == r['a'] else 'cb'
                self.db.execute(f'UPDATE trades SET {column}=1,touched=? WHERE id=?', (self.clock(), tid))
                self.db.execute('UPDATE trades SET state=1 WHERE id=? AND ca=1 AND cb=1', (tid,))
            self.db.execute('COMMIT')
            return self.row(tid)
        except BaseException:
            self.db.execute('ROLLBACK')
            raise

    def cancel(self, uid, tid):
        self.begin()
        try:
            self.db.execute('UPDATE trades SET state=2 WHERE id=? AND (a=? OR b=?) AND state=0',
                            (tid, uid, uid))
            self.db.execute('COMMIT')
        except BaseException:
            self.db.execute('ROLLBACK')
            raise
        return self.get(uid, tid)

    def acknowledge(self, uid, tid):
        r = self.get(uid, tid)
        if r and r['state'] == COMMITTED:
            column = 'aa' if uid == r['a'] else 'ab'
            self.db.execute(f'UPDATE trades SET {column}=1 WHERE id=?', (tid,))
        return self.get(uid, tid)

    def get(self, uid, tid):
        r = self.row(tid)
        return r if r and uid in (r['a'], r['b']) else None

    def expire(self, live):
        # An undecided offer cannot survive someone leaving the encounter.
        # A committed decision is permanent, including when nobody is online.
        for tid, a, b in self.db.execute('SELECT id,a,b FROM trades WHERE state=0').fetchall():
            if not live(a, b):
                self.db.execute('UPDATE trades SET state=2 WHERE id=? AND state=0', (tid,))

    @staticmethod
    def terms_for(r, uid):
        a, count, b, quantity = TERMS.unpack(r['terms'])
        return r['terms'] if uid == r['a'] else TERMS.pack(b, quantity, a, count)

    def view(self, uid, r):
        if not r or uid not in (r['a'], r['b']):
            return None
        mine = uid == r['a']
        bits = (r['ca'] if mine else r['cb']) | ((r['cb'] if mine else r['ca']) << 1)
        bits |= (r['aa'] if mine else r['ab']) << 2
        return VIEW.pack(r['id'], r['b'] if mine else r['a'], r['state'], bits)+self.terms_for(r, uid)
