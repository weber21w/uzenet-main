"""Sleep boundaries and actual ANI_FLIP positions from all supported scripts."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_ground import recipes,height_reference

class GroundTransitions(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root=Path(__file__).resolve().parents[1];disc=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')))
        exe=disc.get('MK3.EXE')
        cls.fighters=[Fighter(disc.get(f'{name}/{name}.BIN'),exe) for name in ('KANO','SUBZERO','SONYA','LKANG')]
        cls.rules=[recipes(f,c) for f,c in zip(cls.fighters,(0,4,1,13))];disc.file.close()
    def test_native_floor_table_and_common_bitmap_translation(self):
        r=height_reference(self.fighters,(0,4,1,13))
        self.assertEqual(r['native_offsets'],[120,118,121,116])
        self.assertEqual(r['bitmap_offsets'],[117,115,118,113])
        self.assertEqual(r['global_ground_y'],3)
    def test_character_specific_stance_rates_and_full_script_loops(self):
        self.assertEqual([r[0]['rate'] for r in self.rules],[6,6,6,4])
        self.assertEqual([len(r[0]['frames']) for r in self.rules],[9,10,8,16])
        self.assertEqual([r[0]['loop'] for r in self.rules],[0]*4)
    def test_duck_and_rise_use_all_three_two_field_pictures(self):
        for f,r in zip(self.fighters,self.rules):
            poses=f.animation(4)
            self.assertEqual(r[1]['stream'],[(p,0) for p in poses for _ in range(2)])
            self.assertEqual(r[5]['stream'],[(p,0) for p in reversed(poses) for _ in range(2)])
    def test_standing_block_and_explicit_two_picture_unblock(self):
        for f,r in zip(self.fighters,self.rules):
            poses=f.animation(12)
            self.assertEqual(r[2]['length'],9)
            self.assertEqual(r[6]['stream'],[(p,0) for p in (poses[1],poses[0]) for _ in range(4)])
    def test_duck_block_reverse_keeps_its_three_field_rate(self):
        for f,r in zip(self.fighters,self.rules):
            self.assertEqual(r[3]['length'],9);self.assertEqual(r[7]['length'],9)
            self.assertEqual(r[7]['stream'],[(p,0) for p in reversed(f.animation(6)) for _ in range(3)])
    def test_standing_turn_flips_on_field_four(self):
        for r in self.rules:
            self.assertEqual([flip for _,flip in r[8]['stream']],[0,0,0,0,1,1])
            self.assertEqual(r[8]['stream'][0][0],r[8]['stream'][-1][0])
    def test_sonya_duck_turn_is_two_fields_shorter_and_preserves_caller_vector(self):
        self.assertEqual([r[9]['length'] for r in self.rules],[10,10,8,10])
        for r in self.rules:
            self.assertEqual([flip for _,flip in r[9]['stream'][:5]],[0,0,0,0,1])
            self.assertEqual(r[9]['buttons'],'preserve caller vector (duck live; duck-block disabled)')

if __name__=='__main__':unittest.main()
