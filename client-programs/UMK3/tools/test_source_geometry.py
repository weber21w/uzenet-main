"""Independent small examples of the source's integer collision rules."""
import unittest
from source_geometry import multipart_bounds,strike_geometry,world_hurt,intersects

class Geometry(unittest.TestCase):
    def test_transparent_margins_and_all_parts_are_kept(self):
        class Fighter:
            def pieces(self,_):return [(20,30,5,10,None,None),(10,12,-20,-35,None,None)]
        self.assertEqual(multipart_bounds(Fighter(),0),(-5,-10,30,47))
    def test_mirrored_native_bounds(self):
        self.assertEqual(world_hurt((-7,-9,12,30),(100,40),True),(88,31,107,70))
    def test_squeeze_uses_two_shifts_before_viewport_scaling(self):
        self.assertEqual(world_hurt((0,0,15,30),(0,0),squeeze=True),(4,0,11,30))
    def test_source_rounding_is_asymmetric_when_flipped(self):
        self.assertEqual(strike_geometry((74,-9,53,34),1,2,17),(16,-59,-7,42,28,1,2,17))
    def test_touching_edges_collide_but_separated_edges_do_not(self):
        self.assertTrue(intersects((0,0,10,10),(10,10,20,20)))
        self.assertFalse(intersects((0,0,10,10),(11,0,20,10)))
    def test_projectile_offsets_need_more_than_a_signed_byte(self):
        self.assertEqual(strike_geometry((208,16,81,20),1,32,1),
                         (101,-166,13,64,17,1,32,1))

if __name__=='__main__':unittest.main()
