"""Source room35 beetle poses, paired door objects and source backgrounds."""
import hashlib,json,unittest
from export_bottle_stalfos import ROOT,source
from export_ladx import dac
from room_assets import rgb555,pixels
from pack_sprites import restore
OUT=ROOT/'default/bottle-spiked'
class SpikedAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.m=json.loads((OUT/'manifest.json').read_text())
    def test_original_bg_pixels_and_paired_door_templates(self):
        for room in self.m['rooms']:
            raw=(OUT/f'{room["index"]:02X}.bin').read_bytes();a,_=source(room['room']);colors=list(map(dac,rgb555(a['palettes'][:64])));pal=raw[11960:12088]
            expected=[colors[(attr&7)*4+c] for attr,t in zip(a['attrs'],a['tiles']) for c in t];actual=[pal[(raw[11520+i]&7)*16+c] for i in range(320) for b in raw[i*32:(i+1)*32] for c in (b>>4,b&15)];self.assertEqual(actual,expected)
            for i,p in enumerate(room['source_art']):
                actual=[[pal[(raw[16000+i*132+q*33]&7)*16+c] for b in raw[16001+i*132+q*33:16033+i*132+q*33] for c in (b>>4,b&15)] for q in range(4)];self.assertEqual(actual,p)
        self.assertEqual(self.m['rooms'][0]['cells'],[7,8]);self.assertEqual(self.m['rooms'][1]['cells'],[77,78]);self.assertEqual(self.m['rooms'][0]['objects'][2:],[0x43,0x44]);self.assertEqual(self.m['rooms'][1]['objects'][2:],[0x8c,8])
    def test_four_original_beetle_poses_and_airborne_ground_shadow(self):
        m=self.m['rooms'][0];raw=(OUT/'15.bin').read_bytes();a,_=source(0x35);g=a['g'];colors=list(map(dac,rgb555(g.mem[0xdc50:0xdc90])))
        self.assertEqual(m['source_rows'],[144,145,88,155])
        for i,p in enumerate(m['poses']):
            at=13568+i*150;r=raw[at:at+150];ptr=int.from_bytes(r[148:150],'little');frame=raw[ptr:ptr+128];self.assertEqual(len(frame),128)
            if any(r[4:12]):self.assertEqual(restore(r[12:148]),frame)
            expected={};ox,oy=p['origin']
            for sy,sx,t,f in reversed(p['oam']):
                tile=[*pixels(g.vram[(f>>3)&1][t*16:t*16+16]),*pixels(g.vram[(f>>3)&1][t*16+16:t*16+32])]
                for y in range(16):
                    for x in range(8):
                        c=tile[(15-y if f&64 else y)*8+(7-x if f&32 else x)]
                        if c:expected[sx-ox+x,sy-oy+y]=colors[(f&7)*4+c]
            actual={}
            for y in range(16):
                for x in range(16):
                    b=frame[y*8+x//2];ink=b&15 if x&1 else b>>4
                    if ink:actual[x,y]=raw[11960+ink]
            self.assertEqual(actual,expected);self.assertEqual(expected,{(x,y):c for x,y,c in p['ink']})
        self.assertLess(13568+m['atlas_bytes'],16000)
    def test_other30records_and_all_geometry_links_rosters_preserved(self):
        records=[]
        for i in range(32):
            raw=(OUT/f'{i:02X}.bin').read_bytes();old=(ROOT/f'default/bottle-button/{i:02X}.bin').read_bytes();records.append(raw);self.assertEqual(raw,(ROOT/f'default/bottle/{i:02X}.bin').read_bytes());self.assertEqual(hashlib.sha256(old).hexdigest(),self.m['input_record_sha256'][i])
            if i not in (15,21):self.assertEqual(raw,old)
            self.assertEqual(raw[11880:11960],old[11880:11960]);self.assertEqual(raw[12088:12128],old[12088:12128]);self.assertEqual(len(raw),21659)
        self.assertEqual((OUT/'BOTTLE.DAT').read_bytes(),b''.join(records));self.assertEqual((ROOT/'default/bottle/BOTTLE.DAT').read_bytes(),b''.join(records));self.assertEqual(records[21][18552:18559],bytes([2,80,32,44,128,96,44]))
if __name__=='__main__':unittest.main(verbosity=2)
