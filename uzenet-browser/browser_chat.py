"""Browser-only match chat. Room membership comes exclusively from TLS tickets.

No message bodies are persisted, audited, or forwarded to the game endpoint.
Each browser connection gets a short-lived capability; guests remain excluded
by the existing chat.use permission policy.
"""
import asyncio
from collections import deque
from dataclasses import dataclass, field
import json
import secrets
import time
from websockets.exceptions import ConnectionClosed


@dataclass
class Member:
    uid: int
    name: str
    expires: float
    room: bytes = None
    active: bool = True
    attached: bool = False
    queue: asyncio.Queue = field(default_factory=lambda: asyncio.Queue(32))
    sent: deque = field(default_factory=deque)


class BrowserChat:
    def __init__(self, store, origin):
        self.store, self.origin = store, origin
        self.members = {}

    def register(self, user, session):
        if 'guest_settings' in session or 'chat.use' not in user['permissions']:
            return None
        token = secrets.token_urlsafe(32)
        self.members[token] = Member(int(session['uid']), user['display_name'], session['exp'])
        return token

    def allowed(self, member):
        if not member.active or time.time() >= member.expires:
            return False
        user = self.store.get_user(member.uid)
        return bool(user and user['status'] == 'active' and
                    {'room.use', 'gameplay.use', 'chat.use'}.issubset(user['permissions']))

    def emit(self, member, event):
        if not member.attached:
            return
        try:
            member.queue.put_nowait(event)
        except asyncio.QueueFull:
            member.active = False  # A slow chat reader cannot stall gameplay.

    def bind(self, token, ticket=None):
        member = self.members.get(token)
        if not member:
            return
        # The match ID is shared by every seat; byte 22 is the individual peer.
        member.room = (ticket[10:18]
                       if ticket and len(ticket) == 68 and ticket[:4] == b'UNCT' and ticket[5] == 0 else None)
        while not member.queue.empty():
            member.queue.get_nowait()
        self.emit(member, {'type': 'chat_state', 'enabled': bool(member.room)})

    def revoke(self, token):
        member = self.members.pop(token, None)
        if member:
            member.active = False

    def publish(self, member, text):
        if not self.allowed(member) or not member.room:
            return 'Chat is available after joining a match.'
        if not isinstance(text, str) or not text.strip() or len(text) > 240 or any(ord(c) < 32 or 127 <= ord(c) < 160 for c in text):
            return 'Use 1–240 characters on one line.'
        now = time.monotonic()
        while member.sent and now-member.sent[0] >= 10:
            member.sent.popleft()
        if len(member.sent) >= 5:
            return 'Please wait a few seconds before sending more.'
        member.sent.append(now)
        event = {'type': 'chat_message', 'name': member.name, 'text': text.strip()}
        for peer in self.members.values():
            if peer.room == member.room and self.allowed(peer):
                self.emit(peer, event)
        return None

    async def handle(self, ws):
        member = None
        try:
            if ws.request_headers.get('Origin') != self.origin:
                await ws.close(1008, 'Use the UzeNet website'); return
            raw = await asyncio.wait_for(ws.recv(), 5)
            data = json.loads(raw)
            token = data.get('token') if isinstance(data, dict) else None
            member = self.members.get(token) if isinstance(token, str) else None
            if not member or member.attached or not self.allowed(member):
                member = None
                await ws.close(1008, 'Connect online with a chat-enabled account'); return
            member.attached = True
            self.emit(member, {'type': 'chat_state', 'enabled': bool(member.room)})

            async def receive():
                async for raw in ws:
                    if not isinstance(raw, str) or len(raw) > 1024:
                        return
                    data = json.loads(raw)
                    error = self.publish(member, data.get('text') if isinstance(data, dict) else None)
                    if error:
                        self.emit(member, {'type': 'chat_error', 'text': error})

            async def send():
                while self.allowed(member):
                    try:
                        event = await asyncio.wait_for(member.queue.get(), 1)
                    except asyncio.TimeoutError:
                        continue
                    if not self.allowed(member):
                        return
                    await asyncio.wait_for(ws.send(json.dumps(event)), 2)

            tasks = [asyncio.create_task(fn()) for fn in (receive, send)]
            try:
                done, _ = await asyncio.wait(tasks, return_when=asyncio.FIRST_COMPLETED)
                for task in done:
                    task.result()
            finally:
                for task in tasks:
                    task.cancel()
                await asyncio.gather(*tasks, return_exceptions=True)
        except (ValueError, TypeError, asyncio.TimeoutError, ConnectionClosed):
            pass
        finally:
            if member:
                member.attached = False
                while not member.queue.empty():
                    member.queue.get_nowait()
            await ws.close()
