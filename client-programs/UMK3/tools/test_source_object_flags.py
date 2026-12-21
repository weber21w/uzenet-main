import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_object_flags import verify,function
from source_sonya_bike import miss


class ObjectFlags(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root=Path(__file__).resolve().parents[1];d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')))
        cls.exe=d.get('MK3.EXE');cls.sonya=Fighter(d.get('SONYA/SONYA.BIN'),cls.exe);d.file.close()
    def test_retail_bit_set_clear_and_takeover_call(self):
        self.assertEqual(verify(self.exe)['object_mask'],0x100)
    def test_air_slam_has_no_reaction_chores_before_either_flight(self):
        body=function('MKSLAM.C','air_slamed_by_kano')
        self.assertEqual(body.count('flight('),2)
        self.assertNotIn('reaction_start_chores',body)
        self.assertLess(body.index('damage_to_me'),body.rindex('flight('))
    def test_ko_stay_down_precedes_flag_clearing_at_getup(self):
        body=function('MKREACT.C','gup2')
        self.assertLess(body.index('check_stay_down();'),body.index('back_to_normal();'))
    def test_capture_fixture_is_eligible_on_both_visits_before_miss_clear(self):
        rows=miss(self.sonya)['fields'];age=next(n for n,r in enumerate(rows) if r['no_collision'] and 3+self.sonya.ground-(r['post_y']>>16)>156)
        self.assertEqual(age,16)
        self.assertTrue(rows[age+1]['no_collision'])
        self.assertFalse(rows[age+2]['no_collision'])
        self.assertLessEqual(60+abs(rows[age+1]['vx'])//65536,64)

if __name__=='__main__':unittest.main()
