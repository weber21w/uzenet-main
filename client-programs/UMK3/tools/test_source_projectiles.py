"""Native retained pictures, loop boundaries, rates and object adjustments."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_combat import part_start
from source_projectiles import phase,initial,first_advance,preflight,slave_creation,slave_matches_after,verify_transfer,VELOCITIES

class ProjectileProcesses(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')));e=d.get('MK3.EXE')
        cls.f=[Fighter(d.get(n+'/'+n+'.BIN'),e) for n in ('KANO','SUBZERO','SONYA','LKANG')];cls.pre=preflight(e);d.file.close()
    def test_free_projectile_uses_its_own_target_transfer_without_owner_action_gate(self):
        report=verify_transfer(self.f[0].executable)
        self.assertEqual(report['instructions']['0x8004ff60'],'0xc013fe5')
        self.assertEqual(report['instructions']['0x8004ffd4'],'0xc00a246')
    def test_initial_images_are_retained_until_the_first_flight_wake(self):
        k,s,o,l=self.f
        self.assertEqual([k.animation(55)[-1],s.animation(36,1)[-3],o.animation(36,channel='slave')[0],l.animation(36,1,channel='slave')[-1]],[0x1f90,0x1efc,0x1ec8,0x1fec])
        for f,count in ((1,11),(2,3),(3,5),(5,5)):self.assertEqual([phase(f,n,count) for n in (1,2)],[0,1])
    def test_kano_script_adjusts_native_root_once_before_first_flight_picture(self):
        f=self.f[0];p=part_start(f,55,1)
        self.assertEqual([f.u32(p),f.u32(p+4),f.u32(p+8)],[4,0x00200050,0x1fa4])
        self.assertEqual(first_advance(1),(64,27))
        self.assertEqual([phase(1,n,11) for n in range(1,14)],[0,1,2,3,4,5,6,7,8,9,10,1,2])
    def test_ice_finishes_its_script_instead_of_looping(self):
        self.assertEqual(self.f[1].animation(36,1)[-2:],[0x1f10,0x1f24])
        self.assertEqual([phase(2,n,3) for n in range(1,13)],[0,1,1,1,1,2,2,2,2,2,2,2])
        self.assertEqual(initial(2),(38,47))
    def test_sonya_and_liu_use_their_own_loop_rates(self):
        self.assertEqual([phase(3,n,5) for n in range(1,9)],[0,1,1,1,2,2,2,3])
        self.assertEqual([phase(5,n,5) for n in range(1,12)],[0,1,1,1,1,2,2,2,2,3,3])
    def test_native_x_velocity_keeps_all_fractional_bits(self):
        self.assertEqual(VELOCITIES,(419430,524288,419430,419430,209715,314572,419430,524288))
        self.assertEqual((0xa123+40*VELOCITIES[0])&65535,0xa113)
    def test_sonya_release_box_is_distinct_from_free_flight(self):
        self.assertEqual(self.pre[1]['raw_box'],[77,35,47,27])
        self.assertEqual(self.pre[1]['geometry'],(24,-61,29,37,22,1,32,4))
    def test_slave_roots_match_at_source_script_events_not_at_release(self):
        self.assertEqual([slave_creation(f) for f in (1,2,3,5,6)],[3,9,12,12,8])
        self.assertEqual([slave_matches_after(f) for f in (1,2,3)],[[],[],[]])
        self.assertEqual(slave_matches_after(5),[16,20,24])
        self.assertEqual(slave_matches_after(5,True),[12,16,20])

if __name__=='__main__':unittest.main()
