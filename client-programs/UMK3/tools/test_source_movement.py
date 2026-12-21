import unittest
from source_movement import trajectory,flight,ANGLE_VELOCITY,WALK_Q12,BACK_Q12
from source_extended import FREEZE_TICKS,DISC_FREEZE_TICKS

class NativeMovement(unittest.TestCase):
    def test_gravity_precedes_position_and_retains_overshoot(self):
        path=trajectory()
        self.assertEqual(len(path),40)
        self.assertEqual(path[:3],[-9,-16,-23])
        self.assertEqual(path[18:21],[-81,-81,-81])
        self.assertEqual(path[-2:],[-1,8])
    def test_landing_preserves_fraction_across_repeated_jumps(self):
        fraction=flight()[-1]&65535
        self.assertEqual(fraction,32112)
        self.assertEqual(len(trajectory(fraction)),39)
        self.assertEqual(trajectory(fraction)[0],-8)
    def test_walk_quantizes_the_source_short_before_shifting(self):
        self.assertEqual(tuple(v<<4 for v in WALK_Q12),(183488,170384,157280,163840,170384,170384,157280,170384))
        self.assertEqual(BACK_Q12<<4,117952)
    def test_native_horizontal_fraction_does_not_accumulate_q4_drift(self):
        self.assertEqual(40*ANGLE_VELOCITY//8192,1023)
        self.assertEqual(-40*ANGLE_VELOCITY//8192,-1024)
    def test_umk3_freeze_takes_precedence_over_mk3_disc(self):
        self.assertEqual(FREEZE_TICKS,156)
        self.assertEqual(DISC_FREEZE_TICKS,188)

if __name__=='__main__':unittest.main()
