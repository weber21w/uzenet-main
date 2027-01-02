import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_robot_air import verify,pair,program,owner_program,DROP_VY,GRAVITY
from source_throws import WRITE,DAMAGE


class RobotAirSource(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
        cls.exe=d.get('MK3.EXE');names=('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')
        cls.f=[Fighter(d.get(f'{n}/{n}.BIN'),cls.exe) for n in names];d.file.close()
    def test_retail_entries_and_source_call_order(self):
        self.assertEqual(verify(self.exe)['victim_animation'],57)
    def test_cyrax_block_command_is_recovered_from_retail_scom(self):
        from source_moves import recover
        c=next(c for c in recover(self.exe) if c['move']=='cyrax-air-grab')
        self.assertEqual((c['facing_right'],c['facing_left'],c['legal_buttons'],c['window_ticks']),([7,9],[7,8],8,24))
        self.assertEqual(verify(self.exe)['cyrax_command']['maximum_capture_dy'],40)
    def test_cyrax_first_pair_holds_six_then_three(self):
        for v in self.f:
            r=pair(self.f[5],v)
            self.assertEqual([n for n,f in enumerate(r) if f['flags']&WRITE],[0,6,9,12,15,18])
    def test_smoke_uses_body_grab_before_six_air_victim_writes(self):
        for v in self.f:
            r=pair(self.f[7],v,True)
            self.assertEqual([n for n,f in enumerate(r) if f['flags']&WRITE],[11,14,17,20,23,26])
    def test_repeated_victim_images_still_have_separate_write_events(self):
        for own,smoke in ((self.f[5],False),(self.f[7],True)):
            r=[x for x in pair(own,self.f[5],smoke) if x['flags']&WRITE]
            self.assertEqual(r[0]['victim'],r[1]['victim'])
            self.assertNotEqual((r[0]['x'],r[0]['y']),(r[1]['x'],r[1]['y']))
    def test_common_slam_damages_on_release_and_grounds_before_flight(self):
        for own,smoke in ((self.f[5],False),(self.f[7],True)):
            for v in self.f:
                r=program(own,v,smoke)
                self.assertEqual([n for n,f in enumerate(r['stream']) if f[-1]&DAMAGE],[r['release']])
                self.assertEqual(r['damage'],32 if smoke else 25)
                self.assertEqual(r['motion'][r['release']][1],(-0x51999+GRAVITY)&65535)
    def test_owner_falls_after_ten_sleeps_with_gravity_before_position(self):
        for own,smoke,start in ((self.f[5],False,31),(self.f[7],True,39)):
            p=owner_program(own,smoke);self.assertEqual(p['fall_start'],start)
            self.assertEqual(p['fields'][start]['post_y'],DROP_VY+GRAVITY)
            self.assertEqual(p['fields'][start+1]['post_y'],2*DROP_VY+3*GRAVITY)
    def test_body_throw_does_not_replace_independent_victim_fraction_with_owner_height(self):
        from source_throws import recipes
        for victim in self.f:
            r=recipes(self.f[5],victim,5)
            for age in range(13,r['release']):
                self.assertEqual(r['motion'][age][1],0)
            self.assertEqual(r['owner_flags'],4|16) # Native body flag plus separate voice annotation.


if __name__=='__main__':unittest.main()
