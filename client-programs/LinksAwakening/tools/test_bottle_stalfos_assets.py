"""Validate staged Stalfos/key records against original loader and OAM bytes."""
import json,unittest
from pathlib import Path
from export_bottle_stalfos import source,ROOT,ATLAS,LOCK_PATCH
from room_assets import pixels,rgb555
from export_ladx import dac
from ladx_rooms import assembly_bytes,section
OUT=ROOT/'default/bottle-stalfos'
class StalfosAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.m=json.loads((OUT/'manifest.json').read_text());cls.raw=(OUT/'12.bin').read_bytes()
        torch,_=source(0x31);cls.a,cls.record=source(0x32,bytes(torch['g'].mem[0xc193:0xc197]))
    def test_inherited_room_sheet_is_resolved_from_the_real_predecessor(self):
        unresolved,_=source(0x32)
        self.assertFalse(any(unresolved['g'].vram[0][0x4a*16:0x50*16]))
        self.assertEqual(self.m['inherited_sprite_rows'],[144,145,156,147])
        self.assertTrue(any(self.a['g'].vram[0][0x4a*16:0x50*16]))
    def test_original_entities_event_geometry_and_all_other_records(self):
        self.assertEqual([e['id'] for e in self.m['entities']],[30,26])
        self.assertEqual(assembly_bytes(section('data/events/dungeons.asm','DungeonEventsTable'))[0x32],0x81)
        self.assertEqual(self.raw[18552:18559],bytes([2,64,48,30,80,48,26]))
        records=[]
        for i in range(32):
            data=(OUT/f'{i:02X}.bin').read_bytes();old=(ROOT/f'default/bottle/{i:02X}.bin').read_bytes();records.append(data)
            self.assertEqual(len(data),len(old));self.assertEqual(data[11880:11960],old[11880:11960]);self.assertEqual(data[12088:12128],old[12088:12128])
            if i not in (2,3,14,15,16,18,19,20,21,24,25):self.assertEqual(data,old)
        self.assertEqual((OUT/'BOTTLE.DAT').read_bytes(),b''.join(records))
        for entity in (26,30):
            g=self.a['g'];g.setpair(0,0);g.setpair(1,entity);g.call(0x4871,3)
            self.assertEqual(g.read(0xc360),2)
    def test_original_background_and_bottom_lock_patch_pixels(self):
        colors=list(map(dac,rgb555(self.a['palettes'][:64])));raw=self.raw
        expected=[colors[(attr&7)*4+c] for attr,tile in zip(self.a['attrs'],self.a['tiles']) for c in tile]
        actual=[raw[11960+(raw[11520+i]&7)*16+c] for i in range(320) for b in raw[i*32:(i+1)*32] for c in (b>>4,b&15)]
        self.assertEqual(actual,expected)
        for p in range(8):
            self.assertEqual(list(raw[11960+p*16+4:11960+p*16+10]),[31,0,104,175,156,74])
            self.assertEqual(list(raw[11960+p*16+12:11960+p*16+16]),[0,7,225,175])
    def test_all_eight_original_oam_poses_and_raster_pixels(self):
        g=self.a['g'];obj=list(map(dac,rgb555(self.a['palettes'][64:128])))
        body=section('code/entities/06_stalfos_aggressive.asm','StalfosAggressiveSpriteVariants')
        for name,value in (('OAM_GBC_PAL_0',0),('OAMF_PAL0',0),('OAMF_XFLIP',32)):body=body.replace(name,f'${value:02X}')
        tables=[assembly_bytes(body)[:12],assembly_bytes(section('code/entities/15_stalfos_evasive.asm','StalfosEvasive2SpriteVariants'))[:12]]
        for i,p in enumerate(self.m['source_poses']):
            if i<6:
                q=tables[i//3][(i%3)*4:(i%3+1)*4];expected_oam=[[80,80,q[0],q[1]],[80,88,q[2],q[3]]]
            elif i==6:expected_oam=[[80,84,0xca,0x17]]
            else:expected_oam=[[90,84,0x26,0]]
            self.assertEqual(p['oam'],expected_oam,i);expected={}
            ox,oy=p['origin']
            for sy,sx,tile,flags in reversed(expected_oam):
                data=[*pixels(g.vram[(flags>>3)&1][tile*16:tile*16+16]),*pixels(g.vram[(flags>>3)&1][tile*16+16:tile*16+32])]
                for y in range(16):
                    for x in range(8):
                        c=data[(15-y if flags&64 else y)*8+(7-x if flags&32 else x)]
                        if c:expected[sx-ox+x,sy-oy+y]=obj[(flags&7)*4+c]
            self.assertEqual({(x,y):c for x,y,c in p['ink']},expected,i)
            record=self.raw[ATLAS+i*150:ATLAS+(i+1)*150];pointer=int.from_bytes(record[148:150],'little');frame=self.raw[pointer:pointer+128];actual={}
            for y in range(16):
                for x in range(16):
                    c=frame[y*8+x//2];c=c&15 if x&1 else c>>4
                    if c:actual[x,y]=self.raw[11960+c]
            self.assertEqual(actual,expected,i)
        self.assertLessEqual(ATLAS+self.m['atlas_bytes'],LOCK_PATCH)
    def test_first_locked_door_is_paired_in_the_original_two_rooms(self):
        for room,macro in ((0x31,0xee),(0x30,0xef)):
            a,r=source(room);self.assertIn([0x30 if room==0x31 else 0x39,macro],r['commands'])
        self.assertEqual(self.m['source_key_spawn'],dict(x=32,y=44,z=112))
if __name__=='__main__':unittest.main(verbosity=2)
