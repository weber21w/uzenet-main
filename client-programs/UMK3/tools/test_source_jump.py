"""Native jump scripts, first-wake animation and source callback order."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_jump import verify,script,poses,callback_wakes,FIELDS

class NativeJump(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  root=Path(__file__).resolve().parents[1];disc=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')));cls.exe=disc.get('MK3.EXE')
  cls.fighters=[Fighter(disc.get(n+'/'+n+'.BIN'),cls.exe) for n in ('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')];disc.file.close()
 def test_source_wakes_floor_order_and_player_events(self):
  r=verify(self.exe);self.assertEqual(r['player_events'],[405,404]);self.assertEqual(r['callback_wakes'],[4,16,28,40]);self.assertTrue(r['human_only']);self.assertTrue(r['air_strike_supersedes_callback'])
 def test_native_script_counts_and_loop_targets(self):
  for f in self.fighters:
   for n,count,loop in [(22,3,None),(26,8,1),(27,8,1)]:
    r=script(f,n);self.assertEqual(len(r['frames']),count);self.assertEqual(r['loop'],loop);self.assertEqual(r['frames'],f.animation(n))
 def test_upright_skips_first_picture_then_holds_at_native_end(self):
  for f in self.fighters:
   frames=f.animation(22);r=poses(f,0,40);self.assertIsNone(r[0]);self.assertEqual(r[1:5],[frames[1]]*4);self.assertEqual(r[5:40],[frames[2]]*35)
 def test_angled_wakes_follow_the_raw_seven_picture_loop(self):
  for f in self.fighters:
   for kind in (1,2):
    frames=f.animation(25+kind);r=poses(f,kind,40)
    self.assertEqual([r[w] for w in range(1,40,3)],frames+frames[1:6])
    for w in range(1,40,3):self.assertEqual(r[w:min(w+3,40)],[r[w]]*min(3,40-w))
 def test_both_fractional_endings_use_native_landing_pictures(self):
  for f in self.fighters:
   for end in (39,40):
    up=poses(f,0,end);self.assertEqual(len(up),FIELDS);self.assertEqual(up[end:end+3],[f.animation(22)[1]]*3);self.assertEqual(up[end+3:],[f.animation(22)[0]]*(FIELDS-end-3))
    for kind in (1,2):self.assertEqual(poses(f,kind,end)[end:],[f.animation(26)[0]]*(FIELDS-end))
 def test_final_callback_precedes_floor_check_only_if_that_wake_occurs(self):
  self.assertEqual(callback_wakes(39),[4,16,28]);self.assertEqual(callback_wakes(40),[4,16,28,40])

if __name__=='__main__':unittest.main()
