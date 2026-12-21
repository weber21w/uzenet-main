"""Known executable graph records and source process boundaries."""
import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_combos import recover

class NativeCombos(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
        exe=d.get('MK3.EXE');f=[Fighter(d.get(n+'/'+n+'.BIN'),exe) for n in ('KANO','SUBZERO','SONYA','LKANG')]
        cls.data=recover(exe,f);cls.fighters=f;d.file.close()
    def test_actual_executable_graph_sizes(self):
        self.assertEqual([len(c['nodes']) for c in self.data['fighters']],[7,6,7,6])
    def test_subzero_elbow_input_chain_and_damage_protection(self):
        c=self.data['fighters'][1];n=c['nodes'];node=c['roots'][0];buttons=[]
        while node!=255:
            r=n[node];buttons.append(r['button'])
            node=r['next']
        self.assertEqual(buttons,[0,1,4,3,3])
        self.assertEqual(n[4]['requirement'],5)
        self.assertEqual(n[5]['requirement'],1)
    def test_liu_kang_block_is_a_combo_button(self):
        n=self.data['fighters'][3]['nodes']
        self.assertEqual(n[3]['button'],2)
        self.assertEqual(n[3]['attack'],0x1004)
    def test_miss_waits_16_then_five_before_retraction(self):
        for c in self.data['fighters']:
            for n in c['nodes']:
                self.assertEqual(n['lengths'][0],n['start']+21+n['lengths'][2])
    def test_kano_terminal_hit_continues_attack_cursor(self):
        n=self.data['fighters'][0]['nodes'][4]
        # Uppercut part 2 takes three pictures; its encoded elbow retraction
        # takes two. COMB9 uses the former after the 16-field terminal hold.
        self.assertEqual(n['lengths'],[37,28,8])
    def test_zero_sleep_uppercut_image_is_visible_at_contact(self):
        n=self.data['fighters'][0]['nodes'][4]
        self.assertEqual(n['streams'][0][n['start']][0],self.fighters[0].animation(11)[-1])
    def test_all_supported_strikes_are_native_combo_callbacks(self):
        self.assertEqual([s['native_index'] for s in self.data['strikes']],[0,1,2,4,5,6,17])
        self.assertTrue(all(s['chip']==1 for s in self.data['strikes']))

if __name__=='__main__':unittest.main()
