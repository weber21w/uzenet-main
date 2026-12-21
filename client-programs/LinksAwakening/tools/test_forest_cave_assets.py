"""Verify the prepared forest passage against original geometry and map layout."""
import json,unittest
from pathlib import Path
from compile_rooms import load
from room_assets import rgb555
from export_ladx import dac
from ladx_rooms import assembly_bytes,section
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/forest'
class ForestPassage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.m=json.loads((OUT/'manifest.json').read_text());cls.world=json.loads((ROOT/'default/world/manifest.json').read_text());cls.rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
    def test_three_rooms_follow_original_map_layout_not_numeric_ids(self):
        self.assertEqual([r['room'] for r in self.m['rooms']],[0xab,0xac,0xbd])
        self.assertEqual([r['neighbors'] for r in self.m['rooms']],[[255,255,255,1],[2,255,0,255],[255,1,255,255]])
        for r in self.m['rooms']:
            raw=(OUT/f'{r["room"]:02X}.bin').read_bytes();self.assertEqual(len(raw),21659);self.assertEqual(list(raw[12092:12096]),r['neighbors'])
        self.assertEqual((OUT/'FOREST.DAT').read_bytes(),b''.join((OUT/f'{r["room"]:02X}.bin').read_bytes() for r in self.m['rooms']))
    def test_background_physics_music_and_common_inks_match_source(self):
        flags=assembly_bytes(section('data/objects/physics.asm','Indoors2ObjectPhysicFlags'))
        for r in self.m['rooms']:
            rec=self.world['rooms'][next(s['record'] for s in self.world['slots'] if s['group']=='indoors_b' and s['index']==r['room'])]
            a=load(self.rom,rec,2,r['room'],10,0,equipped=True);raw=(OUT/f'{r["room"]:02X}.bin').read_bytes();colors=list(map(dac,rgb555(a['palettes'][:64])))
            self.assertEqual(raw[11880:11960],bytes(flags[v] for v in a['physical']))
            expected=[colors[(attr&7)*4+c] for attr,tile in zip(a['attrs'],a['tiles']) for c in tile]
            actual=[raw[11960+(raw[11520+i]&7)*16+c] for i in range(320) for b in raw[i*32:(i+1)*32] for c in (b>>4,b&15)]
            self.assertEqual(actual,expected,r['room']);self.assertEqual(raw[12407],a['music'])
            for p in range(8):self.assertEqual(raw[11960+p*16+5:11960+p*16+8],bytes([0,104,175]))
    def test_actual_exits_cuttable_crystals_and_pushable_boulders(self):
        self.assertEqual(self.m['rooms'][0]['warps'],[[72,112,2,255,0x50,128,34,0]])
        self.assertEqual(self.m['rooms'][2]['warps'],[[72,112,2,255,0x62,112,50,0]])
        for r in self.m['rooms']:
            raw=(OUT/f'{r["room"]:02X}.bin').read_bytes()
            for i,obj in enumerate(r['original_objects']):
                self.assertEqual(bool(raw[18565+i//8]&(1<<(i&7))),obj==0xdd)
                self.assertEqual(bool(raw[self.m['push_mask']+i//8]&(1<<(i&7))),obj==0xa7)
            self.assertTrue(all(e['id'] in (25,155) for e in r['native_entities']))
        self.assertEqual([e['id'] for e in self.m['rooms'][0]['unsupported_entities']],[53])
    def test_reserved_index_fits_between_world_index_and_text_font(self):
        self.assertEqual(self.m['index_base'],0x5800+256*6)
        self.assertLessEqual(self.m['index_base']+len(self.m['rooms'])*6,0x6000)
if __name__=='__main__':unittest.main(verbosity=2)
