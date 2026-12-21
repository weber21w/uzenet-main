"""Retail command/animation data and UMK3 leg-grab process boundaries."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_legs import programs,verify


class NativeLegs(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
        e=d.get('MK3.EXE');cls.f=[Fighter(d.get(n+'/'+n+'.BIN'),e) for n in ('KANO','SUBZERO','SONYA','LKANG')]
        cls.verified=verify(e);cls.data=programs(cls.f);d.file.close()
    def test_native_button_predicate_and_rejected_actions(self):
        self.assertEqual(self.verified['required_buttons'],0x88)
        self.assertEqual(self.verified['rejected_actions'],[0x506,0x600])
    def test_intro_steps_are_native_pixels_before_each_two_field_sleep(self):
        r=self.data['owner']['programs'][0]
        self.assertEqual([a['dx'] for a in r[:10]],[9,0,9,0,9,0,0,0,0,0])
        self.assertEqual([a['pose'] for a in r[:10]],
            [0x22d4,0x22d4,0x22e8,0x22e8,0x22fc,0x22fc,0x2310,0x2324,0x2338,0x234c])
        self.assertEqual([n for n,a in enumerate(r) if a['active']],[10])
    def test_miss_and_block_sleeps_finish_both_retraction_parts(self):
        a,b,_=self.data['owner']['programs']
        self.assertEqual((len(a),10+len(b)),(61,69))
        self.assertTrue(all(x['pose']==0x234c for x in a[10:26]))
        self.assertTrue(all(x['pose']==0x234c for x in b[:24]))
        self.assertEqual(a[-1]['pose'],0x22d4)
    def test_paired_shake_preserves_x_between_initial_match_and_next_animation(self):
        for t in self.data['targets']:
            s=t['stream'];self.assertEqual([r[4] for r in s[:6]],[8,0,0,72,0,0])
            self.assertEqual(s[0][3]-s[3][3],3)
            self.assertEqual([n for n,r in enumerate(s[:46]) if r[4]&8],list(range(0,30,3))+[30,34,38,42])
    def test_independent_release_grounds_before_flight_and_deals_damage_there(self):
        for t in self.data['targets']:
            self.assertEqual((t['release'],t['owner_end'],t['land'],t['getup'],t['victim_end']),(46,56,70,80,102))
            self.assertEqual(t['stream'][46][4],3)
            self.assertEqual([n for n,r in enumerate(t['stream']) if r[4]&2],[46])
            y=t['stream'][46][3]*65536+t['fractions'][46]
            self.assertEqual(y,-0x51999+0x6ccc)
            self.assertEqual(t['damage'],35)


if __name__=='__main__':unittest.main()
