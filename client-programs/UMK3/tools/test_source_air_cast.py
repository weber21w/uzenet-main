"""Retail air-dragon actor/SLANI sleeps and native drop constants."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_air_cast import programs,verify
from source_casts import actor_events
from source_geometry import multipart_bounds

class AirFireball(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')));e=d.get('MK3.EXE');cls.f=Fighter(d.get('LKANG/LKANG.BIN'),e);cls.data=programs(cls.f);d.file.close()
    def test_high_command_allows_air_transfer(self):
        v=verify(self.f.executable)
        self.assertEqual(v['transfer'],1)
        self.assertEqual((v['release'],v['slave_offset']),(20,[32,-34]))
    def test_air_actor_startup_does_not_sleep_for_slave_commands(self):
        self.assertEqual(actor_events(self.f,0,2,66),[(0x2320,2),(0x2334,2),(0x2348,2),(0x235c,2)])
        self.assertEqual(actor_events(self.f,1,4,66),[(0x235c,4)]*3)
    def test_air_recovery_retracts_in_six_fields_before_drop(self):
        r=self.data['programs'][0]['fields']
        self.assertEqual([x['pose'] for x in r[20:26]],[0x2348]*2+[0x2334]*2+[0x2320]*2)
        self.assertEqual(self.data['drop'],26)
        self.assertTrue(all(x['y']==x['post_y']==0 for x in r[:26]))
    def test_drop_assigns_velocity_then_gravity_before_first_physics(self):
        r=self.data['programs'][0]['fields'];a=r[26];b=r[27]
        self.assertEqual((a['y'],a['post_y']),(0,0x1b332))
        self.assertEqual(b['post_y']-b['y'],0x21ffe)
        self.assertTrue(a['vertical']);self.assertFalse(a['fall']);self.assertTrue(b['fall'])
        self.assertEqual(a['pose'],0x2320)
    def test_integer_floor_after_velocity_stop_uses_tall_grounded_post_branch(self):
        last=0x235c;top=multipart_bounds(self.f,last)[1]
        self.assertEqual(3+self.f.ground-top,145)
        r=self.data['programs'][1]['fields']
        self.assertEqual(len(r),44)
        self.assertEqual([x['pose'] for x in r[20:36]],[last]*16)
        self.assertEqual([x['pose'] for x in r[36:]],[8068]*4+[8048]*4)
    def test_native_drop_uses_shared_six_sleep_landing(self):
        p=self.data['programs'][0]
        self.assertEqual(p['flags'],3)
        self.assertEqual(len(p['fields'])-p['landing'],6)
        self.assertTrue(all(x['y']==x['post_y']==0 for x in p['fields'][p['landing']:]))

if __name__=='__main__':unittest.main()
