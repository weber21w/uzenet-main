"""Source collision quadrants, spike placement and inherited trap graphics."""
import json
from pathlib import Path
import re
import unittest
from unittest.mock import patch

from ladx_rooms import section
from pack_sprites import unpack
from room_pack import read_pack
from test_scanout import AVR, symbols

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'default/chain-tail'


class TailRoute(unittest.TestCase):
    def test_linked_collision_against_every_original_quadrant_pixel(self):
        source = section('code/entities/bank3.asm','FineCollisionShapes')
        original = [int(v) for line in source.splitlines() if line.strip().startswith('db ')
                    for v in re.findall(r'\b[01]\b',line)]
        self.assertEqual(len(original),72)
        with patch('test_scanout.artifact',lambda profile,suffix:OUT/('combat'+suffix)):
            cpu=AVR('tail');sy=symbols('tail')
        flash=(OUT/'combat.bin').read_bytes();cpu.flash[:len(flash)]=flash
        cpu.mem[sy['screen']]=4;cpu.mem[sy['interior']]=240
        for shape in range(14):
            cpu.mem[sy['physics']+22]=0x80+shape
            for y in range(16):
                for x in range(16):
                    cpu.r[24]=32+x;cpu.r[22]=32+y;cpu.r[1]=0
                    cpu.run(sy['Walkable'],-1)
                    q=(y//8)*2+x//8
                    self.assertEqual(cpu.r[24],1-original[16+shape*4+q],(shape,x,y))

    def test_source_boss_warp_pits_and_isolated_basement_pair(self):
        rooms=json.loads((ROOT/'default/combat/dungeons.json').read_text())['rooms']
        by_raw={r['raw_room']:r for r in rooms if r['map']==0}
        source=read_pack((ROOT/'default/rooms/packs/1_06_00_0.RPK').read_bytes())['parts']
        from ladx_rooms import assembly_bytes
        flags=assembly_bytes(section('data/objects/physics.asm','Indoors1ObjectPhysicFlags'))
        physics=bytes(flags[o] for o in source['physical'])
        self.assertIn(0x51,physics)
        self.assertNotIn(0x50,physics)
        boss=by_raw[6]
        self.assertEqual(boss['warps'],[[0,0,3,0,by_raw[0x1a]['index'],32,3,0]])
        for raw in (0x18,0x19,0x1a,0x1b):
            room=by_raw[raw];neighbors=[255]*4
            neighbors[2 if raw&1 else 3]=by_raw[raw^1]['index']
            self.assertTrue(room['side_view'])
            self.assertEqual(room['neighbors'],neighbors)
            data=(ROOT/f'default/dungeons/D00-{room["index"]:02X}.bin').read_bytes()
            self.assertEqual(list(data[12092:12096]),neighbors)
        self.assertEqual(by_raw[0x1b]['warps'],[[112,0,1,0,by_raw[0x0b]['index'],80,48,0]])

    def test_instrument_return_is_a_script_warp_and_room_edge_is_preserved(self):
        rooms=json.loads((ROOT/'default/combat/dungeons.json').read_text())['rooms']
        room=next(r for r in rooms if r['map']==0 and r['raw_room']==2)
        self.assertEqual(room['neighbors'],[5,255,255,255])
        self.assertEqual(room['warps'],[[72,112,4,255,211,96,18,0]])

    def test_authored_traps_and_exact_inherited_atlas(self):
        manifest=json.loads((ROOT/'default/rooms/manifest.json').read_text())['rooms']
        rooms=json.loads((ROOT/'default/combat/dungeons.json').read_text())['rooms']
        source=read_pack((ROOT/'default/rooms/packs/1_0B_00_0.RPK').read_bytes())['parts']
        tile=unpack(source['sprites_4bpp'][0x50*32:0x52*32])
        expected=bytes((0,5,12,7)[tile[y*8+min(x,15-x)]] for y in range(16) for x in range(16))
        count=0
        for r in rooms:
            if r['map']!=0:continue
            authored=next(a for a in manifest if a['name']==r['name'])
            traps=[e for e in authored['placed_entities'] if e['id']==39]
            self.assertEqual([e for e in r['entities'] if e['id']==39],traps)
            if not traps:continue
            count+=len(traps)
            raw=(ROOT/f'default/dungeons/D00-{r["index"]:02X}.bin').read_bytes()
            address=int.from_bytes(raw[17400+148:17400+150],'little')
            actual=bytes(ink for b in raw[address:address+128] for ink in (b>>4,b&15))
            self.assertEqual(actual,expected,r['name'])
        self.assertEqual(count,7)


if __name__=='__main__':
    unittest.main(verbosity=2)
