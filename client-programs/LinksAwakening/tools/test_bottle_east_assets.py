"""Original crystal room, both global block states and every transition frame."""
import hashlib,json,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
from export_ladx import dac
from room_assets import rgb555,pixels,orient
from export_hideout import object_tiles
from export_dungeons import tail_dialogue
OUT=ROOT/'default/bottle-east'
def tile(raw,pal,at):
    return [pal[(raw[at]&7)*16+c] for b in raw[at+1:at+33] for c in (b>>4,b&15)]
def background(a,g):
    colors=list(map(dac,rgb555(a['palettes'][:64])));result=[]
    for t,attr in zip(a['ids'],a['attrs']):
        at=0x1000+(t if t<128 else t-256)*16
        result.extend(colors[(attr&7)*4+c] for c in orient(pixels(g.vram[(attr>>3)&1][at:at+16]),attr))
    return result
class EastAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.m=json.loads((OUT/'manifest.json').read_text());cls.raw=(OUT/'13.bin').read_bytes()
    def test_global_cells_original_geometry_links_preserved_and_unaffected_records_identical(self):
        changed={r['index'] for r in self.m['switch_rooms']};self.assertEqual(changed,{2,3,18,19,24,25});records=[]
        for i in range(32):
            raw=(OUT/f'{i:02X}.bin').read_bytes();old=(ROOT/f'default/bottle-north/{i:02X}.bin').read_bytes();records.append(raw)
            self.assertEqual(len(raw),21659)
            if i!=20:self.assertEqual((ROOT/f'default/bottle-spiked/{i:02X}.bin').read_bytes() if i in (15,21) else (ROOT/f'default/bottle-button/{i:02X}.bin').read_bytes() if i==25 else (ROOT/f'default/bottle-south/{i:02X}.bin').read_bytes() if i==24 else raw,(ROOT/f'default/bottle/{i:02X}.bin').read_bytes())
            self.assertEqual(hashlib.sha256(old).hexdigest(),self.m['input_record_sha256'][i])
            self.assertEqual(raw[11880:11960],old[11880:11960]);self.assertEqual(raw[12088:12128],old[12088:12128])
            if i not in changed:self.assertEqual(raw,old)
        self.assertEqual((OUT/'BOTTLE.DAT').read_bytes(),b''.join(records))
        for r in self.m['switch_rooms']:
            a,_=source(r['room']);expected=[[i,int(o==0xdc)] for i,o in enumerate(a['physical']) if o in (0xdb,0xdc)]
            self.assertEqual(r['cells'],expected);raw=records[r['index']]
            self.assertEqual(raw[15500:15504],bytes([0x42,0x53,len(expected),0]));self.assertEqual(raw[15504:15504+len(expected)*2],bytes(v for p in expected for v in p))
    def test_original_complete_backgrounds_both_directions_all_108_transition_frames(self):
        for r in self.m['switch_rooms']:
            raw=(OUT/f"{r['index']:02X}.bin").read_bytes();pal=raw[11960:12088]
            base=[[pal[(raw[11520+i]&7)*16+c] for b in raw[i*32:i*32+32] for c in (b>>4,b&15)] for i in range(320)]
            patches=[[tile(raw,pal,17000+k*132+q*33) for q in range(4)] for k in range(6)]
            for direction in r['transitions']:
                a,_=source(r['room']);g=a['g'];g.write(0xd6fb,direction['initial_state'])
                for stage in (7,9):g.r[7]=stage;g.call(0x1ed7)
                def actual(indices):
                    scene=base.copy()
                    for cell,kind in r['cells']:
                        for q in range(4):scene[cell//10*40+cell%10*2+q//2*20+q%2]=patches[indices[kind]][q]
                    return [c for t in scene for c in t]
                initial=(0,5) if direction['initial_state']==0 else (2,3)
                self.assertEqual(actual(initial),background(a,g),(r['room'],'initial',direction['initial_state']))
                for frame in direction['frames']:
                    g.r[7]=frame['input_stage'];g.call(0x1ed7)
                    self.assertEqual((frame['next_stage'],frame['state']),(g.read(0xd6f8),g.read(0xd6fb)))
                    self.assertEqual(actual(frame['patches']),background(a,g),(r['room'],direction['initial_state'],frame['input_stage']))
    def test_preserved_stalfos_key_atlas_and_all_bottom_lock_art_after_palette_repacking(self):
        raw=(OUT/'12.bin').read_bytes();old=(ROOT/'default/bottle/12.bin').read_bytes();pal=raw[11960:12088]
        self.assertEqual(raw[13568:15408],old[13568:15408])
        a,_=source(0x32);colors=list(map(dac,rgb555(a['palettes'][:64])))
        for k,(cell,obj) in enumerate(((74,0x2f),(75,0x30),(74,0x8c),(75,0x08))):
            self.assertEqual([tile(raw,pal,16000+k*132+q*33) for q in range(4)],object_tiles(a['g'],cell,obj,colors))
        for p in range(8):self.assertEqual(list(pal[p*16+4:p*16+10]),[31,0,104,175,156,74])
    def test_inherited_sheets_all_four_oam_rasters_and_actual_spark_initializer(self):
        rows=bytes(source(0x31)[0]['g'].mem[0xc193:0xc197]);a,_=source(0x33,rows);g=a['g'];pal=self.raw[11960:12088]
        self.assertEqual(list(rows),self.m['inherited_sprite_rows']);colors=list(map(dac,rgb555(a['palettes'][64:128])))
        for i,(t,flags) in enumerate(((0x5c,0),(0x5c,20),(0x58,3),(0x5e,1))):
            oam=[[80,80,t,flags],[80,88,t,flags|32]];self.assertEqual(self.m['source_poses'][i]['oam'],oam);expected={}
            data=[*pixels(g.vram[0][t*16:t*16+16]),*pixels(g.vram[0][t*16+16:t*16+32])]
            for y in range(16):
                for x in range(16):
                    c=data[y*8+(x if x<8 else 15-x)]
                    if c:expected[x,y]=colors[(flags&7)*4+c]
            ptr=int.from_bytes(self.raw[13568+i*150+148:13568+i*150+150],'little');frame=self.raw[ptr:ptr+128];actual={}
            for y in range(16):
                for x in range(16):
                    b=frame[y*8+x//2];c=b&15 if x&1 else b>>4
                    if c:actual[x,y]=pal[c]
            self.assertEqual(actual,expected,i)
        self.assertEqual(self.raw[18552:18562],bytes([3,64,0,66,80,48,102,32,13,22]))
        self.assertEqual(self.m['entity_properties'],[[130,152,1,2],[130,0,8,2],[2,3,1,18]])
        g.write(0xc200,40);g.write(0xc210,32);g.setpair(0,0);g.call(0x4ece,3)
        self.assertEqual((g.read(0xc200)-8,g.read(0xc210)-16),(32,13))
        self.assertLessEqual(13568+self.m['atlas_bytes'],15500);self.assertLess(15504+2*25,16000);self.assertLessEqual(16000+320,17000);self.assertLess(17000+792,18552)
    def test_existing_generic_actor_and_effect_inks_are_preserved(self):
        for index in (2,3,18,24,25):
            raw=(OUT/f'{index:02X}.bin').read_bytes();old=(ROOT/f'default/bottle-north/{index:02X}.bin').read_bytes()
            for p in range(8):
                for ink in (4,5,6,7,8,9,12,13,14,15):self.assertEqual(raw[11960+p*16+ink],old[11960+p*16+ink],(index,p,ink))
    def test_original_owl_hint_lookup_and_beak_missing_dialogue(self):
        g=source(0x33)[0]['g'];g.call(0x4a4c,0x36);self.assertEqual(g.read(0xffd7),0x8a);self.assertEqual(self.m['owl_hint'],0x28a)
        for i,(path,label) in enumerate((('dialog_3.asm','110'),('dialog_dx.asm','28A'))):
            encoded=tail_dialogue(path,label);self.assertEqual(self.raw[16000+i*160:16000+i*160+len(encoded)],encoded)
        self.assertEqual(self.m['owl_visual_y_shift'],1)
if __name__=='__main__':unittest.main(verbosity=2)
