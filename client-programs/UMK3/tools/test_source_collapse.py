"""Native collapse picture cadence, permanent floor state and artwork offsets."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_collapse import verify,recipe

class Collapse(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
        e=d.get('MK3.EXE');cls.verified=verify(e)
        cls.f=[Fighter(d.get(n+'/'+n+'.BIN'),e) for n in ('KANO','SUBZERO','SONYA','LKANG')]
        cls.r=[recipe(f,i) for i,f in enumerate(cls.f)];d.file.close()
    def test_native_process_and_instruction_guards(self):
        self.assertEqual(self.verified['entry'],'0x8007609c')
        self.assertTrue(self.verified['noedge'] and self.verified['clear_shadow'])
    def test_four_sleeps_per_thud_picture(self):
        for f,r in zip(self.f,self.r):
            self.assertEqual([p for p,_,_ in r['stream'][:-1]],[p for p in f.animation(63) for _ in range(4)])
    def test_floor_is_last_part2_kdown_and_never_gets_up(self):
        for f,r in zip(self.f,self.r):
            self.assertEqual(r['stream'][-1][0],f.animation(30,part=1)[-1])
            self.assertEqual(r['getup'],r['length'])
            self.assertEqual(r['floor'],r['length']-1)
    def test_fraction_preserving_offsets_occur_only_on_last_record(self):
        for r in self.r:
            self.assertTrue(all(v==(0,0) for v in r['motion'][:-1]))
            self.assertEqual(r['motion'][-1],tuple(v*65536 for v in r['adjust']))
        self.assertEqual([r['floor'] for r in self.r],[24,24,24,28])

if __name__=='__main__':unittest.main()
