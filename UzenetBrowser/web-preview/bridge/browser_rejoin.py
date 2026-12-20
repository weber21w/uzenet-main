"""Bounded, short-lived browser credential leases for explicit reconnect clients.

Tokens travel only over the same-origin TLS WebSocket, never in URLs or logs.
Private certificate bytes stay server-side. Existing clients opt out by default.
"""
import asyncio
import secrets
import time


class BrowserRejoin:
    def __init__(self, cleanup, clock=time.monotonic, seconds=60, limit=64):
        self.records = {}
        self.cleanup, self.clock, self.seconds, self.limit = cleanup, clock, seconds, limit

    def expire(self, token, deadline=None):
        record = self.records.get(token)
        if not record or record['active'] or (deadline is not None and record['until'] != deadline):
            return
        if self.clock() < record['until']:
            return
        self.records.pop(token)
        if record.get('timer'): record['timer'].cancel()
        self.cleanup(record)
        record['blob'] = b''

    def lookup(self, token, guest, uid=None):
        if not isinstance(token, str) or len(token) > 128:
            return None
        self.expire(token)
        record = self.records.get(token)
        if not record or record['guest'] != guest or (not guest and record['uid'] != uid):
            return None
        if record['active']:
            raise ValueError('Previous browser connection is still active')
        return record

    def claim(self, record):
        # Event-loop-only: claim before the next await, preventing duplicate use.
        if record['active']:
            raise ValueError('Browser reconnect token is already in use')
        record['active'] = True
        if record.get('timer'): record['timer'].cancel()

    def remember(self, uid, device, session, guest, blob):
        for token in list(self.records): self.expire(token)
        if len(self.records) >= self.limit:
            inactive = [(r['until'], t) for t, r in self.records.items() if not r['active']]
            if not inactive:
                return None
            _, token = min(inactive)
            old = self.records[token];old['until'] = self.clock();self.expire(token)
        token = secrets.token_urlsafe(32)
        record = dict(token=token, uid=uid, device=device, session=session, guest=guest,
                      blob=blob, active=True, until=0, timer=None)
        self.records[token] = record
        return record

    def release(self, record):
        record['active'] = False
        record['until'] = self.clock() + self.seconds
        if record.get('timer'): record['timer'].cancel()
        record['timer'] = asyncio.get_running_loop().call_later(
            self.seconds, self.expire, record['token'], record['until'])
