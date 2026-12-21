"""Independent instruction, root and process-order invariants for Kano's air slam."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_air_slam import verify,eligible,pair,model,GRAVITY

class AirSlam(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root=Path(__file__).resolve().parents[1];d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')));e=d.get('MK3.EXE')
        cls.f=[Fighter(d.get(f'{n}/{n}.BIN'),e) for n in ('KANO','SUBZERO','SONYA','LKANG')];d.file.close()
    def test_retail_calls_and_animation_remap_are_verified(self):
        r=verify(self.f[0].executable)
        self.assertEqual((r['owner_animation'],r['victim_animation'],r['umk3_victim_animation']),(65,53,61))
        self.assertEqual((r['release'],r['owner_fall_start'],r['damage'],r['no_repell']),(12,22,16,48))
    def test_global_ground_thresholds_and_inclusive_horizontal_vertical_range(self):
        for own in (-134,-133,-132):
            for other in (-155,-154,-153):
                for distance in (63,64,65):
                    self.assertEqual(eligible(own,other,distance),own<=-133 and other<-153 and distance<=64)
        self.assertTrue(eligible(-133,-201,64));self.assertFalse(eligible(-133,-202,64))
        self.assertFalse(eligible(-160,-160,0,boss=True));self.assertFalse(eligible(-160,-160,0,react_flip_kick=True))
    def test_pair_has_three_image_writes_before_twelve_field_release(self):
        for v in self.f:
            rows=pair(self.f[0],v)
            self.assertEqual([r['write'] for r in rows],[n in (0,8,10) for n in range(22)])
            self.assertEqual([n for n,r in enumerate(rows) if r['release']],[12])
            self.assertEqual([sum(r['owner']==p for r in rows[:12]) for p in self.f[0].animation(65)],[8,2,2])
    def test_matched_roots_copy_full_fractions_then_only_integer_offsets_change(self):
        for v in self.f:
            for face in (False,True):
                q=model(self.f[0],v,y=-60*65536+54321,face=face,x=160*65536+12345)
                for n in (0,8,10):
                    row=q['fields'][n];p=pair(self.f[0],v)[n]
                    self.assertEqual(row['victim_x'],(160+(-1 if face else 1)*p['x'])*65536+12345)
                    self.assertEqual(row['victim_y'],(-60+v.ground-self.f[0].ground+p['y'])*65536+54321)
                    self.assertEqual(row['victim_face'],not face)
    def test_owner_stays_suspended_twenty_two_fields_then_gravity_before_position(self):
        for initial in (-16*65536,-60*65536+12345,-81*65536+65535):
            q=model(self.f[0],self.f[1],initial)
            self.assertTrue(all(r['owner_post_y']==initial for r in q['fields'][:22]))
            for n,row in enumerate(q['fields'][22:q['owner_landing']],1):
                self.assertEqual(row['owner_post_y'],initial+n*0x14666+GRAVITY*n*(n+1)//2)
            self.assertEqual(q['owner_end']-q['owner_landing'],6)
            landing=self.f[0].animation(22)
            self.assertEqual([r['owner_pose'] for r in q['fields'][q['owner_landing']:q['owner_end']]],[landing[1]]*3+[landing[0]]*3)
    def test_release_waits_for_victim_visit_and_lands_on_independent_field(self):
        for v in self.f:
            a=model(self.f[0],v,owner_first=True);b=model(self.f[0],v,owner_first=False)
            self.assertFalse(a['fields'][11]['target_physics']);self.assertTrue(a['fields'][12]['target_physics'])
            self.assertFalse(b['fields'][12]['target_physics']);self.assertTrue(b['fields'][13]['target_physics'])
            self.assertEqual(a['first_land']+1,b['first_land']);self.assertEqual(a['second_land']+1,b['second_land'])
            self.assertEqual(a['owner_landing'],b['owner_landing'])
    def test_two_native_flights_retain_ground_fraction_and_damage_only_first_landing(self):
        for v in self.f:
            for frac in (0,12345,65535):
                q=model(self.f[0],v,-60*65536+frac)
                self.assertEqual([r['age'] for r in q['fields'] if r['damage']],[q['first_land']])
                start=q['first_land'];initial=q['fields'][start]['victim_y']
                self.assertLess(initial,65536)
                for n,row in enumerate(q['fields'][start:q['second_land']],1):
                    self.assertEqual(row['victim_post_y'],initial-n*0x51999+GRAVITY*n*(n+1)//2)
                    self.assertEqual(row['victim_vx'],0x26666)
                self.assertEqual(q['fields'][q['second_land']]['victim_y'],q['fields'][q['second_land']-1]['victim_post_y']&65535)
    def test_flight_animation_continues_cursor_and_holds_at_script_end(self):
        from source_throws import frames
        for v in self.f:
            q=model(self.f[0],v);poses=[p for p,_,_ in frames(v,53,1)[0]]
            # First phase writes on wake1,5,...; bounce resets count to1,
            # retaining whichever native frame is next.
            self.assertEqual(q['fields'][13]['victim_pose'],poses[0])
            self.assertEqual(q['fields'][q['second_land']-1]['victim_pose'],poses[-1])

if __name__=='__main__':unittest.main()
