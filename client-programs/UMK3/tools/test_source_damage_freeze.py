import unittest
from source_damage_freeze import damage_points,block_survives,display_damage,freeze_offset

class DamageAndFreeze(unittest.TestCase):
    def test_zero_hit_and_chip_still_take_one_native_point(self):
        for protected in (False,True):self.assertEqual(damage_points(0,protected),1)
    def test_protection_precedes_the_one_point_minimum(self):
        self.assertEqual([damage_points(i,True) for i in (1,2,3,4,7,8,19)],[1,1,1,2,3,4,9])
    def test_quarter_protection_is_distinct_from_half(self):
        self.assertEqual([damage_points(26,s) for s in (0,1,2)],[26,13,6])
    def test_retail_half_instructions(self):
        from source_damage_freeze import verify_retail_half
        from psx_assets import Disc
        from pathlib import Path
        with_path=next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin'))
        d=Disc(with_path)
        try:self.assertEqual(len(verify_retail_half(d.get('MK3.EXE'))),4)
        finally:d.file.close()
    def test_lethal_chip_uses_the_raw_value_not_protected_damage(self):
        self.assertFalse(block_survives(5,5));self.assertTrue(block_survives(6,5))
        self.assertEqual(damage_points(5,True),2)
    def test_zero_chip_can_kill_while_retaining_the_block_branch(self):
        self.assertTrue(block_survives(1,0));self.assertEqual(damage_points(0),1)
    def test_all_native_strengths_retain_an_exact_scaled_remainder(self):
        for d in range(167):
            n,f=display_damage(d);self.assertEqual(n*166+f-83,d*100)
    def test_freeze_shakes_ten_cycles_then_holds_96_fields(self):
        self.assertEqual([freeze_offset(a) for a in range(156)],([3]*3+[0]*3)*10+[0]*96)
        self.assertEqual(freeze_offset(156),0)

if __name__=='__main__':unittest.main()
