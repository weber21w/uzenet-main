"""Original following OAM colors, room palette reservations and linked SPI reads."""
import json,unittest
from pathlib import Path
from unittest.mock import patch
from test_scanout import symbols
from check_spi_scanout import SPI
ROOT=Path(__file__).resolve().parents[1]
class BowAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.m=json.loads((ROOT/'default/bowwow/manifest.json').read_text());cls.data=(ROOT/'default/combat/BOWWOW.DAT').read_bytes()
    def test_all_seven_poses_retain_original_oam_pixels(self):
        self.assertEqual(len(self.data),448)
        for frame,source in enumerate(self.m['source_poses']):
            v=[(0,0,175,225)[(b>>shift)&3] for b in self.data[frame*64:(frame+1)*64] for shift in (6,4,2,0)]
            # Packed color 1 is opaque black, distinct from transparent color 0.
            actual={}
            for j,b in enumerate(self.data[frame*64:(frame+1)*64]):
                for n,shift in enumerate((6,4,2,0)):
                    c=(b>>shift)&3
                    if c:actual[((j*4+n)%16,(j*4+n)//16)]=(0,0,175,225)[c]
            self.assertEqual(actual,{(x,y):c for x,y,c in source['ink']},frame)
    def test_blue_ink_preserves_every_room_background_and_other_actor_classes(self):
        fallback=set()
        for room,variant in enumerate(self.m['palette_variants']):
            raw=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes();ink=(14,13,4)[variant]
            if variant<2:self.assertTrue(all(raw[11960+p*16+ink]==225 for p in range(8)))
            else:
                self.assertFalse(any((b>>4)==4 or (b&15)==4 for b in raw[:10240]))
                kinds={raw[18553+i*3+2] if i<4 else raw[12128+(i-4)*3+2] for i in range(raw[18552])};fallback|=kinds
        self.assertLessEqual(fallback,{110,124,126,204,61,45})
        data=(ROOT/'default/combat/SPRITES.DAT').read_bytes()
        for frame in (*range(29),*range(33,41),48,49,50,*range(93,101),*range(137,146)):
            at=int.from_bytes(data[frame*150+148:frame*150+150],'little')-0x6c00
            self.assertFalse(any(b>>4==4 or b&15==4 for b in data[at:at+128]),frame)
    def test_spare_sprite_space_does_not_overlap_music_or_effects(self):
        base=self.m['base'];self.assertEqual(base,0x6c00+len((ROOT/'default/combat/SPRITES.DAT').read_bytes()))
        self.assertLessEqual(base+len(self.data),0xf000)
        sfx=json.loads((ROOT/'default/combat/sfx.json').read_text());bark=next(v for v in sfx if v['name']=='BARK')
        self.assertEqual((bark['channel'],bark['request']),(1,24));self.assertLessEqual(0xf4e0+len((ROOT/'default/combat/SFX.DAT').read_bytes()),65536)
    def test_linked_palette_luts_and_receive_latches_for_all_packed_bytes(self):
        build=ROOT/'default/chain-field';flash=(build/'combat.bin').read_bytes()
        class Receiver(SPI):
            def io_read(self,port):
                assert self.cycles>self.ready
                return super().io_read(port)
        with patch('test_scanout.artifact',lambda profile,suffix:build/('combat'+suffix)):
            sy=symbols('field');self.assertEqual(sy['bow_expand']&511,0)
            for variant,blue in enumerate((14,13,4)):
                colors=(0,5,7,blue)
                for start in range(0,256,16):
                    cpu=Receiver('field');cpu.flash[:len(flash)]=flash;v=bytes(range(start,start+16));cpu.ram[0x4000:0x4010]=v
                    cpu.mem[0xfff:0x1021]=bytes([165])*34;cpu.r[24]=0;cpu.setword(22,0x4000);cpu.setword(20,0x1000);cpu.setword(18,sy['bow_expand']+variant*512);cpu.r[16]=4
                    cpu.run(sy['ReadPackedRows'],-1)
                    expected=bytes(c for b in v for c in (colors[b>>6]*16+colors[(b>>4)&3],colors[(b>>2)&3]*16+colors[b&3]))
                    self.assertEqual(cpu.mem[0x1000:0x1020],expected);self.assertEqual(cpu.mem[0xfff],165);self.assertEqual(cpu.mem[0x1020],165)
                    self.assertEqual(cpu.r[1],0);self.assertFalse(cpu.selected)
if __name__=='__main__':unittest.main(verbosity=2)
