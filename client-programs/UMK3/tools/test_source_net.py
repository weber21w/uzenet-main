import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_object_flags import function
from source_reactions import recipes,KEEP_POSE

class NetSource(unittest.TestCase):
    def test_source_contact_flags_and_sleep_order(self):
        r=function('MKREACT.C','r_net')
        for statement in ('dec_my_p_hit;', 'clear_noflip(obj);','set_no_block(obj);',
                          'loop=0x50;', 'if (loop<0x28)', 'get_x_dist<=(SCX(0x46)-4)',
                          'loop=0x20;', 'flight(obj,0,0,SCY(0x8000),5,ANIM_KDOWN);'):
            self.assertIn(statement,r)
        s=function('MKREACT.C','net_sleep')
        self.assertLess(s.index('process_sleep(1);'),s.index('next_anirate();'))
        self.assertEqual(((70*4)//5)-4,52)
        self.assertEqual(next(age for age in range(1,81) if 81-age<40),42)

    def test_stumble_keeps_contact_picture_then_writes_after_first_sleep(self):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
        try:
            exe=d.get('MK3.EXE')
            for name in ('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3'):
                f=Fighter(d.get(f'{name}/{name}.BIN'),exe);r=recipes(f)[59*2]
                poses=f.animation(32,part=1)
                self.assertEqual(r['stream'][0][0],KEEP_POSE)
                self.assertEqual(r['length'],112)
                self.assertEqual([i for i,w in enumerate(r['writes']) if w],list(range(1,112,4)))
                for age in range(1,112):self.assertEqual(r['stream'][age][0],poses[((age-1)//4)%len(poses)])
        finally:d.file.close()

if __name__=='__main__':unittest.main()
