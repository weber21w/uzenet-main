"""Known native bicycle constants, wake boundaries and paired picture counts."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_liu_bike import programs,KEEP,verify

class LiuBicycle(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')));e=d.get('MK3.EXE')
        cls.sources=[Fighter(d.get(n+'/'+n+'.BIN'),e) for n in ('KANO','SUBZERO','SONYA','LKANG')]
        cls.data=programs(cls.sources);d.file.close()
    def test_native_charge_and_strike(self):
        v=verify(self.sources[3].executable)
        self.assertEqual((v['charge_native_ticks'],v['legal_native_buttons']),(128,64))
        self.assertEqual(v['strike'],[66,16,65,42,0x5600,0x1402,1])
    def test_six_callback_sleeps_then_first_strike(self):
        r=self.data['programs'][0]['fields']
        self.assertEqual([n for n in range(9) if r[n]['active']],[7,8])
        self.assertEqual((r[0]['y'],r[0]['post_y']),(0,-0x2d0cd))
        self.assertEqual(r[0]['pose'],KEEP)
        self.assertEqual([x['pose'] for x in r[1:6]],[0x2370]*4+[0x2384])
        self.assertEqual(r[5]['collision'],0x2370)
    def test_floor_crossing_retains_last_callback_before_direct_return(self):
        r=self.data['programs'][0]['fields']
        for fraction,wake in ((0,37),(65535,36)):
            self.assertLess(r[wake-1]['y']+fraction,0)
            self.assertGreaterEqual((r[wake]['y']+fraction)>>16,0)
            self.assertTrue(r[wake]['active'])
            self.assertEqual(r[wake]['collision'],0x23ac)
        self.assertTrue(self.data['programs'][0]['flags']&64)
    def test_block_flight_uses_native_velocity_and_six_landing_sleeps(self):
        p=self.data['programs'][1];r=p['fields']
        self.assertEqual((r[0]['vx'],r[0]['post_y']),(-0xcccc,-0x4099a))
        self.assertEqual(len(r)-p['landing'],6)
        self.assertFalse(any(x.get('active') for x in r))
    def test_capture_initial_sleep_then48_rate3_loop(self):
        r=self.data['programs'][2]['fields']
        self.assertEqual(r[0]['pose'],KEEP)
        self.assertEqual([r[n]['pose'] for n in (1,4,7,46,48,49,50)],[0x2370,0x2384,0x2398,0x2370,0x2370,0x2370,0x2384])
        self.assertTrue(all(x['post_y']==0 and x['vx']==0x40000 for x in r[:49]))
        self.assertEqual([n for n in range(4) if r[n].get('no_repell')],[2,3])
        self.assertEqual(r[49]['vx'],0)
    def test_victim_stumble_part2_loops_and_smack_every8_sleeps(self):
        for j,rows in enumerate(self.data['targets']):
            self.assertEqual([n for n,r in enumerate(rows) if r['smack']],[8,16,24,32,40,48])
            self.assertEqual([n for n,r in enumerate(rows) if r['release']],[49])
            self.assertEqual(rows[0]['pose'],0x7fff)
            cycle=self.sources[j].animation(32,part=1)
            self.assertEqual(rows[1]['pose'],cycle[0])
            self.assertEqual(rows[48]['pose'],cycle[1 if j==3 else 3])

if __name__=='__main__':unittest.main()
