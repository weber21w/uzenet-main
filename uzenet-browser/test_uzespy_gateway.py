import unittest

import uzespy_gateway as g


class LobbyStreamTests(unittest.TestCase):
    def test_login_skips_beacons_and_splits_frames(self):
        stream = g.LobbyStream()
        data = b'!M\x00\x00' + b'\x36\x00' + bytes(8) + b'\xff\xf0\x03abc\xfe\x38\xf3\x01x'
        events = []
        for byte in data:  # Room output may arrive one byte at a time.
            events += stream.feed(bytes([byte]))
        self.assertEqual(events, [('login', 0), ('frame', 0, b'abc'), ('frame', 3, b'x')])
        self.assertEqual(stream.pending, b'')

    def test_refused_login(self):
        for data in (b'\x7a', b'!X\x00\x00'):
            with self.subTest(data=data), self.assertRaises(g.LoginError):
                g.LobbyStream().feed(data)


class RequestTests(unittest.TestCase):
    def test_chat_and_rooms(self):
        self.assertEqual(g.encode_request({'op': 'chat', 'chan': 2, 'text': '  hi there '}),
                         b'\xf0\x0b\x01\x02\x08hi there')
        self.assertEqual(g.encode_request({'op': 'rooms'}), b'\xf3\x01\x01' + b'\xf3\x03\x20\x01\x00')

    def test_rejections(self):
        bad = [None, [], {'op': 'join', 'id': 1}, {'op': 'chat', 'text': ''},
               {'op': 'chat', 'text': 'x' * 241}, {'op': 'chat', 'text': 'café'},
               {'op': 'chat', 'text': 'a\nb'}, {'op': 'chat', 'chan': 8, 'text': 'x'},
               {'op': 'chat', 'chan': True, 'text': 'x'}, {'op': 'chat', 'chan': '1', 'text': 'x'},
               {'op': 'chat', 'text': 7}]
        for request in bad:
            with self.subTest(request=request), self.assertRaises(ValueError):
                g.encode_request(request)
        self.assertEqual(len(g.encode_request({'op': 'chat', 'text': 'x' * 240})), 2 + 3 + 240)


class DecodeTests(unittest.TestCase):
    def test_chat_line_adds_name_and_cleans_text(self):
        line = g.decode_chat(b'\x81\x01\xe9\x03\x05hi\x07<b', lambda uid: f'user{uid}')
        self.assertEqual(line, {'type': 'chat', 'chan': 1, 'uid': 1001, 'name': 'user1001', 'text': 'hi <b'})
        self.assertIsNone(g.decode_chat(b'\x81\x00\x01\x00\x09short', str))
        self.assertIsNone(g.decode_chat(b'S\x01PERMISSION DENIED', str))

    def test_room_list_spans_frames(self):
        def record(rid, state, slots, players, flags, rom):
            return bytes([rid, state, slots, 2, players, flags]) + rom
        rooms = g.RoomList()
        first = b'\x81\x00\x00\x01\x01' + record(4, 0, 2, 1, 0x18, b'MEGABOMB')
        last = b'\x81\x00\x01\x00\x01' + record(9, 2, 4, 4, 0, b'SFA2\x00\x00\x00\x00')
        self.assertIsNone(rooms.feed(first))
        listing = rooms.feed(last)
        self.assertEqual(listing['source'], 'classic')
        self.assertEqual([r['id'] for r in listing['rooms']], ['r4', 'r9'])
        self.assertEqual(listing['rooms'][0]['flags'], ['late_join', 'public'])
        self.assertEqual(listing['rooms'][0]['rom'], 'MEGABOMB')
        self.assertEqual(listing['rooms'][1]['state'], 'running')
        self.assertEqual(listing['rooms'][1]['rom_hex'], b'SFA2\x00\x00\x00\x00'.hex())
        self.assertEqual(rooms.feed(b'\x81\x00\x00\x00\x00'), {'type': 'rooms', 'source': 'classic', 'rooms': []})
        self.assertEqual(rooms.feed(b'\x81\x04\x00\x00\x00'),
                         {'type': 'rooms_error', 'source': 'classic', 'status': 'denied'})

    def test_relay_list(self):
        rooms = g.RoomList()
        match = bytes(range(1, 9))
        record = match + b'WEBTEST1' + bytes([0, 1, 2, 0])
        listing = rooms.feed(b'\xa0\x01\x00\x00\x00\x00\x01' + record)
        self.assertEqual(listing, {'type': 'rooms', 'source': 'relay', 'rooms': [{
            'id': 'm' + match.hex(), 'kind': 'relay', 'state': 'waiting', 'players': 1, 'slots': 2,
            'bots': 0, 'min': 0, 'flags': [], 'rom_hex': b'WEBTEST1'.hex(), 'rom': 'WEBTEST1'}]})
        self.assertEqual(rooms.feed(b'\xa0\x01\x00\x01\x00\x00\x00'),
                         {'type': 'rooms_error', 'source': 'relay', 'status': 'denied'})
        self.assertIsNone(rooms.feed(b'\xa0\x02\x00\x00\x00\x00\x00'))  # Unknown list version.

    def test_permission_denied(self):
        self.assertTrue(g.permission_denied(b'S\x01PERMISSION DENIED'))
        self.assertFalse(g.permission_denied(b'\x81\x00\x00\x00\x00'))


if __name__ == '__main__':
    unittest.main()
