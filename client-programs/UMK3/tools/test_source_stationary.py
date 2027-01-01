"""Stationary special code arguments, source scripts, and embedded ABI."""
import json,struct,unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from source_stationary import recover
from source_moves import recover as commands
from source_reactions import recipes
from native_picture import asset_dir

ROOT=Path(__file__).resolve().parents[1]

class Swipe(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        d=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')))
        exe=d.get('MK3.EXE');f=Fighter(d.get('KANO/KANO.BIN'),exe)
        cls.swipe=recover(exe,f);cls.commands=commands(exe);cls.reactions=recipes(f)
        cls.meta=json.loads((asset_dir()/'swipe.json').read_text());d.file.close()
    def test_sonya_bicycle_command_is_distinct_three_close_native_record(self):
        c=next(c for c in self.commands if c['move']=='sonya-bike')
        self.assertEqual(c['facing_right'],[8,8,7])
        self.assertEqual(c['facing_left'],[9,9,7])
        self.assertEqual(c['window_ticks'],32)
        self.assertEqual(c['legal_buttons'],32)
        self.assertEqual(c['body_propell'],1)
        self.assertEqual(c['rejected_victim_action'],0x061a)
        self.assertTrue(c['implemented'])
    def test_executable_and_source_process_sleeps(self):
        s=self.swipe
        self.assertEqual(s['poses'],[0x224c]*2+[0x2260]*2+[0x2274]*2+
            [0x1a14]*4+[0x1a28]*4+[0x1a14]*4+[0x1a3c]*12+
            [0x1a50]*4+[0x1a64]*4+[0x1a50]*4+[0x1a78]*4)
        self.assertEqual((s['start'],s['end'],s['power'],s['power_end'],s['control_field']),(6,6,4,22,47))
    def test_native_command_has_no_predicate(self):
        c=next(c for c in self.commands if c['move']=='kano-swipe')
        self.assertEqual((c['legal_buttons'],c['transfer'],c['predicate'],c['window_ticks']),(80,0,'0x0',24))
        self.assertEqual((c['facing_right'],c['facing_left']),([7,9],[7,8]))
    def test_swipe_victim_first_hold_then_fresh_stumble(self):
        r=self.reactions[106]
        self.assertEqual(r['motion'],[(0x4cccc,0)]*8+[(0x33333,0)]*(r['length']-8))
        self.assertEqual(r['stream'][:8],[(r['stream'][0][0],38,0),
            (r['stream'][0][0],38,0),(r['stream'][0][0],39,0),
            (r['stream'][0][0],38,0),(r['stream'][0][0],38,0),
            (r['stream'][0][0],39,0),(r['stream'][0][0],38,0),(r['stream'][0][0],39,0)])
    def test_embedded_rules_preserve_existing_normal_stride(self):
        s=self.meta;data=(asset_dir()/'MK.DAT').read_bytes()
        # Byte17 now selects an entry voice. The swipe keeps its dedicated
        # ST_KANO_AX event rather than adding a generic quick-attack voice.
        self.assertEqual((s['animation'],s['sound']),(65,'ST_KANO_AX'))
        self.assertEqual(data[s['rule_address']:s['rule_address']+20],
            struct.pack('<3I8B',*[s['offset']]*3,46,46,46,6,6,255,26,3))
        self.assertEqual(data[s['strike_address']:s['strike_address']+10],
            struct.pack('<hhb5B',27,-87,17,60,56,1,53,1))
        self.assertEqual([struct.unpack_from('<Hb',data,s['offset']+n*3) for n in range(46)],
            [(f,0) for f in s['frames']])

if __name__=='__main__':unittest.main()
