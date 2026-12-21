"""Independent retail intro coordinates and verified native motion calls."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_sonya_bike import intro,verify,miss,capture,blocked

class NativeBicycle(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')));e=d.get('MK3.EXE');cls.f=Fighter(d.get('SONYA/SONYA.BIN'),e);cls.victims=[Fighter(d.get(n+'/'+n+'.BIN'),e) for n in ('KANO','SUBZERO','SONYA','LKANG')];cls.native=verify(e);d.file.close()
    def test_intro_native_instant_root_changes_precede_each_two_field_sleep(self):
        r=intro(self.f)
        self.assertEqual([f['pose'] for f in r['fields']],[0x2360,0x2360,0x2374,0x2374,0x2388,0x2388])
        self.assertEqual([(f['x'],f['y']) for f in r['fields']],[(4,8),(4,8),(8,16),(8,16),(12,24),(12,24)])
        self.assertEqual([f['no_repell'] for f in r['fields']],[3,0,3,0,3,0])
        self.assertEqual(r['next_cursor'],0x1038)
    def test_intro_facing_only_reverses_native_horizontal_root_adjustment(self):
        r=intro(self.f,True)
        self.assertEqual([(f['x'],f['y']) for f in r['fields']],[(-4,8),(-4,8),(-8,16),(-8,16),(-12,24),(-12,24)])
    def test_first_travel_physics_keeps_intro_root_edits_then_applies_negative_gravity(self):
        r=miss(self.f);a=r['fields'][6];b=r['fields'][7]
        self.assertEqual((a['x'],a['y']),(12*65536,24*65536))
        self.assertEqual((a['vx'],a['vy'],a['gravity']),(0x33333,-0x25666,-0xa333))
        self.assertFalse(a['active']);self.assertTrue(b['active'])
        self.assertEqual((a['pose'],b['collision'],b['pose']),(0x2388,0x2388,0x239c))
    def test_source_ascent_limit_switches_gravity_on_its_last_collision_wake(self):
        for fraction in (0,1,32768,65535):
            r=miss(self.f,fraction);n=r['rise_exit'];a=r['fields'][n];b=r['fields'][n-1]
            self.assertLess(121-(b['y']>>16),163)
            self.assertGreaterEqual(121-(a['y']>>16),163)
            self.assertTrue(a['active']);self.assertFalse(a['no_collision'])
            self.assertEqual(a['gravity'],0x8800)
            self.assertEqual(a['vy'],b['vy']+0x8800)
    def test_miss_flight_returns_directly_without_blocked_path_landing_sleeps(self):
        r=miss(self.f,54321);land=r['landing'];f=r['fields']
        self.assertGreaterEqual(f[land-1]['post_y']>>16,0)
        self.assertEqual(r['terminal_y'],f[land-1]['post_y']&65535)
        self.assertEqual(r['return_wake'],57)
        self.assertEqual(r['return_wake'],land)
        self.assertEqual(len(f),land)
    def test_mirrored_native_miss_reverses_only_horizontal_coordinates(self):
        a=miss(self.f,65535);b=miss(self.f,65535,True)
        self.assertEqual(a['landing'],b['landing'])
        for x,y in zip(a['fields'],b['fields']):
            self.assertEqual((x['x'],x['post_x'],x['y'],x['post_y']),(-y['x'],-y['post_x'],y['y'],y['post_y']))
    def test_capture_does_not_match_until_first_sleep_has_finished(self):
        for v in self.victims:
            r=capture(self.f,v,7,12345,54321);a,b=r['fields'][:2]
            self.assertFalse(a['matched']);self.assertTrue(b['matched'])
            self.assertEqual(a['victim_y'],-(v.ground+3)*65536+54321)
            self.assertEqual(a['victim_post_y']-a['victim_y'],-0x28ccc)
            self.assertEqual(b['victim_x']-b['owner_x'],38*65536)
            self.assertEqual(b['victim_y']-b['owner_y'],-27*65536)
            self.assertEqual(b['victim_y']&65535,b['owner_y']&65535)
    def test_paired_direct_velocity_write_does_not_replace_zero_request(self):
        r=capture(self.f,self.victims[0],7)
        for a in r['fields'][1:-1]:
            self.assertNotEqual(a['victim_direct_vx'],0)
            self.assertEqual(a['victim_request_vx'],0)
            self.assertEqual(a['victim_post_x'],a['victim_x'])
    def test_paired_global_height_cap_and_sixteen_descending_sleeps(self):
        for age in range(7,19):
            for fraction in (0,65535):
                r=capture(self.f,self.victims[0],age,fraction)
                n=r['rise_sleeps'];self.assertLessEqual(n,32)
                if n<32:self.assertGreater(-(r['fields'][n]['owner_y']>>16),190)
                self.assertEqual(r['release_wake']-n,16)
                self.assertEqual([a['wake'] for a in r['fields'] if a['smack']],list(range(1,r['release_wake']+1,7)))
    def test_release_transfer_obeys_independent_victim_visit_order(self):
        a=capture(self.f,self.victims[1],18,65535,54321,owner_first=True)
        b=capture(self.f,self.victims[1],18,65535,54321,owner_first=False)
        self.assertEqual(a['release_wake'],b['release_wake'])
        x,y=a['fields'][-1],b['fields'][-1]
        self.assertEqual(x['victim_post_y']-x['victim_y'],-0x51999+0x8800)
        self.assertEqual(y['victim_post_y']-y['victim_y'],0x6ccc)
        self.assertEqual(x['victim_request_vx'],0x33333);self.assertEqual(y['victim_request_vx'],0)
        self.assertEqual((a['target_release_delay'],b['target_release_delay']),(0,1))
    def test_blocked_bike_clamps_only_integer_y_and_resets_animation_rate(self):
        f=54321;r=blocked(self.f,7,f);entry=miss(self.f,f)['fields'][7]
        self.assertTrue(r['clamped_underground_start'])
        self.assertEqual(r['fields'][0]['y'],entry['y']&65535)
        self.assertEqual(r['fields'][0]['post_y'],(entry['y']&65535)-0x51999+0x6ccc)
        self.assertEqual([a['pose'] for a in r['fields'][:2]],[0x2388,0x239c])
    def test_later_block_preserves_elevated_origin_and_next_native_cursor(self):
        r=blocked(self.f,18,65535);entry=miss(self.f,65535)['fields'][18]
        self.assertFalse(r['clamped_underground_start'])
        self.assertEqual(r['fields'][0]['y'],entry['y'])
        self.assertEqual(r['fields'][0]['pose'],0x23c4)
        self.assertEqual(r['fields'][1]['pose'],0x23d8)
    def test_blocked_flight_has_no_horizontal_drift_and_lands_for_six_fields(self):
        for age in range(7,19):
            r=blocked(self.f,age,32768);rows=r['fields'];land=r['landing']
            self.assertTrue(all(a['post_x']==rows[0]['x'] for a in rows))
            self.assertEqual(r['return_wake']-land,6)
            self.assertEqual(rows[land]['y'],rows[land-1]['post_y']&65535)
            self.assertTrue(all(a['no_collision'] for a in rows[:land]))
            self.assertTrue(all(not a['no_collision'] for a in rows[land:]))
    def test_capture_stop_resets_gravity_and_global_floor_drives_pair_limit(self):
        self.assertEqual(self.native['paired']['gravity'],0)
        self.assertEqual(self.native['travel']['global_height_limit'],163)
        self.assertEqual(self.native['paired']['global_height_limit'],190)
        self.assertEqual(self.native['paired']['next_sleeps'],16)

if __name__=='__main__':unittest.main()
