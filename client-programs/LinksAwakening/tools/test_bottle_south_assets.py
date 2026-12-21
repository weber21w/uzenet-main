"""Original southern Moblin/chest room with split sprite atlas and switch art."""
import hashlib,json,re,unittest
from export_bottle_stalfos import ROOT,source
from export_hideout import object_tiles,oam_pose
from export_ladx import dac
from room_assets import rgb555,pixels
from pack_sprites import restore
from test_bottle_east_assets import tile,background
OUT=ROOT/'default/bottle-south'
class SouthAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.m=json.loads((OUT/'manifest.json').read_text());cls.raw=(OUT/'18.bin').read_bytes();cls.a,_=source(0x38)
    def test_original_roster_properties_chest_reward_and_sprite_sheets(self):
        self.assertEqual(list(self.a['g'].mem[0xc193:0xc197]),[144,145,156,147])
        self.assertEqual(self.raw[18552:18559],bytes([2,32,96,20,80,64,102]))
        self.assertEqual([i for i,v in enumerate(self.a['physical']) if v==0xa0],[43])
        rewards=re.findall(r'^\s*db\s+(\w+)',(ROOT/'disassembly/src/data/chests/indoors_a.asm').read_text(),re.M)
        self.assertEqual(rewards[0x38],'CHEST_SMALL_KEY')
        for kind,expected in ((20,(18,0,2,8)),(102,(130,0,8,2))):
            g=self.a['g'];g.setpair(0,0);g.setpair(1,kind);g.call(0x4871,3)
            self.assertEqual(tuple(g.read(at) for at in (0xc340,0xc350,0xc360,0xc430)),expected)
    def test_original_bg_closed_open_chest_and_every_switch_transition(self):
        raw=self.raw;pal=raw[11960:12088];a=self.a
        expected=[c for attr,t in zip(a['attrs'],a['tiles']) for c in [list(map(dac,rgb555(a['palettes'][:64])))[(attr&7)*4+v] for v in t]]
        actual=[pal[(raw[11520+i]&7)*16+c] for i in range(320) for b in raw[i*32:(i+1)*32] for c in (b>>4,b&15)]
        self.assertEqual(actual,expected);self.assertEqual([v&128 for v in raw[11520:11840]],[v&128 for v in a['attrs']])
        colors=list(map(dac,rgb555(a['palettes'][:64])))
        for base,obj in ((18575,0xa0),(21527,0xa1)):
            self.assertEqual([tile(raw,pal,base+q*33) for q in range(4)],object_tiles(a['g'],43,obj,colors))
        base=[[pal[(raw[11520+i]&7)*16+c] for b in raw[i*32:(i+1)*32] for c in (b>>4,b&15)] for i in range(320)]
        patches=[[tile(raw,pal,17000+k*132+q*33) for q in range(4)] for k in range(6)]
        for direction in self.m['switch_transitions']:
            a,_=source(0x38);g=a['g'];g.write(0xd6fb,direction['initial_state'])
            for stage in (7,9):g.r[7]=stage;g.call(0x1ed7)
            for f in direction['frames']:
                g.r[7]=f['input_stage'];g.call(0x1ed7);scene=base.copy()
                for cell,kind in self.m['switch_cells']:
                    for q in range(4):scene[cell//10*40+cell%10*2+q//2*20+q%2]=patches[f['patches'][kind]][q]
                self.assertEqual([c for t in scene for c in t],background(a,g),(direction['initial_state'],f['input_stage']))
    def frame(self,index):
        at=self.m['directory_locations'][index];r=self.raw[at:at+150];ptr=int.from_bytes(r[148:150],'little');frame=self.raw[ptr:ptr+128]
        self.assertEqual(len(frame),128)
        if any(r[4:12]):self.assertEqual(restore(r[12:148]),frame)
        return frame
    def test_original_full_moblin_oam_composites_and_all_relocated_fallbacks(self):
        g=source(0x38)[0]['g'];pal=self.raw[11960:12088]
        for variant,parts in enumerate(self.m['poses']):
            oam,expected=oam_pose(g,0xf0,variant);self.assertEqual(oam,self.m['source_poses'][variant]['oam']);actual={}
            for dx,dy,index in parts:
                frame=self.frame(index)
                for y in range(16):
                    for x in range(16):
                        b=frame[y*8+x//2];ink=b&15 if x&1 else b>>4
                        if ink:actual[x+dx,y+dy]=pal[ink]
            self.assertEqual(actual,expected,variant)
        for name in ('switch','key'):
            pose=self.m[name+'_pose'];frame=self.frame(self.m[name+'_frame']);actual={}
            for y in range(16):
                for x in range(16):
                    b=frame[y*8+x//2];ink=b&15 if x&1 else b>>4
                    if ink:actual[x,y]=pal[ink]
            self.assertEqual(actual,{(x,y):c for x,y,c in pose['ink']},name)
        self.assertEqual(self.m['frame_count'],22);self.assertLessEqual(18707+self.m['fallback_bytes'],21527)
        self.assertLess(12512+19*150,15500);self.assertLess(17800+(self.m['frame_count']-19)*150,18552)
    def test_unchanged_records_geometry_links_and_switch_metadata(self):
        records=[]
        for i in range(32):
            raw=(OUT/f'{i:02X}.bin').read_bytes();old=(ROOT/f'default/bottle-mimic/{i:02X}.bin').read_bytes();records.append(raw)
            self.assertEqual((ROOT/f'default/bottle-spiked/{i:02X}.bin').read_bytes() if i in (15,21) else (ROOT/f'default/bottle-button/{i:02X}.bin').read_bytes() if i==25 else raw,(ROOT/f'default/bottle/{i:02X}.bin').read_bytes())
            self.assertEqual(hashlib.sha256(old).hexdigest(),self.m['input_record_sha256'][i]);self.assertEqual(len(raw),21659)
            if i!=24:self.assertEqual(raw,old)
            else:
                self.assertEqual(raw[11880:11960],old[11880:11960]);self.assertEqual(raw[12088:12128],old[12088:12128]);self.assertEqual(raw[15500:16000],old[15500:16000])
        self.assertEqual((OUT/'BOTTLE.DAT').read_bytes(),b''.join(records))
        for p in range(8):self.assertEqual(list(self.raw[11960+p*16+4:11960+p*16+16]),[31,0,104,175,156,74,11,30,0,7,225,175])
if __name__=='__main__':unittest.main(verbosity=2)
