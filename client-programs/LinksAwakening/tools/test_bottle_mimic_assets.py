"""Raw34 source graphics and its explicit sheets; staged, not a native claim."""
import hashlib,json,unittest
from export_bottle_stalfos import ROOT,source
from room_assets import pixels,rgb555
from export_ladx import dac
from ladx_rooms import assembly_bytes,section
OUT=ROOT/'default/bottle-mimic'
class MimicAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.m=json.loads((OUT/'manifest.json').read_text());cls.raw=(OUT/'14.bin').read_bytes();cls.a,_=source(0x34)
    def test_explicit_sheets_properties_and_small_key_event(self):
        self.assertEqual(list(self.a['g'].mem[0xc193:0xc197]),[144,145,88,155])
        self.assertEqual(self.m['source_loader_sprite_rows'],[144,145,88,155])
        self.assertEqual(self.m['entity_properties'],[[18,0,2,0],[18,0,2,0],[177,29,1,10]])
        self.assertEqual(self.raw[18552:18562],bytes([3,80,48,143,96,48,143,128,96,46]))
        self.assertEqual(assembly_bytes(section('data/events/dungeons.asm','DungeonEventsTable'))[0x34],0x81)
    def test_all_eight_original_oam_poses_and_key_pixels(self):
        g=self.a['g'];colors=list(map(dac,rgb555(self.a['palettes'][64:128])))
        table=assembly_bytes(section('code/entities/19_masked_mimic.asm','MaskedMimicGoriyaSpriteVariants'))[:32]
        for i,pose in enumerate(self.m['source_poses']+[self.m['key_pose'],self.m['rupee_pose']]):
            if i<8:
                q=table[i*4:i*4+4];oam=[[80,80,q[0],q[1]],[80,88,q[2],q[3]]];index=self.m['pose_atlas_indices'][i]
            elif i==8:oam=[[80,84,0xca,0x17]];index=6
            else:oam=[[80,84,0xa6,0x15]];index=9
            self.assertEqual(pose['oam'],oam);expected={};ox,oy=pose['origin']
            for sy,sx,t,flags in reversed(oam):
                data=[*pixels(g.vram[(flags>>3)&1][t*16:t*16+16]),*pixels(g.vram[(flags>>3)&1][t*16+16:t*16+32])]
                for y in range(16):
                    for x in range(8):
                        c=data[y*8+(7-x if flags&32 else x)]
                        if c:expected[sx-ox+x,sy-oy+y]=colors[(flags&7)*4+c]
            self.assertEqual({(x,y):c for x,y,c in pose['ink']},expected)
            at=13568+index*150;ptr=int.from_bytes(self.raw[at+148:at+150],'little');frame=self.raw[ptr:ptr+128];actual={}
            for y in range(16):
                for x in range(16):
                    b=frame[y*8+x//2];ink=b&15 if x&1 else b>>4
                    if ink:actual[x,y]=self.raw[11960+ink]
            self.assertEqual(actual,expected,i)
    def test_entire_source_background_after_freeing_all_item_inks(self):
        colors=list(map(dac,rgb555(self.a['palettes'][:64])));raw=self.raw
        expected=[colors[(attr&7)*4+c] for attr,t in zip(self.a['attrs'],self.a['tiles']) for c in t]
        actual=[raw[11960+(raw[11520+i]&7)*16+c] for i in range(320) for b in raw[i*32:(i+1)*32] for c in (b>>4,b&15)]
        self.assertEqual(actual,expected)
        self.assertEqual(raw[11880:11960],(ROOT/'default/bottle-east/14.bin').read_bytes()[11880:11960])
        self.assertEqual([i for i,v in enumerate(self.a['physical']) if v==0xa6],[33,43])
    def test_only_room20_expected_regions_changed_geometry_and_other_records_exact(self):
        records=[]
        for i in range(32):
            raw=(OUT/f'{i:02X}.bin').read_bytes();old=(ROOT/f'default/bottle-east/{i:02X}.bin').read_bytes();records.append(raw)
            self.assertEqual(hashlib.sha256(old).hexdigest(),self.m['input_record_sha256'][i]);self.assertEqual((ROOT/f'default/bottle-spiked/{i:02X}.bin').read_bytes() if i in (15,21) else (ROOT/f'default/bottle-button/{i:02X}.bin').read_bytes() if i==25 else (ROOT/f'default/bottle-south/{i:02X}.bin').read_bytes() if i==24 else raw,(ROOT/f'default/bottle/{i:02X}.bin').read_bytes())
            if i!=20:self.assertEqual(raw,old)
            else:
                expected=bytearray(old)
                for start,size in ((0,10240),(11520,320),(11960,128),(13568,self.m['atlas_directory_bytes']),(16000,self.m['atlas_fallback_bytes']),(18552,10)):
                    expected[start:start+size]=raw[start:start+size]
                self.assertEqual(raw,expected);self.assertNotEqual(raw[15500:15502],b'BS')
            self.assertEqual(len(raw),21659)
        self.assertEqual((OUT/'BOTTLE.DAT').read_bytes(),b''.join(records));self.assertLess(13568+self.m['atlas_directory_bytes'],15500);self.assertLess(16000+self.m['atlas_fallback_bytes'],18552)
if __name__=='__main__':unittest.main(verbosity=2)
