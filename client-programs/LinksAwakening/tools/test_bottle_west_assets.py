"""Staged west-room pixels, placements and door transitions from original ROM."""
import hashlib,json,unittest
from export_bottle_stalfos import ROOT,source
from export_hideout import object_tiles
from export_ladx import dac
from room_assets import rgb555,pixels
from ladx_rooms import assembly_bytes,section
OUT=ROOT/'default/bottle-west'
class WestAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.m=json.loads((OUT/'manifest.json').read_text());cls.raw=(OUT/'10.bin').read_bytes()
        torch=source(0x31)[0];cls.a,cls.record=source(0x30,bytes(torch['g'].mem[0xc193:0xc197]))
    def test_authored_six_entities_properties_and_kill_event(self):
        expected=bytes([6,16,16,39,128,16,39,16,96,39,128,96,39,48,48,25,96,48,25])
        self.assertEqual(self.raw[18552:18552+len(expected)],expected)
        self.assertEqual(assembly_bytes(section('data/events/dungeons.asm','DungeonEventsTable'))[0x30],0x21)
        g=self.a['g']
        for kind,properties in ((25,(2,0,1,17)),(39,(2,130,4,82))):
            g.setpair(0,0);g.setpair(1,kind);g.call(0x4871,3)
            self.assertEqual(tuple(g.read(at) for at in (0xc340,0xc350,0xc360,0xc430)),properties)
    def test_both_sides_of_key_lock_and_top_shutter_source_macros(self):
        self.assertIn([0x39,0xef],self.record['commands']);self.assertIn([4,0xf0],self.record['commands'])
        self.assertIn([0x30,0xee],source(0x31)[1]['commands'])
        opened=assembly_bytes(section('code/bank2.asm','OpenDoorObjectIdsTable'))
        closed=assembly_bytes(section('code/bank2.asm','ClosedShutterDoorObjectIdsTable'))
        self.assertEqual((opened[4],opened[12]),(0x43,0x44));self.assertEqual((closed[0],closed[4]),(0x35,0x36))
    def test_every_background_and_object_patch_at_all_four_original_light_levels(self):
        raw=self.raw;g=self.a['g']
        for level,darkness in enumerate((8,4,0,2)):
            g.write(0xc3cc,darkness);g.write(0xc3cd,darkness);g.call(0x53cf if darkness else 0x5366,0x21)
            colors=list(map(dac,rgb555(g.mem[0xdc10:0xdc50])));self.assertEqual(colors,self.m['source_palette_stages'][level])
            pal=raw[14500+level*128:14500+(level+1)*128]
            expected=[colors[(attr&7)*4+c] for attr,tile in zip(self.a['attrs'],self.a['tiles']) for c in tile]
            actual=[pal[(raw[11520+i]&7)*16+c] for i in range(320) for b in raw[i*32:i*32+32] for c in (b>>4,b&15)]
            self.assertEqual(actual,expected,('background',darkness))
            for base,patches in ((12408,self.m['patches']),(16000,self.m['locks'])):
                for i,p in enumerate(patches):
                    expected=object_tiles(g,p['cell'],p['object'],colors);actual=[]
                    for q in range(4):
                        at=base+i*132+q*33;inks=[c for b in raw[at+1:at+33] for c in (b>>4,b&15)]
                        actual.append([pal[(raw[at]&7)*16+c] for c in inks])
                    self.assertEqual(actual,expected,(darkness,i,base))
    def test_original_trap_and_keese_oam_rasters_and_common_effect_inks(self):
        g=self.a['g'];colors=list(map(dac,rgb555(self.a['palettes'][64:128])));raw=self.raw
        for i,(tile,palette) in enumerate(((0x50,2),(0x42,0),(0x40,0))):
            expected_oam=[[80,80,tile,palette],[80,88,tile,palette|32]]
            self.assertEqual(self.m['source_poses'][i]['oam'],expected_oam);expected={}
            for sy,sx,t,flags in reversed(expected_oam):
                data=[*pixels(g.vram[0][t*16:t*16+16]),*pixels(g.vram[0][t*16+16:t*16+32])]
                for y in range(16):
                    for x in range(8):
                        c=data[y*8+(7-x if flags&32 else x)]
                        if c:expected[sx-80+x,sy-80+y]=colors[(flags&7)*4+c]
            at=13568+i*150;ptr=int.from_bytes(raw[at+148:at+150],'little');frame=raw[ptr:ptr+128]
            for level in range(4):
                pal=raw[14500+level*128:14500+(level+1)*128];actual={}
                for y in range(16):
                    for x in range(16):
                        b=frame[y*8+x//2];c=b&15 if x&1 else b>>4
                        if c:actual[x,y]=pal[c]
                self.assertEqual(actual,expected,(i,level))
                for p in range(8):self.assertEqual(list(pal[p*16+12:p*16+16]),[0,7,225,175])
    def test_geometry_links_other_records_and_nonoverlapping_payloads(self):
        records=[]
        for i in range(32):
            data=(OUT/f'{i:02X}.bin').read_bytes();live=(ROOT/f'default/bottle/{i:02X}.bin').read_bytes();records.append(data)
            self.assertEqual(len(data),21659);
            if i not in (2,3,14,15,16,18,19,20,21,24,25):self.assertEqual(hashlib.sha256(live).hexdigest(),self.m['input_record_sha256'][i])
            self.assertEqual(data[11880:11960],live[11880:11960]);self.assertEqual(data[12088:12128],live[12088:12128])
            if i not in (2,3,14,15,16,18,19,20,21,24,25):self.assertEqual(data,live)
        self.assertEqual((OUT/'BOTTLE.DAT').read_bytes(),b''.join(records));self.assertLessEqual(13568+self.m['atlas_bytes'],14500)
        self.assertLessEqual(14500+512,16000);self.assertLessEqual(16000+4*132,18552)
if __name__=='__main__':unittest.main(verbosity=2)
