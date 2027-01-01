"""Actual supplied Run script loops and MKANI callbacks, not runtime tables."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_run import script,image,fields,audio,RUN_RATES,RUN_FIELDS,RUN_VOICE_BASE,FOOTSTEP_BASE


class NativeRun(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root=Path(__file__).resolve().parents[1];d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')));exe=d.get('MK3.EXE');cls.rules=[]
        for name in ('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3'):
            f=Fighter(d.get(name+'/'+name+'.BIN'),exe);r=script(f)
            assert r['frames']==f.animation(62),'Run command parser disagrees with decoded image order'
            cls.rules.append(r)
        d.file.close()
    def test_run_counts_and_native_loop_targets(self):
        self.assertEqual([len(r['frames']) for r in self.rules],[11,10,11,12,12,6,12,12])
        self.assertEqual([r['loop_start'] for r in self.rules],[0,0,2,0,0,0,0,0])
    def test_callbacks_are_native_footsteps_at_their_cursor_positions(self):
        self.assertEqual([r['footsteps'] for r in self.rules],[[4,9],[3,7],[5,10],[4,9],[3,9],[3],[4,10],[3,9]])
    def test_first_wake_and_character_rates(self):
        for r,rate in zip(self.rules,RUN_RATES):
            self.assertIsNone(image(r,0,rate))
            for wake in range(1,rate+1):self.assertEqual(image(r,wake,rate),r['frames'][0])
            self.assertEqual(image(r,rate+1,rate),r['frames'][1])
    def test_sonya_warmup_is_not_repeated_at_the_loop(self):
        r=self.rules[2]
        self.assertEqual([image(r,1+i*3,3) for i in range(29)],r['frames']+r['frames'][2:]*2)

    def test_source_voice_groups_cover_roster_and_robot_sharing(self):
        a=audio()
        self.assertEqual(a['groups'],[3,4,0,6,5,5,1,5])
        self.assertEqual(a['voices'][a['groups'][2]],'GS_RUN_GIRL')
        self.assertEqual(a['voices'][a['groups'][3]],'GS_RUN_KANG')
        self.assertEqual(a['footsteps'],['RSND_FS1','RSND_FS2','RSND_FS3','RSND_FS4'])

    def test_callback_wakes_include_lead_in_and_loop(self):
        expected=((13,28,46),(10,22,40),(16,31,43),(17,37),(10,28,46),(19,))
        for n,wakes in enumerate(expected):
            rows=fields(self.rules[n],RUN_RATES[n],audio()['groups'][n])
            self.assertEqual(len(rows),RUN_FIELDS)
            self.assertEqual(rows[0],(0x7fff,RUN_VOICE_BASE+audio()['groups'][n]))
            self.assertEqual(tuple(w for w,(_,s) in enumerate(rows) if s==FOOTSTEP_BASE),wakes)
            self.assertEqual(rows[-1][0],image(self.rules[n],49,RUN_RATES[n]))


if __name__=='__main__':unittest.main()
