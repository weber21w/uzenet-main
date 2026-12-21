"""Native punch script jumps, branch states and executable call arguments."""
import unittest
from pathlib import Path
from psx_assets import Disc, Fighter
from source_punches import recover


class NativePunches(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
        exe=d.get('MK3.EXE')
        cls.data=recover(exe,[Fighter(d.get(n+'/'+n+'.BIN'),exe) for n in ('KANO','SUBZERO','SONYA','LKANG')])
        d.file.close()

    def test_all_four_fighters_have_all_ten_cursor_paths(self):
        for actor in self.data['fighters']:
            self.assertEqual([n['state'] for n in actor['programs']],[0,1,2,3,4,5,8,9,10,11])

    def test_native_startup_window_and_hand_specific_recovery(self):
        for actor in self.data['fighters']:
            for n in actor['programs']:
                self.assertEqual((n['start'],n['end'],n['first_interrupt'],n['last_interrupt']),(9,14,10,14))
                self.assertEqual(n['length'],16 if n['second'] else 18)

    def test_second_low_punch_uses_high_punch_strike(self):
        for actor in self.data['fighters']:
            for n in actor['programs']:
                self.assertEqual(n['strike'],3 if n['low'] and not n['second'] else 2)

    def test_same_button_repeats_alternate_hands(self):
        n={p['state']:p for p in self.data['fighters'][0]['programs']}
        self.assertEqual([n[k]['repeat'] for k in (0,2,4)],[2,4,2])
        self.assertEqual([n[k]['repeat'] for k in (1,3,5)],[3,5,3])

    def test_cross_jumps_use_transition_pictures(self):
        n={p['state']:p for p in self.data['fighters'][0]['programs']}
        self.assertEqual([n[k]['cross'] for k in (0,2,1,3)],[11,9,10,8])
        self.assertEqual([hex(p) for p in n[11]['poses'][:9:3]],['0x153c','0x158c','0x15dc'])
        self.assertEqual([hex(p) for p in n[8]['poses'][:9:3]],['0x158c','0x1514','0x1528'])

    def test_first_hand_loop_keeps_its_script_jump(self):
        n={p['state']:p for p in self.data['fighters'][0]['programs']}
        self.assertEqual([hex(p) for p in n[4]['poses'][:9:3]],['0x1550','0x153c','0x1528'])
        self.assertNotEqual(n[4]['poses'][:6],n[0]['poses'][:6])

if __name__=='__main__':unittest.main()
