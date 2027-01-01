import unittest
from pathlib import Path
from psx_assets import Disc
from source_robo_pursuit import Pursuit,steering,verify,GRAVITY


class RoboPursuit(unittest.TestCase):
    def test_native_source_entry_and_loop(self):
        root=Path(__file__).resolve().parents[1]
        d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')))
        try:self.assertEqual(verify(d.get('MK3.EXE'))['first_steering_wake'],4)
        finally:d.file.close()

    def test_signed_divide_before_multiply_and_ignore_fractional_roots(self):
        for sign in (-1,1):
            self.assertEqual(steering((12345,54321),(sign*64*65536+12345,-80*65536+54321)),
                             (sign*(64*65536//112)*12,-(80*65536//112)*12))
        self.assertEqual(steering((12345,54321),(54321,12345)),(0,0))

    def test_three_sleeps_before_first_pc_sleep_and_steering(self):
        p=Pursuit(0,0)
        rows=[p.visit((100*65536,-100*65536),True) for _ in range(5)]
        self.assertEqual([r['post'] for r in rows[:4]],[(0,0)]*4)
        self.assertEqual([r['lp_enabled'] for r in rows[:4]],[False,False,False,True])
        self.assertEqual([r['picture_index'] for r in rows],[0,0,0,0,1])
        self.assertNotEqual(rows[-1]['vx'],0)

    def test_six_close_wakes_then_first_gravity_step(self):
        p=Pursuit(0,-60*65536+12345)
        for age in range(10):
            row=p.visit((p.x,p.y),True)
        self.assertEqual(row['cancel'],9)
        self.assertEqual(row['vy'],GRAVITY)
        self.assertEqual(row['picture_index'],3)

    def test_distant_wakes_do_not_use_close_counter(self):
        p=Pursuit(0,0)
        for _ in range(30):p.visit((p.x+56*65536,-100*65536),True)
        self.assertEqual(p.close,6)
        self.assertIsNone(p.cancel)

    def test_grounded_target_cancels_only_after_first_pursuit_sleep(self):
        p=Pursuit(0,-60*65536)
        for _ in range(5):row=p.visit((100*65536,0),False)
        self.assertEqual(row['cancel'],4)
        self.assertGreater(row['vy'],GRAVITY)


if __name__=='__main__':unittest.main()
