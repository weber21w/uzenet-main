"""Independent source invariants for the native ice clone process."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_clone import verify,owner,child,eligible,squeeze,collision,KEEP

class Clone(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root=Path(__file__).resolve().parents[1]
        d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')))
        cls.f=Fighter(d.get('SUBZERO/SUBZERO.BIN'),d.get('MK3.EXE'));d.file.close()
    def test_retail_command_is_air_allowed_down_back_low_punch(self):
        c=verify(self.f.executable)['command']
        self.assertEqual((c['window_ticks'],c['legal_buttons'],c['transfer']),(20,128,1))
        self.assertEqual((c['facing_right'],c['facing_left']),([7,8],[7,9]))
        self.assertEqual(verify(self.f.executable)['sound_events'],dict(create_and_death=201,freeze=202))
    def test_umk3_predicate_keeps_hit_guard_cooldown_and_frozen_exclusion(self):
        for elapsed in [0,255,256,257,1920]:
            for hits in range(4):
                for frozen in [False,True]:
                    self.assertEqual(eligible(elapsed,hits,frozen),elapsed>=256 and hits==0 and not frozen)
        r=verify(self.f.executable)
        self.assertTrue(any('64/42' in s for s in r['retail_differences']))
        self.assertEqual(r['umk3']['collision_fields'],dict(human=42,cpu=32))
    def test_ground_owner_native_flight_and_three_field_landing(self):
        r=owner(self.f)
        self.assertEqual((r['landing'],r['return_field']),(24,27))
        self.assertEqual(r['fields'][0]['pose'],KEEP)
        self.assertEqual([r['fields'][n]['pose'] for n in [1,4,7,10,13,16,19,22]],
            [0x1ac0,0x1aac,0x1a98,0x1a84,0x1a70,0x1a5c,0x1a48,0x1ac0])
        self.assertEqual([r['fields'][n]['pose'] for n in range(24,27)],[0x1a34]*3)
    def test_owner_air_roots_and_subpixels_follow_closed_form_gravity(self):
        for initial in [0,1,624,54321,65535,-1,-65536,-81*65536+12345,5*65536+123]:
            r=owner(self.f,initial);start=initial if initial>>16<=0 else initial&65535
            for row in r['fields'][:r['landing']]:
                n=row['age'];y=start-n*0x51999+0x6ccc*n*(n+1)//2
                self.assertEqual(row['y'],y)
                self.assertEqual(row['post_y'],start-(n+1)*0x51999+0x6ccc*(n+1)*(n+2)//2)
                self.assertEqual(row['vx'],-0x4cccc)
            end=r['fields'][r['landing']-1]['post_y']
            self.assertGreaterEqual(end>>16,0)
            self.assertEqual(r['fields'][-1]['y'],end&65535)
            self.assertTrue(all(x['vy']==x['vx']==0 for x in r['fields'][-3:]))
    def test_first_next_anirate_wake_writes_then_repeats_every_three(self):
        rows=owner(self.f)['fields'];landing=24
        self.assertEqual([x['age'] for x in rows[:landing] if x['write']],list(range(1,24,3)))
        self.assertTrue(rows[landing]['write']);self.assertFalse(rows[landing+1]['write'])
    def test_child_full_roots_drift_ten_fields_relative_to_captured_face(self):
        for face in [False,True]:
            x=123*65536+54321;y=-57*65536+12345;r=child(x,y,face)
            for n in range(10):
                self.assertEqual(r['fields'][n]['x'],x+(1 if face else -1)*3*65536*(n+1))
                self.assertEqual(r['fields'][n]['y'],y)
            self.assertEqual(r['fields'][10]['x'],r['fields'][9]['x'])
            self.assertFalse(any(row['check'] for row in r['fields'][:11]))
    def test_human_cpu_lifetimes_and_last_shake_check(self):
        for cpu,end in [(False,52),(True,42)]:
            r=child(cpu=cpu);rows=r['fields']
            self.assertEqual([x['age'] for x in rows if x['check']],list(range(11,end+37)))
            self.assertEqual((r['death'],r['delete']),(end+36,end+39))
            self.assertEqual(sum(x['death_sound'] for x in rows),1)
    def test_same_wake_collision_precedes_shake_position_change(self):
        rows=child()['fields'];base=-30*65536
        self.assertEqual((rows[52]['check_x'],rows[52]['x']),(base,base+3*65536))
        self.assertEqual((rows[55]['check_x'],rows[55]['x']),(base+3*65536,base))
        self.assertEqual((rows[88]['check_x'],rows[88]['x']),(base,base))
    def test_hit_and_boss_keep_three_death_fields_without_more_checks(self):
        for hit in [11,52,53,55,88]:
            r=child(hit=hit)
            self.assertEqual((r['death'],r['delete'],r['reason']),(hit,hit+3,'contact'))
            self.assertTrue(r['fields'][hit]['check'])
            self.assertFalse(any(x['check'] for x in r['fields'][hit+1:]))
        r=child(boss=True);self.assertEqual((r['death'],r['delete']),(10,13))
        self.assertFalse(any(x['check'] for x in r['fields']))
    def test_integer_close_gap_omits_object_but_not_owner_special(self):
        for gap in range(4):self.assertEqual(child(gap=gap)['fields'],[])
        self.assertEqual(child(gap=4)['delete'],91)
        self.assertEqual(owner(self.f)['return_field'],27)
    def test_both_axes_shrink_separately_before_inclusive_overlap(self):
        self.assertEqual(squeeze((-30,-80,30,0)),(-8,-50,8,-30))
        self.assertTrue(collision((-30,-80,30,0),(8,-30,100,100)))
        self.assertFalse(collision((-30,-80,30,0),(9,-30,100,100)))
        self.assertFalse(collision((-30,-80,30,0),(8,-29,100,100)))
    def test_blocking_and_jade_exclude_even_overlapping_targets(self):
        box=(-30,-80,30,0)
        self.assertTrue(collision(box,box))
        self.assertFalse(collision(box,box,blocking=True))
        self.assertFalse(collision(box,box,jade=True))

if __name__=='__main__':unittest.main()
