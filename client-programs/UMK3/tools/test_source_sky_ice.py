"""Retail sky ice command words, script parts and native fractional fall."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from psx_backgrounds import Arena
from source_sky_ice import verify,actor,projectile

class SkyIce(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
        e=d.get('MK3.EXE');cls.f=Fighter(d.get('SUBZERO/SUBZERO.BIN'),e)
        cls.stages=[(Arena(d,e,i).ceiling,Arena(d,e,i).ground) for i in range(11)];d.file.close()
    def test_commands_retain_distinct_native_windows_and_priority(self):
        r=verify(self.f.executable)['commands']
        self.assertEqual([(x['variant'],x['window_ticks'],x['facing_right']) for x in r],
            [('on',32,[7,9]),('behind',48,[7,8,9]),('front',48,[7,9,8])])
        self.assertTrue(all(x['legal_buttons']==16 for x in r))
    def test_caster_release_and_return_are_separate_from_the_free_object(self):
        a=actor(self.f)
        self.assertEqual(a[:9],[0x2244]*3+[0x2258]*3+[0x226c]*3)
        self.assertEqual(a[9:39],[0x226c]*30)
        self.assertEqual(a[39:],[0x226c]*3+[0x2258]*3+[0x2244]*3)
        self.assertEqual(len(a),48)
    def test_first_fall_picture_is_part_four_not_the_casters_slave_frames(self):
        p=projectile(self.f,0,224)['fields']
        self.assertEqual(p[0]['pose'],0x2374)
        self.assertTrue(all(r['pose']==0x2374 for r in p[:31]))
        self.assertEqual(p[31]['pose'],0x2388)
    def test_eight_sleeps_then_integer_adjust_preserves_fraction(self):
        p=projectile(self.f,0,224,54321)['fields']
        self.assertTrue(all(r['y']==r['post_y']==-367*65536+54321 for r in p[:8]))
        self.assertEqual(p[8]['y'],-150*65536+54321)
        self.assertEqual(p[8]['post_y'],p[8]['y']+0x95999)
        self.assertFalse(p[8]['check']);self.assertTrue(p[9]['check'])
    def test_all_native_arena_ceilings_change_actual_floor_wake(self):
        self.assertEqual([projectile(self.f,c,g)['break_age'] for c,g in self.stages],
            [30,31,24,24,31,30,31,31,30,31,30])
    def test_floor_clamps_integer_only_then_nine_three_sleep_break_pictures(self):
        d=projectile(self.f,0,224,54321);n=d['break_age'];p=d['fields']
        self.assertEqual(p[n]['y']>>16,61);self.assertEqual(p[n]['velocity'],0)
        self.assertEqual(p[n]['y']&65535,(-150*65536+54321+(n-8)*0x95999)&65535)
        self.assertEqual(d['delete']-n,27)
        self.assertEqual([p[n+i*3]['pose'] for i in range(9)],list(range(0x2388,0x2428+1,20)))
    def test_hit_wake_immediately_starts_break_and_slow_descent(self):
        d=projectile(self.f,0,224,12345,hit=12);p=d['fields']
        self.assertEqual((d['break_start'],d['delete']),('contact',39))
        self.assertEqual(p[12]['pose'],0x2388)
        self.assertEqual(p[12]['post_y']-p[12]['y'],0x36666)
        self.assertFalse(any(r['check'] for r in p[13:]))
    def test_contact_has_priority_over_floor_clamp_on_same_wake(self):
        d=projectile(self.f,0,224,hit=31)
        self.assertEqual(d['break_start'],'contact')
        self.assertNotEqual(d['fields'][31]['y']>>16,61)
        self.assertEqual(d['fields'][31]['velocity'],0x36666)

if __name__=='__main__':unittest.main()
