import unittest
from unittest.mock import patch, MagicMock
from player_names import default_name, player_name
from adapter import Adapter


class PlayerNamesTests(unittest.TestCase):
    def test_complete_identity_space_is_unique_and_fits(self):
        names = {default_name(uid, seat) for uid in range(65536) for seat in range(4)}
        self.assertEqual(len(names), 65536 * 4)
        self.assertTrue(all(len(n) == 8 and n.startswith('UZE_') for n in names))
        self.assertEqual(default_name(101, 0), 'UZE_00B8')
        self.assertEqual(default_name(101, 0, 13), 'UZENET_0000B8')

    def test_identity_reply_fragmented_and_fallback(self):
        for reply, expected in ((b'\x08AtariFan', 'AtariFan'),
                                (b'\x00' * 9, 'UZE_00B8'),
                                (b'\x08UZE_0001', 'UZE_00B8'),
                                (b'\x09TooLong99', 'UZE_00B8')):
            client = MagicMock()
            client.__enter__.return_value = client
            client.recv.side_effect = [reply[:3], reply[3:]]
            with patch('player_names.socket.socket', return_value=client):
                self.assertEqual(player_name(101, 0), expected)
            client.sendall.assert_called_once_with(b'UZFNAM01\x00e')
        with patch('player_names.socket.socket', side_effect=OSError):
            self.assertEqual(player_name(101, 0), 'UZE_00B8')
            self.assertEqual(player_name(101, 1), 'UZE_00B9')

    def test_session_name_pinned_until_expiry(self):
        adapter = Adapter()
        with patch('adapter.player_name', side_effect=['First', 'Second']) as lookup:
            self.assertEqual(adapter.player_name(101, 0), 'First')
            adapter.clients[(101, 0)] = (0, b'', [])
            self.assertEqual(adapter.player_name(101, 0), 'First')
            self.assertEqual(lookup.call_count, 1)
            adapter.clients.clear()
            self.assertEqual(adapter.player_name(101, 0), 'Second')


if __name__ == '__main__':
    unittest.main()
