import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_cyrax_body import verify,owner_program,VY,GRAVITY
from source_throws import recipes,KEEP,MATCH,WRITE

class CyraxBody(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
        cls.exe=d.get('MK3.EXE');cls.owner=Fighter(d.get('ROBO2/ROBO2.BIN'),cls.exe)
        cls.targets=[Fighter(d.get(f'{n}/{n}.BIN'),cls.exe) for n in ('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')];d.file.close()
    def test_retail_physics_and_umk3_changes_have_separate_evidence(self):
        v=verify(self.exe)
        self.assertEqual(v['gravity'],0x1a000*85//100)
        self.assertEqual((v['raw_damage'],v['protected_damage'],v['supplied_mk3']['raw_damage']),(26,13,32))
        self.assertFalse(v['supplied_mk3']['backup'])
    def test_grab_rounds_each_native_adjust_before_adding(self):
        r=owner_program(self.owner)['rows'];self.assertEqual([x['dx'] for x in r[:13]],[4,0,0,4,0,0,4,0,0,0,0,0,0])
    def test_every_fraction_retains_native_motion_and_same_landing_wake(self):
        for fraction in (0,1,11111,32768,63001,65535):
            p=owner_program(self.owner,fraction);self.assertEqual((p['release'],p['backup'],p['owner_end']),(43,57,63))
            for age,r in enumerate(p['rows'][13:43],13):
                n=age-12
                self.assertEqual(r['pre_y'],fraction+(n-1)*VY+(n-1)*n//2*GRAVITY)
                self.assertEqual(r['post_y'],fraction+n*VY+n*(n+1)//2*GRAVITY)
                self.assertEqual(r['copied_vy'],VY+(n-1)*GRAVITY)
            self.assertGreaterEqual(p['rows'][42]['post_y']>>16,13)
            self.assertLess(p['rows'][41]['post_y']>>16,13)
            self.assertTrue(all(r['post_y']==p['rows'][42]['post_y'] for r in p['rows'][43:57]))
            self.assertTrue(all(r['post_y']==fraction for r in p['rows'][57:]))
    def test_pair_roots_are_written_only_after_sleep_at_four_field_rate(self):
        for t in self.targets:
            r=recipes(self.owner,t,5)
            self.assertEqual([i for i,q in enumerate(r['stream'][:43]) if q[-1]&WRITE],[14,18,22,26,30,34,38])
            self.assertEqual([i for i,q in enumerate(r['stream'][:43]) if q[-1]&MATCH],[14,18,22,26,30,34,38])
            self.assertTrue(all(q[2]==KEEP for q in r['stream'][:14]))
            self.assertEqual(r['stream'][13][0],self.owner.animation(35)[-1])
    def test_umk3_backup_reverses_three_duck_pictures_with_two_sleeps(self):
        r=owner_program(self.owner)['rows']
        self.assertEqual([q['pose'] for q in r[57:]], [p for p in reversed(self.owner.animation(4)) for _ in range(2)])

if __name__=='__main__':unittest.main()
