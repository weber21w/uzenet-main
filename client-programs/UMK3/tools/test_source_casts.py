"""Known executable calls and distinct actor/slave timing in MKZAP."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_casts import recover,actor_events,prechecks


class NativeCasts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
        exe=d.get('MK3.EXE');cls.f=[Fighter(d.get(n+'/'+n+'.BIN'),exe) for n in ('KANO','SUBZERO','SONYA','LKANG')]
        cls.data=recover(exe,cls.f);d.file.close()
    def test_verified_projectile_dispatch_targets(self):
        self.assertEqual([r['routine'] for r in self.data['fighters']],['0x8006c800','0x80069c54','0x8006ced4','0x8006bab0'])
    def test_far_release_fields(self):
        self.assertEqual([r['release'] for r in self.data['fighters']],[21,24,15,28])
    def test_far_recovery_fields(self):
        self.assertEqual([r['length'] for r in self.data['fighters']],[49,52,50,52])
    def test_kano_slave_end_controls_windup_and_body_retract_follows(self):
        r=self.data['fighters'][0]
        self.assertEqual(len(self.f[0].animation(55)),6)
        self.assertEqual(r['poses'][20],0x1e10)
        self.assertEqual(r['poses'][21:], [0x1e24]*28)
    def test_liu_slave_sleeps_keep_actor_pose(self):
        self.assertEqual(actor_events(self.f[3],0,4),[(0x1f70,4),(0x1f84,4),(0x1f98,4),(0x1f98,4)])
        self.assertEqual(actor_events(self.f[3],1,4),[(0x1f98,4)]*3)
        self.assertEqual(self.data['fighters'][3]['poses'][16:44],[0x1f98]*28)
    def test_subzero_four_field_reverse_retraction(self):
        self.assertEqual(self.data['fighters'][1]['poses'][40:],[0x1e94]*4+[0x1e80]*4+[0x1e6c]*4)
    def test_sonya_final_pose_holds_through_sitting_duck_sleep(self):
        r=self.data['fighters'][2]
        self.assertEqual(r['poses'][15:],[0x1ee0]*35)
        self.assertEqual([r['sound_field'] for r in self.data['fighters']],[0]*4)
    def test_ice_checks_before_each_three_field_growth_sleep(self):
        checks=prechecks()[:5]
        self.assertEqual([r['field'] for r in checks],[9,12,15,18,21])
        self.assertEqual([r['box'] for r in checks],[[76,38,32,13],[76,38,32,13],[108,38,64,13],[131,38,86,13],[144,38,81,13]])
    def test_fireball_checks_after_each_four_field_slave_sleep(self):
        checks=prechecks()[5:]
        self.assertEqual([r['field'] for r in checks],[16,20,24,28])
        self.assertEqual([r['box'] for r in checks],[[45,7,32,27],[102,11,90,16],[131,13,76,16],[166,13,90,16]])
    def test_low_fireball_uses_low_caster_poses_and_longer_recovery(self):
        r=self.data['liu_low']
        self.assertEqual((r['animation'],r['release'],r['length'],r['slave_offset']),(65,24,56,[23,40]))
        self.assertEqual(r['poses'],[0x22e4]*4+[0x22f8]*4+[0x230c]*40+[0x22f8]*4+[0x22e4]*4)
    def test_lower_dragon_callback_does_not_add_actor_sleep(self):
        f=self.f[3]
        self.assertEqual(actor_events(f,0,4,65),[(0x22e4,4),(0x22f8,4),(0x230c,4)])
        self.assertEqual(actor_events(f,1,4,65),[(0x230c,4)]*3)
    def test_low_fireball_command_is_the_verified_ff_low_punch_record(self):
        from source_moves import recover
        r=next(r for r in recover(self.f[3].executable) if r['move']=='liu-low-fireball')
        self.assertEqual((r['address'],r['callback'],r['window_ticks'],r['legal_buttons']),('0x8009d708','0x8002d614',26,0xc0))
        self.assertEqual((r['facing_right'],r['facing_left']),([9,9],[8,8]))

if __name__=='__main__':unittest.main()
