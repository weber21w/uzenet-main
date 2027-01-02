"""Memory safety and exact bytes for prospective embedded victim voices."""
import unittest
from frame_tail_audio import FRAME_BYTES, REGIONS, place
from source_wasted_audio import audio, VOICE_BASE


class FrameTailAudio(unittest.TestCase):
    def test_source_groups_include_robot_wasted_voices_and_omit_unplayed_group(self):
        rule = audio()
        self.assertEqual(VOICE_BASE, 109)
        self.assertEqual(rule['groups'], [3, 4, 0, 6, 5, 5, 1, 5])
        self.assertEqual(rule['reachable'], [0, 1, 2, 3, 6, 7, 8, 9, 10, 11, 12, 13])
        self.assertEqual(rule['voices'][10:12], ['GS_WST_ROBO1', 'GS_WST_ROBO2'])

    def test_whole_clips_deduplication_and_backfilled_gap_keep_exact_disk_bytes(self):
        encoded = [b'\x01\x02' * 25178, b'\x03\x04' * 4284,
                   b'\x05\x06' * 2470, b'\x03\x04' * 4284, b'']
        records = [dict(kind='sfx', bytes=len(data)) for data in encoded]
        disk_start = 1517128
        payload, regions = place(records, encoded, range(len(encoded)), disk_start)
        self.assertEqual([r['bytes'] for r in regions], [55296, 8568])
        self.assertEqual(len(payload), 63864)
        self.assertEqual(records[1]['offset'], records[3]['offset'])
        self.assertEqual(records[1]['disk_offset'], records[3]['disk_offset'])
        self.assertEqual(records[3]['shared_with'], 1)
        self.assertEqual(records[4]['offset'], 0)
        for record, data in zip(records, encoded):
            if not data:
                continue
            offset = record['disk_offset'] - disk_start
            self.assertEqual(payload[offset:offset + len(data)], data)
            self.assertTrue(any(start <= record['offset'] and record['offset'] + len(data) <= end
                                for start, end in REGIONS))
            self.assertGreaterEqual(record['offset'] & 65535, FRAME_BYTES)
            self.assertLessEqual((record['offset'] & 65535) + len(data), 65536)

    def test_oversized_clip_cannot_overwrite_a_framebuffer_head(self):
        encoded = [bytes(65536 - FRAME_BYTES + 2)]
        with self.assertRaisesRegex(ValueError, 'exceed unused framebuffer tails'):
            place([dict(kind='sfx', bytes=len(encoded[0]))], encoded, [0], 0)


if __name__ == '__main__':
    unittest.main()
