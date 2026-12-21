"""Source ROM shutter tiles/event, unchanged initial room and native patches."""
import json,unittest
from pathlib import Path
from compile_rooms import load
from room_assets import pixels,orient,rgb555
from room_pack import read_pack,render_pack
from export_ladx import dac
ROOT=Path(__file__).resolve().parents[1]

class Shutters(unittest.TestCase):
    def test_original_rom_closed_objects_open_room_and_all_patch_pixels(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        self.assertEqual(rom[0x9bfc:0x9c04],bytes([0x35,0x37,0x39,0x3b,0x36,0x38,0x3a,0x3c]))
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        record=next(s['record'] for s in world['slots'] if s['group']=='indoors_a' and s['index']==0x12)
        a=load(rom,world['rooms'][record],1,0x12,0,0,equipped=False);g=a['g']
        palettes=list(map(dac,rgb555(a['palettes'][:64])))
        raw=(ROOT/'default/dungeons/D00-11.bin').read_bytes()
        p=read_pack((ROOT/'default/rooms/packs/1_12_00_0.RPK').read_bytes());original=list(map(dac,render_pack(p).getdata()))
        actual=[]
        for y in range(128):
            for x in range(160):
                cell=y//8*20+x//8;c=(raw[cell*32+y%8*4+x%8//2]>>(0 if x&1 else 4))&15
                actual.append(raw[11960+raw[11520+cell]*16+c])
        self.assertEqual(actual,original)
        for i,(cell,obj) in enumerate(((4,0x35),(5,0x36),(39,0x3b),(49,0x3c))):
            pos=cell//10*16+cell%10;dest=cell//10*64+cell%10*2
            g.write(0xd711+pos,obj);g.wram[2][0x711+pos]=obj;g.setpair(2,0xd711+pos);g.setpair(1,0x9800+dest);g.call(0x3018)
            first=cell//10*40+cell%10*2
            for q,off in enumerate((0,1,32,33)):
                tile=g.vram[0][0x1800+dest+off];attr=g.vram[1][0x1800+dest+off];addr=0x1000+(tile if tile<128 else tile-256)*16
                wanted=[palettes[(attr&7)*4+c] for c in orient(pixels(g.vram[(attr>>3)&1][addr:addr+16]),attr)]
                at=12408+i*132+q*33
                patch=[raw[11960+raw[at]*16+c] for b in raw[at+1:at+33] for c in (b>>4,b&15)]
                self.assertEqual(patch,wanted,(i,q))
                at=12408+(i+4)*132+q*33;native=raw[at:at+33];target=first+(q>>1)*20+(q&1)
                self.assertEqual(native,bytes([raw[11520+target]])+raw[target*32:(target+1)*32])

if __name__=='__main__':unittest.main(verbosity=2)
