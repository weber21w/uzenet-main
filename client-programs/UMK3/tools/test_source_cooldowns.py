import unittest
from pathlib import Path
from psx_assets import Disc
from source_cooldowns import verify,elapsed,net_allowed,zoom_allowed


class NativeCooldowns(unittest.TestCase):
    def test_umk3_rules_are_distinguished_from_mk3_inline_handler(self):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
        try:r=verify(d.get('MK3.EXE'))
        finally:d.file.close()
        self.assertEqual((r['net_ticks'],r['supplied_mk3']['check_tsl_timer_parameter']),(80,64))

    def test_net_accepts_both_cooldowns_at_their_exact_threshold(self):
        self.assertFalse(net_allowed(1000,921,0))
        self.assertTrue(net_allowed(1000,920,0))
        self.assertFalse(net_allowed(1000,0,953))
        self.assertTrue(net_allowed(1000,0,952))

    def test_hit_ceiling_and_caught_net_are_independent_rejections(self):
        self.assertTrue(net_allowed(1000,0,0,2))
        self.assertFalse(net_allowed(1000,0,0,3))
        self.assertFalse(net_allowed(1000,0,0,0,True))

    def test_toss_block_cooldown_uses_32_native_ticks(self):
        self.assertFalse(zoom_allowed(1000,969))
        self.assertTrue(zoom_allowed(1000,968))

    def test_word_wrap_and_zero_stamp_sentinel(self):
        self.assertEqual(elapsed(20,65500),56)
        self.assertEqual(elapsed(0,0),0x780)
        self.assertTrue(net_allowed(0,0,0))


if __name__=='__main__':unittest.main()
