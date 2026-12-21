"""Check staged Bottle Grotto data against its original room/OAM writers."""
import json,unittest
from pathlib import Path
from compile_rooms import load
from export_hideout import object_tiles
from export_ladx import dac
from room_assets import rgb555,pixels
from ladx_rooms import assembly_bytes,section
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/bottle'
class BottleAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.m=json.loads((OUT/'manifest.json').read_text());cls.raw=(OUT/'11.bin').read_bytes()
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        cls.rec=world['rooms'][next(s['record'] for s in world['slots'] if s['group']=='indoors_a' and s['index']==0x31)]
        cls.a=load((ROOT/'assets/linksawakening.gbc').read_bytes(),cls.rec,1,0x31,1,0,equipped=True)
        cls.colors=cls.m['source_palette_stages'][0]
    def test_all_original_rooms_links_physics_and_warps_remain(self):
        records=[]
        for i in range(32):
            actual=(OUT/f'{i:02X}.bin').read_bytes();source=(ROOT/f'default/dungeons/D01-{i:02X}.bin').read_bytes()
            self.assertEqual(len(actual),21659);self.assertEqual(actual[11880:11960],source[11880:11960]);self.assertEqual(actual[12088:12128],source[12088:12128]);records.append(actual)
            if i not in (2,3,14,15,16,17,18,19,20,21,24,25):self.assertEqual(actual,source)
        self.assertEqual((OUT/'BOTTLE.DAT').read_bytes(),b''.join(records))
        entry=records[22];self.assertEqual(entry[12096:12104],bytes([72,112,2,255,0x24,48,18,0]))
    def test_torch_gate_is_original_two_lights_right_shutter_event(self):
        self.assertIn([0x39,0xf3],self.rec['commands'])
        self.assertEqual(assembly_bytes(section('data/events/dungeons.asm','DungeonEventsTable'))[0x31],0x25)
        self.assertEqual([i for i,v in enumerate(self.a['physical']) if v==0xab],[34,35])
        self.assertEqual(self.raw[12128:12136],bytes([0x42,0x54,2,34,35,0x25,8,0]))
        self.assertLessEqual(12408+len(self.m['patches'])*132,13568)
    def test_source_background_and_all_lit_closed_open_patch_pixels(self):
        expected=[self.colors[(attr&7)*4+c] for attr,tile in zip(self.a['attrs'],self.a['tiles']) for c in tile]
        raw=self.raw;actual=[raw[11960+(raw[11520+i]&7)*16+c] for i in range(320) for b in raw[i*32:(i+1)*32] for c in (b>>4,b&15)]
        self.assertEqual(actual,expected)
        for i,p in enumerate(self.m['patches']):
            art=object_tiles(self.a['g'],p['cell'],p['object'],self.colors)
            for q,tile in enumerate(art):
                at=12408+i*132+q*33;group=raw[at]&7
                actual=[raw[11960+group*16+c] for b in raw[at+1:at+33] for c in (b>>4,b&15)]
                self.assertEqual(actual,tile,(i,q))
        for p in range(8):self.assertEqual(raw[11960+p*16+5:11960+p*16+8],bytes([0,104,175]))
    def test_all_four_lighting_levels_execute_the_original_palette_math(self):
        g=self.a['g'];raw=self.raw
        for level,darkness in enumerate((8,4,0,2)):
            g.write(0xc3cc,darkness);g.write(0xc3cd,darkness);g.call(0x53cf if darkness else 0x5366,0x21)
            colors=list(map(dac,rgb555(g.mem[0xdc10:0xdc50])))
            self.assertEqual(colors,self.m['source_palette_stages'][level])
            expected=[colors[(attr&7)*4+c] for attr,tile in zip(self.a['attrs'],self.a['tiles']) for c in tile]
            pal=raw[13900+level*128:13900+(level+1)*128]
            actual=[pal[(raw[11520+i]&7)*16+c] for i in range(320) for b in raw[i*32:(i+1)*32] for c in (b>>4,b&15)]
            self.assertEqual(actual,expected,darkness)
            for p in range(8):self.assertEqual(pal[p*16+5:p*16+8],bytes([0,104,175]))
        self.assertNotEqual(self.m['source_palette_stages'][0],self.m['source_palette_stages'][1])
        self.assertNotEqual(self.m['source_palette_stages'][1],self.m['source_palette_stages'][2])
    def test_both_spark_source_oam_palettes_and_encoded_sprite_pixels(self):
        a=self.a;obj=list(map(dac,rgb555(a['palettes'][64:128])))
        source=[*pixels(a['g'].vram[0][0x5c*16:0x5d*16]),*pixels(a['g'].vram[0][0x5d*16:0x5e*16])]
        self.assertTrue(any(source));raw=self.raw
        for variant,pose in enumerate(self.m['spark_source_poses']):
            self.assertEqual(pose['oam'],[[80,80,0x5c,variant*0x14],[80,88,0x5c,0x20+variant*0x14]])
            expected={(x,y):obj[variant*16+c] for y in range(16) for x in range(16) if (c:=source[y*8+(x if x<8 else 15-x)])}
            self.assertEqual({(x,y):c for x,y,c in pose['ink']},expected)
            frame=raw[13568+variant*150+20:13568+variant*150+148]
            decoded={}
            for y in range(16):
                for x in range(16):
                    v=frame[y*8+x//2];v=v&15 if x&1 else v>>4
                    if v:decoded[x,y]=raw[11960+v]
            self.assertEqual(decoded,expected)
if __name__=='__main__':unittest.main(verbosity=2)
