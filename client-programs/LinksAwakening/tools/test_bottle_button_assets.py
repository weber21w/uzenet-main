"""Room39 source floor-button/powder art and unchanged record boundaries."""
import hashlib,json,re,unittest
from export_bottle_stalfos import ROOT,source
from export_hideout import object_tiles
from room_assets import rgb555,pixels
from export_ladx import dac
from pack_sprites import restore
from ladx_rooms import assembly_bytes,section
OUT=ROOT/'default/bottle-button'
class ButtonAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.m=json.loads((OUT/'manifest.json').read_text());cls.raw=(OUT/'19.bin').read_bytes();cls.a,_=source(0x39,bytes([144,145,156,147]))
    def tile(self,base):
        raw=self.raw;p=raw[base]&7
        return [raw[11960+p*16+c] for b in raw[base+1:base+33] for c in (b>>4,b&15)]
    def frame(self,index):
        raw=self.raw;at=13000+index*150;r=raw[at:at+150];ptr=int.from_bytes(r[148:150],'little');data=raw[ptr:ptr+128]
        self.assertEqual(len(data),128)
        if any(r[4:12]):self.assertEqual(restore(r[12:148]),data)
        return {(x,y):raw[11960+((data[y*8+x//2]&15) if x&1 else data[y*8+x//2]>>4)] for y in range(16) for x in range(16) if ((data[y*8+x//2]&15) if x&1 else data[y*8+x//2]>>4)}
    def test_source_inheritance_entities_button_and_reward(self):
        self.assertEqual(self.m['inherit_sprite_rows'],[144,145,156,147]);self.assertEqual(self.a['physical'][58],0xaa)
        self.assertEqual(assembly_bytes(section('data/events/dungeons.asm','DungeonEventsTable'))[0x39],0x63)
        text=(ROOT/'disassembly/src/data/chests/indoors_a.asm').read_text();self.assertEqual(re.findall(r'^\s*db\s+(\w+)',text,re.M)[0x39],'CHEST_SMALL_KEY')
        self.assertEqual(self.raw[18552:18565],bytes([4,128,96,102,16,16,45,16,32,45,80,64,134]))
    def test_every_original_bg_pixel_and_all_chest_button_patches(self):
        a=self.a;colors=list(map(dac,rgb555(a['palettes'][:64])));raw=self.raw
        expected=[colors[(attr&7)*4+c] for attr,t in zip(a['attrs'],a['tiles']) for c in t]
        actual=[raw[11960+(raw[11520+i]&7)*16+c] for i in range(320) for b in raw[i*32:(i+1)*32] for c in (b>>4,b&15)]
        self.assertEqual(actual,expected)
        for i,(cell,obj) in enumerate(((28,0xa0),(28,0xa1),(38,0xa0),(38,0xa1))):self.assertEqual([self.tile(16000+i*132+q*33) for q in range(4)],object_tiles(a['g'],cell,obj,colors))
        self.assertEqual([self.tile(18575+q*33) for q in range(4)],object_tiles(a['g'],11,0x0d,colors))
        a['g'].call(0x1eb5)
        self.assertEqual([self.tile(16528+q*33) for q in range(4)],object_tiles(a['g'],58,0xaa,colors))
    def test_original_oam_items_and_all_floating_bob_and_sparkle_composites(self):
        raw=self.raw;g=self.a['g'];colors=list(map(dac,rgb555(g.mem[0xdc50:0xdc90])))
        def decode(oam,ox=80,oy=80):
            result={}
            for sy,sx,t,f in reversed(oam):
                tile=[*pixels(g.vram[(f>>3)&1][t*16:t*16+16]),*pixels(g.vram[(f>>3)&1][t*16+16:t*16+32])]
                for y in range(16):
                    for x in range(8):
                        c=tile[(15-y if f&64 else y)*8+(7-x if f&32 else x)]
                        if c:result[sx-ox+x,sy-oy+y]=colors[(f&7)*4+c]
            return result
        for i,p in enumerate(self.m['poses']):
            self.assertEqual(self.frame(self.m['pose_indices'][i]),decode(p['oam'],*p['origin']))
        bob=(15,15,16,17,17,17,16,15)
        for i,p in enumerate(self.m['floating_poses']):
            flip=64 if i&1 else 0;oam=[[80,84,142,22],[90,84,38,0],[80,76,34,flip],[80,92,34,32|flip]]
            self.assertEqual(p['oam'],oam);self.assertEqual(p['bob'],bob[i]);expected=decode(oam[:1]+oam[2:]);actual={}
            for dx,dy,index in self.m['floating_pieces'][i&1]:
                actual.update({(x+dx,y+dy):c for (x,y),c in self.frame(index).items()})
            self.assertEqual(actual,expected);self.assertEqual(decode(oam),{(x,y):c for x,y,c in p['ink']})
        for i in range(self.m['frame_count']):self.frame(i)
        self.assertLess(13000+self.m['atlas_bytes'],15500)
    def test_unchanged_other_rooms_physics_links_and_switch_metadata(self):
        records=[]
        for i in range(32):
            raw=(OUT/f'{i:02X}.bin').read_bytes();old=(ROOT/f'default/bottle-south/{i:02X}.bin').read_bytes();records.append(raw)
            self.assertEqual((ROOT/f'default/bottle-spiked/{i:02X}.bin').read_bytes() if i in (15,21) else raw,(ROOT/f'default/bottle/{i:02X}.bin').read_bytes())
            self.assertEqual(hashlib.sha256(old).hexdigest(),self.m['input_record_sha256'][i]);self.assertEqual(len(raw),21659)
            if i!=25:self.assertEqual(raw,old)
            else:
                for lo,hi in ((11880,11960),(12088,12128),(15500,16000),(21527,21659)):self.assertEqual(raw[lo:hi],old[lo:hi])
        self.assertEqual((OUT/'BOTTLE.DAT').read_bytes(),b''.join(records))
if __name__=='__main__':unittest.main(verbosity=2)
