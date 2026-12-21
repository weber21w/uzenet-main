"""Independent original-ROM checks for Tail Cave's reused slime atlas."""
import json,unittest
from pathlib import Path
from compile_rooms import load
from room_assets import pixels,rgb555
from export_ladx import dac
from pack_sprites import pack
ROOT=Path(__file__).resolve().parents[1]

class TailSlimes(unittest.TestCase):
    def test_original_loader_oam_art_colors_and_all_authored_placements(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        # Original GelSpriteVariants: centered tile 56, palette 2, X flip.
        self.assertEqual(rom[0x1bbfa:0x1bbfe],bytes([0x56,2,0x56,34]))
        source=json.loads((ROOT/'default/rooms/manifest.json').read_text())['rooms']
        rooms=json.loads((ROOT/'default/combat/dungeons.json').read_text())['rooms']
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(s['record'] for s in world['slots'] if s['group']=='indoors_a' and s['index']==0x13)
        original=load(rom,world['rooms'][record],1,0x13,0,0,equipped=False)
        colors=list(map(dac,rgb555(original['palettes'][64:128])))
        atlas=(ROOT/'default/combat/SPRITES.DAT').read_bytes()
        for graphic,tile,inks,flip,centered in ((65,0x56,(0,12,4,15),False,True),(66,0x56,(0,12,4,15),True,True),(111,0x52,(0,5,6,7),False,False),(112,0x54,(0,5,6,7),False,False),(113,0x56,(0,5,6,7),False,True)):
            v=[*pixels(original['g'].vram[0][tile*16:tile*16+16]),*pixels(original['g'].vram[0][tile*16+16:tile*16+32])]
            self.assertTrue(any(v))
            expected=[]
            for y in range(16):
                for x in range(16):
                    sx=(11-x if flip else x-4) if centered else (x if x<8 else 15-x)
                    expected.append(inks[v[y*8+sx]] if not centered or 4<=x<12 else 0)
            at=int.from_bytes(atlas[graphic*150+148:graphic*150+150],'little')-0x6c00
            self.assertEqual(atlas[at:at+128],pack(expected),graphic)
        count=0
        for r in rooms:
            if r['map']!=0:continue
            authored=next(s for s in source if s['name']==r['name'])
            expected=[e for e in authored['placed_entities'] if e['id'] in (25,28,155) and not r['side_view']]
            self.assertEqual([e for e in r['entities'] if e['id'] in (25,28,155)],expected)
            slimes=[e for e in expected if e['id'] in (28,155)];count+=len(slimes)
            raw=(ROOT/f'default/dungeons/D00-{r["index"]:02X}.bin').read_bytes()
            for g in range(8):
                for c in (1,2,3):self.assertEqual(raw[11960+g*16+4+c],colors[c])
                if any(e['id']==28 for e in slimes):
                    for ink,c in zip((12,4,15),colors[9:12]):self.assertEqual(raw[11960+g*16+ink],c)
        self.assertEqual(count,8)

if __name__=='__main__':unittest.main(verbosity=2)
