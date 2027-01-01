import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_combat import check_executable
from source_forming import program
from source_object_flags import SOURCE,function

ROOT=Path(__file__).resolve().parents[1]
class FormingSourceTests(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  cls.disc=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')));exe=cls.disc.get('MK3.EXE');check_executable(exe)
  cls.fighters={n:Fighter(cls.disc.get(n+'/'+n+'.BIN'),exe) for n in ('KANO','SUBZERO','SONYA','LKANG')}
 @classmethod
 def tearDownClass(cls):cls.disc.file.close()
 def test_source_commands_match_roots_and_only_sleep_where_specified(self):
  text=(SOURCE/'MKANI.C').read_text();add=text.split('case ANI_SLADD:',1)[1].split('case ANI_SLANI:',1)[0]
  self.assertIn('match_ani_points(obj,objslave);',add);self.assertIn('insert_object(objslave,&objlst);',add);self.assertNotIn('process_sleep',add)
  slave=text.split('case ANI_SLANI:',1)[1].split('case ANI_SLANI_SLEEP:',1)[0]
  self.assertIn('match_ani_points',slave);self.assertIn('do_next_a9_frame',slave);self.assertNotIn('return(',slave)
  self.assertNotIn('match_ani_points',function('MKANI.C','double_next_a9'))
 def test_kano_six_double_frames_keep_the_single_creation_root(self):
  p=program(self.fighters['KANO'],'knife');self.assertEqual(p['create_fields'],[3]);self.assertEqual(p['match_fields'],[3]);self.assertEqual(p['release'],21)
  self.assertEqual(p['poses'],[None]*3+[pose for pose in self.fighters['KANO'].animation(55) for _ in range(3)])
  source=function('MKZAP.C','do_proj_kano_zap');self.assertLess(source.index('setup_proj_obj(obj);'),source.index('double_mframew(3);'));self.assertLess(source.index('double_mframew(3);'),source.index('create_proj_proc(kano_zap_proc);'))
 def test_forward_ice_uses_five_distinct_precheck_pictures(self):
  p=program(self.fighters['SUBZERO'],'ice');frames=self.fighters['SUBZERO'].animation(36,1)
  self.assertEqual(p['poses'],[None]*9+[v for v in frames[:5] for _ in range(3)]);self.assertEqual(p['release'],24)
  self.assertEqual(function('MKZAP.C','osz_forward_entry').count('ice_collision_check('),5)
 def test_ring_creation_occurs_after_four_actor_sleeps(self):
  p=program(self.fighters['SONYA'],'rings');self.assertEqual(p['poses'],[None]*12+[0x1ec8]*3);self.assertEqual(p['release'],15)
  self.assertIn('mframew(3);',function('MKZAP.C','do_proj_sonya_zap'))
 def test_low_and_air_first_visible_dragon_has_already_advanced(self):
  f=self.fighters['LKANG'];high=program(f,'high');low=program(f,'low');air=program(f,'air')
  self.assertEqual(high['poses'],[None]*12+[p for p in (0x1fac,0x1fc4,0x1fd8,0x1fec) for _ in range(4)])
  for p,start in ((low,12),(air,8)):
   self.assertEqual(p['poses'],[None]*start+[v for v in (0x1fc4,0x1fd8,0x1fec) for _ in range(4)])
   created=next(e for e in p['events'] if e['created']);self.assertEqual(created['created_pose'],0x1fac,'GMO palette comes from the created image, not its first drawable successor')
  source=function('MKZAP.C','lk_prezap');self.assertLess(source.index('do_next_a9_frame(obj);'),source.index('process_sleep(4);'));self.assertLess(source.index('process_sleep(4);'),source.index('local_strike_check_box'))
 def test_sky_ice_replaces_its_slave_after_independent_child_release(self):
  p=program(self.fighters['SUBZERO'],'sky');self.assertEqual(p['create_fields'],[9,21]);self.assertEqual(p['match_fields'],[9,11,13,15,17,19,21,24,27,30,33,36]);self.assertEqual((p['release'],p['delete']),(21,39))
  source=function('MKZAP.C','doice5');self.assertLess(source.index('mframew(2);'),source.index('create_proj_proc(sky_ice_proc);'));self.assertLess(source.index('create_proj_proc(sky_ice_proc);'),source.index('mframew(3);'));self.assertLess(source.index('mframew(3);'),source.index('delete_slave();'))
if __name__=='__main__':unittest.main()
