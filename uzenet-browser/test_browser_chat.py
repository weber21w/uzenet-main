"""Real local WebSocket chat tests; no accounts or external services needed."""
import asyncio
import json
import time
import unittest
import websockets
from browser_chat import BrowserChat


class Store:
    def __init__(self):
        self.users = {i: {'display_name': 'Player%d' % i, 'status': 'active',
                         'permissions': {'room.use', 'gameplay.use', 'chat.use'}} for i in range(1, 5)}
    def get_user(self, uid):
        return self.users.get(uid)


def ticket(room, peer=0):
    data = bytearray(68)
    data[:4] = b'UNCT'; data[10:18] = room.to_bytes(8, 'little'); data[22] = peer
    return bytes(data)


class ChatTest(unittest.IsolatedAsyncioTestCase):
    async def test_four_players_and_slow_reader(self):
        store = Store(); chat = BrowserChat(store, 'https://example.test')
        members = []
        for i in range(1, 5):
            token = chat.register(store.users[i], {'uid': i, 'exp': time.time()+60})
            chat.bind(token, ticket(42, i - 1))
            member = chat.members[token]; member.attached = True; members.append(member)
        self.assertIsNone(chat.publish(members[0], 'All four'))
        for member in members: self.assertEqual(member.queue.get_nowait()['text'], 'All four')
        for _ in range(33): chat.emit(members[3], {'type': 'chat_message'})
        self.assertFalse(members[3].active)
        self.assertTrue(members[0].active)
        members[0].expires = 0
        self.assertFalse(chat.allowed(members[0]))

    async def test_chat(self):
        store = Store(); chat = BrowserChat(store, 'https://example.test')
        tokens = [chat.register(store.users[i], {'uid': i, 'exp': time.time()+60}) for i in range(1, 4)]
        self.assertIsNone(chat.register(store.users[4], {'uid': 4, 'exp': time.time()+60, 'guest_settings': {}}))
        store.users[4]['permissions'].remove('chat.use')
        self.assertIsNone(chat.register(store.users[4], {'uid': 4, 'exp': time.time()+60}))
        async def handler(ws, path): await chat.handle(ws)
        async with websockets.serve(handler, '127.0.0.1', 0, max_size=1024) as server:
            uri = 'ws://127.0.0.1:%d/browser/chat' % server.sockets[0].getsockname()[1]
            sockets = []
            async def connect(token, origin='https://example.test'):
                ws = await websockets.connect(uri, origin=origin); sockets.append(ws)
                await ws.send(json.dumps({'token': token})); return ws
            async def receive(ws): return json.loads(await asyncio.wait_for(ws.recv(), 3))
            try:
                for token in tokens:
                    ws = await connect(token)
                    self.assertFalse((await receive(ws))['enabled'])
                a, b, outsider = sockets[:3]
                for peer, (token, room) in enumerate(zip(tokens, [10, 10, 20])):
                    chat.bind(token, ticket(room, peer))
                for ws in (a, b, outsider): self.assertTrue((await receive(ws))['enabled'])
                await a.send(json.dumps({'text': '<script>alert(1)</script>', 'name': 'Imposter', 'room': 20}))
                event = await receive(a)
                self.assertEqual(event['name'], 'Player1')
                self.assertEqual(event, await receive(b))
                with self.assertRaises(asyncio.TimeoutError): await asyncio.wait_for(outsider.recv(), .05)
                for text in ('a'*241, 'line\nbreak', ''):
                    await a.send(json.dumps({'text': text}))
                    self.assertEqual((await receive(a))['type'], 'chat_error')
                for _ in range(4):
                    await a.send(json.dumps({'text': 'hello'})); await receive(a); await receive(b)
                await a.send(json.dumps({'text': 'limited'}))
                self.assertIn('wait', (await receive(a))['text'])
                chat.bind(tokens[0])
                self.assertFalse((await receive(a))['enabled'])
                await a.send(json.dumps({'text': 'left'}))
                self.assertEqual((await receive(a))['type'], 'chat_error')
                duplicate = await connect(tokens[1]); await asyncio.wait_for(duplicate.wait_closed(), 3)
                self.assertEqual(duplicate.close_code, 1008)
                self.assertTrue(chat.members[tokens[1]].attached)
                bad = await connect('invalid'); await asyncio.wait_for(bad.wait_closed(), 3)
                self.assertEqual(bad.close_code, 1008)
                store.users[2]['permissions'].remove('chat.use')
                await asyncio.wait_for(b.wait_closed(), 3)
                chat.revoke(tokens[2]); await asyncio.wait_for(outsider.wait_closed(), 3)
                self.assertNotIn(tokens[2], chat.members)
            finally:
                await asyncio.gather(*(ws.close() for ws in sockets))


if __name__ == '__main__': unittest.main()
