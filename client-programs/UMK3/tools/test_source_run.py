"""Actual supplied Run script loops and MKANI callbacks, not runtime tables."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_run import script,image,RUN_RATES


class NativeRun(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root=Path(__file__).resolve().parents[1];d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')));exe=d.get('MK3.EXE');cls.rules=[]
        for name in ('KANO','SUBZERO','SONYA','LKANG'):
            f=Fighter(d.get(name+'/'+name+'.BIN'),exe);r=script(f)
            assert r['frames']==f.animation(62),'Run command parser disagrees with decoded image order'
            cls.rules.append(r)
        d.file.close()
    def test_run_counts_and_native_loop_targets(self):
        self.assertEqual([len(r['frames']) for r in self.rules],[11,10,11,12])
        self.assertEqual([r['loop_start'] for r in self.rules],[0,0,2,0])
    def test_callbacks_are_native_footsteps_at_their_cursor_positions(self):
        self.assertEqual([r['footsteps'] for r in self.rules],[[4,9],[3,7],[5,10],[4,9]])
    def test_first_wake_and_character_rates(self):
        for r,rate in zip(self.rules,RUN_RATES):
            self.assertIsNone(image(r,0,rate))
            for wake in range(1,rate+1):self.assertEqual(image(r,wake,rate),r['frames'][0])
            self.assertEqual(image(r,rate+1,rate),r['frames'][1])
    def test_sonya_warmup_is_not_repeated_at_the_loop(self):
        r=self.rules[2]
        self.assertEqual([image(r,1+i*3,3) for i in range(29)],r['frames']+r['frames'][2:]*2)


if __name__=='__main__':unittest.main()
