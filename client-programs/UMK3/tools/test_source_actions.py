"""Known source call arguments and process boundaries, independently asserted."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_actions import verify,recipes,ACTIVE,END,LAND_UP,LAND_ANGLE

ROOT=Path(__file__).resolve().parents[1]

class NativeActions(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')));exe=d.get('MK3.EXE')
        cls.verified=verify(exe)
        cls.actions=[recipes(Fighter(d.get(n+'/'+n+'.BIN'),exe),s) for n,s in [('KANO',1),('SUBZERO',2),('SONYA',3),('LKANG',5)]]
        d.file.close()
    def test_vertical_velocity_flag_distinguishes_flight_entry_and_stopped_contact(self):
        for a in self.actions:
            for index in a['air']:
                p=a['programs'][index]
                self.assertEqual(p['vertical_velocity'][:9],[False]*9) # stop_me, then flight_call starts vy=0
                self.assertTrue(p['vertical_velocity'][9])
        kano,sub,sonya,liu=self.actions
        self.assertFalse(any(kano['programs'][0]['vertical_velocity']))
        self.assertTrue(kano['programs'][kano['hit']]['vertical_velocity'][0])
        self.assertFalse(any(sub['programs'][0]['vertical_velocity']))
        self.assertTrue(sonya['programs'][0]['vertical_velocity'][0])
        self.assertTrue(liu['programs'][0]['vertical_velocity'][0])

    def test_actual_executable_air_calls(self):
        self.assertEqual(self.verified['air_checks'],[15,16,16,15])
    def test_ball_six_field_exclusion_and_native_root(self):
        rows=self.actions[0]['programs'][0]['stream']
        self.assertEqual([i for i,r in enumerate(rows) if r[3]&ACTIVE],list(range(7,27)))
        self.assertEqual(sum(r[1] for r in rows),26*64)
        self.assertTrue(all(r[2]==13 for r in rows))
        self.assertTrue(rows[-1][3]&END)
    def test_ball_hit_and_block_recoil_differ(self):
        a=self.actions[0]
        self.assertEqual(a['programs'][a['hit']]['stream'][1][1],-32)
        self.assertEqual(a['programs'][a['block']]['stream'][0][1],-7)
        self.assertEqual(a['programs'][a['block']]['stream'][1][1],-6)
    def test_slide_windows_and_full_miss_recovery(self):
        rows=self.actions[1]['programs'][0]['stream']
        self.assertEqual([i for i,r in enumerate(rows) if r[3]&ACTIVE],list(range(9,29)))
        self.assertEqual(len(rows)-1,58)
        self.assertEqual(sum(r[1] for r in rows),28*0x66666//8192)
    def test_square_rises_before_its_horizontal_checks(self):
        rows=self.actions[2]['programs'][0]['stream']
        self.assertEqual([i for i,r in enumerate(rows) if r[3]&ACTIVE],list(range(9,35)))
        self.assertTrue(all(r[1]==0 for r in rows[:8]))
        self.assertEqual(rows[8][1],64)
        self.assertTrue(all(r[2]==-82 for r in rows[9:35]))
    def test_flying_kick_depends_on_starting_distance(self):
        programs=self.actions[3]['programs']
        self.assertEqual([i for i,r in enumerate(programs[0]['stream']) if r[3]&ACTIVE],[])
        self.assertEqual([i for i,r in enumerate(programs[7]['stream']) if r[3]&ACTIVE],[8])
        self.assertEqual([i for i,r in enumerate(programs[26]['stream']) if r[3]&ACTIVE],list(range(8,28)))
    def test_air_extension_finishes_at_field_seven(self):
        for a in self.actions:
            self.assertEqual([x['start'] for x in a['air_data']],[7]*4)
    def test_air_contact_keeps_eight_field_pause(self):
        for a in self.actions:
            for kind,index in enumerate(a['air']):
                rows=a['programs'][index]['stream']
                self.assertTrue(all(r[1:]==(0,0,0) for r in rows[:8]))
                self.assertEqual(rows[10][2],2 if kind<2 else 1)
    def test_contact_landings_use_native_allow_moves(self):
        for a in self.actions:
            for kind,index in enumerate(a['air']):
                program=a['programs'][index]
                self.assertEqual(program['flags']&6,LAND_UP if kind<2 else LAND_ANGLE)
                self.assertEqual(program['length']-program['landing']-1,6 if kind<2 else 3)
    def test_only_source_jump_landing_specials_enable_control(self):
        for slot,a in enumerate(self.actions):
            for p in a['programs']:
                if p['name'].startswith('air-contact'):continue
                allowed=p['name'] in ('ball-hit','ball-block','square-miss','square-contact')
                self.assertEqual(bool(p['flags']&LAND_UP),allowed,(slot,p['name']))
                self.assertEqual(p['flags']&LAND_ANGLE,0)
    def test_first_and_terminal_ball_slide_physical_steps(self):
        ball,slide=[a['programs'][0] for a in self.actions[:2]]
        self.assertEqual(ball['velocities'],[0x80000]*26+[0])
        self.assertEqual(slide['velocities'][:29],[0x66666]*28+[0])
        self.assertEqual(ball['post_y'][-1],0)
        self.assertEqual(ball['stream'][-1][2],13) # last scan still uses lowered root
    def test_flight_integrates_gravity_on_entry_after_the_collision_root(self):
        a=self.actions[0];p=a['programs'][a['hit']]
        self.assertEqual(p['velocities'][0],-0x40000)
        self.assertEqual(p['stream'][0][2],0)
        self.assertEqual(p['post_y'][0],-0x6cccc+0x5199)
        self.assertEqual(p['post_y'][1],2*(-0x6cccc)+3*0x5199)
    def test_last_slide_contact_step_is_stopped_before_mandatory_wait(self):
        a=self.actions[1];p=a['programs'][a['hit']]
        self.assertEqual(p['velocities'][:5],[0x33333]*3+[0,0])
        self.assertEqual(p['stream'][3][3],4)
    def test_scan_before_animation_retains_prior_picture_on_hit(self):
        for a in (self.actions[0],self.actions[3]):
            p=a['programs'][0 if a is self.actions[0] else 26]
            self.assertEqual(p['collision_poses'][1],0xfff)
            for age in range(2,8):self.assertEqual(p['collision_poses'][age],p['stream'][age-1][0])
        p=self.actions[1]['programs'][0]
        self.assertEqual(p['collision_poses'],[r[0] for r in p['stream']])
    def test_native_gap_and_physics_overshoot_have_all31_liu_travel_programs(self):
        p=self.actions[3]['programs'][:31]
        self.assertEqual([r['name'] for r in p],['flying-miss-%d'%n for n in range(1,32)])
        self.assertEqual(p[-1]['post_y'][0],-(0x1b3333//31))
    def test_square_changes_to_fall_after_its_last_scan(self):
        p=self.actions[2]['programs'][0]
        self.assertEqual(p['post_y'][0],-0xa3333)
        self.assertEqual(p['velocities'][8:35],[0x80000]*26+[0])
        self.assertEqual(p['stream'][34][3],ACTIVE)
        self.assertNotEqual(p['collision_poses'][34],p['stream'][34][0])
        self.assertEqual(p['post_y'][34],-8*0xa3333+0x1b333+0x6ccc)
    def test_ball_recoil_keeps_native_cursor_instead_of_restarting_roll(self):
        a=self.actions[0]
        for kind in ('hit','block'):
            p=a['programs'][a[kind]];count=len(p['phase_ring'])
            self.assertEqual(count,7)
            self.assertIsNone(p['phase_indices'][0])
            self.assertEqual(p['phase_indices'][1:8],[0,0,1,1,2,2,3])
            self.assertTrue(all(n is None for n in p['phase_indices'][p['landing']:]))

if __name__=='__main__':unittest.main()
