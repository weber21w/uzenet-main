import unittest
from source_object_offsets import verify,offset_root,rebase_flight


class ObjectOffsets(unittest.TestCase):
    def test_source_distinguishes_full_initial_match_and_integer_offset(self):
        self.assertIn('target fractions',verify()['distinction'])
    def test_independent_fractions_survive_both_axis_offsets(self):
        for high in (-1200,-2,0,239):
            for low in (0,1,0x1234,0xabcd,65535):
                owner=high*65536+12345;target=-40*65536+low
                self.assertEqual(offset_root(owner,target,70,80),(high+56)*65536+low)
                self.assertEqual(offset_root(owner,target,-40,85),(high-34)*65536+low)
    def test_current_victim_facing_controls_x_offset(self):
        owner=100*65536+12345;target=160*65536+54321
        self.assertEqual(offset_root(owner,target,70,80,False),156*65536+54321)
        self.assertEqual(offset_root(owner,target,70,80,True),44*65536+54321)
    def test_negative_offsets_truncate_toward_zero_before_reflection(self):
        self.assertEqual(offset_root(0,17,-71,80),-56*65536+17)
        self.assertEqual(offset_root(0,17,-71,80,True),56*65536+17)
    def test_rebased_flight_continues_its_original_velocity_and_gravity(self):
        origin=-60*65536+12345;age=7;v=-0x51999;g=0x6ccc
        position=lambda n:origin+n*v+g*n*(n+1)//2
        before=position(age);after=offset_root(-90*65536,before,17,85)
        new_origin=rebase_flight(origin,before,after)
        for n in range(1,5):
            expected=after+n*(v+age*g)+g*n*(n+1)//2
            self.assertEqual(new_origin+(age+n)*v+g*(age+n)*(age+n+1)//2,expected)

if __name__=='__main__':unittest.main()
