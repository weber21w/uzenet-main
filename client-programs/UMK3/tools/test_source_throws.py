"""Source call boundaries and paired throw geometry, independent known values."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_throws import frames,recipes,KEEP,DAMAGE,FLIGHT,MATCH,WRITE

class NativeThrows(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
        exe=d.get('MK3.EXE')
        cls.f=[Fighter(d.get(n+'/'+n+'.BIN'),exe) for n in ('KANO','SUBZERO','SONYA','LKANG')]
        cls.p=[[recipes(a,v,i) for v in cls.f] for i,a in enumerate(cls.f)]
        d.file.close()
    def test_grab_and_release_sleep_boundaries(self):
        self.assertEqual([r[0]['release'] for r in self.p],[21,37,26,24])
        self.assertEqual([r[0]['owner_end'] for r in self.p],[45,54,58,49])
    def test_paired_image_writes_are_events_not_persistent_pose_ids(self):
        # Kano's three double_next_a9 calls, separated by four sleeps.
        # The held image remains present in every sleep row, but only the
        # calls are allowed to overwrite an independent victim process.
        r=self.p[0][0]
        self.assertEqual([n for n,row in enumerate(r['stream'][:r['release']]) if row[-1]&WRITE],[9,13,17])
        self.assertTrue(all(row[2]!=KEEP for row in r['stream'][9:r['release']]))
    def test_victim_keeps_pose_until_first_paired_image(self):
        for i,row in enumerate(self.p):
            start=9 if i<2 else 6
            for p in row:
                self.assertTrue(all(r[2]==KEEP and r[4]==32767 for r in p['stream'][:start]))
                self.assertNotEqual(p['stream'][start][2],KEEP)
    def test_offset_xy_scales_each_signed_axis_before_position(self):
        seq,flip=frames(self.f[0],38,0)
        self.assertEqual(seq[0][2],(-45,-13))
        self.assertEqual(self.p[0][0]['stream'][9][4:6],(360,-13))
        self.assertEqual(flip,0)
    def test_subzero_paired_animation_changes_victim_facing(self):
        p=self.p[1][0]
        self.assertEqual(p['stream'][9][3],1)
        self.assertEqual(p['stream'][17][3],0)
        self.assertEqual([r[:-1] for r in p['stream'][9:17]],[p['stream'][9][:-1]]*8)
        self.assertEqual([n for n in range(9,17) if p['stream'][n][-1]&MATCH],[9])
    def test_subzero_moves_behind_victim_after_the_eight_field_hold(self):
        p=self.p[1][0]['stream']
        self.assertFalse(p[16][-1]&4)
        self.assertTrue(p[17][-1]&4)
    def test_damage_is_on_native_landing_not_grab_or_release(self):
        for i,row in enumerate(self.p):
            for p in row:
                self.assertEqual([n for n,r in enumerate(p['stream']) if r[-1]&DAMAGE],[p['land']])
                self.assertEqual(p['damage'],25 if i==1 else 24)
                self.assertTrue(all(r[-1]&FLIGHT for r in p['stream'][p['release']:p['land']]))
    def test_victim_ground_offsets_change_flight_length(self):
        self.assertEqual([p['land'] for p in self.p[0]],[43,38,41,42])
        self.assertEqual([p['land'] for p in self.p[1]],[66,65,66,65])
    def test_takeover_overrides_the_initial_repell_request(self):
        self.assertTrue(all(p['no_repell']==64 for row in self.p for p in row))

    def test_pair_offsets_are_written_at_commands_not_each_sleep(self):
        for i,row in enumerate(self.p):
            commands,_=frames(self.f[0],(38,42,39,51)[i],0,False)
            for p in row:
                writes=[n for n,r in enumerate(p['stream'][:p['release']]) if r[-1]&MATCH]
                self.assertEqual(len(writes),sum(o is not None for _,_,o in commands))
                self.assertTrue(all(not r[-1]&MATCH for r in p['stream'][p['release']:]))

    def test_landing_shake_wait_and_getup(self):
        for row in self.p:
            for p in row:
                self.assertEqual(p['getup']-p['land'],10)
                self.assertEqual(p['victim_end']-p['getup'],22)
                self.assertTrue(all(r[5]==0 for r in p['stream'][p['land']:]))

if __name__=='__main__':unittest.main()
