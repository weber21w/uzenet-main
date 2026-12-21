"""Independent original-ROM recoil physics and SPI-only renderer guards."""
import unittest
from pathlib import Path
from room_assets import AssetGB
from test_scanout import symbols,AVR
ROOT=Path(__file__).resolve().parents[1]


class ProjectileSource(unittest.TestCase):
    def test_full_span_blitter_pixels_guards_and_saved_registers(self):
        s=symbols('combat');cases=0
        for stride,starts in ((4,(0,)),(8,(0,2,4,6,8))):
            for start in starts:
                for rows in range(1,9):
                    for flags in (0,64,128,192):
                        for pattern in (0,1,2):
                            cpu=AVR('combat');flash=(ROOT/'default/combat/combat.bin').read_bytes();cpu.flash[:len(flash)]=flash
                            source=bytes(0 if pattern==0 else 255 if pattern==1 else (i*37+19)&255 for i in range(128))
                            backdrop=bytes((i*53+137)&255 for i in range(32));cpu.mem[0x1100:0x1180]=source
                            cpu.mem[0x11ff:0x1221]=bytes([165])+backdrop+bytes([165])
                            for i in (*range(2,18),28,29):cpu.r[i]=(i*7)&255
                            cpu.setword(24,0x1100);cpu.setword(22,0x1200);cpu.r[20]=start;cpu.r[18]=0;cpu.r[16]=8;cpu.r[14]=flags;cpu.r[12]=rows;cpu.r[10]=stride
                            saved={i:cpu.r[i] for i in (*range(2,18),28,29)};cpu.run(s['BlitRows'],-1)
                            expected=bytearray(backdrop)
                            for y in range(rows):
                                for x in range(8):
                                    byte=source[y*stride+(start+x)//2];c=(byte>>(0 if (start+x)&1 else 4))&15
                                    at=y*4+x//2;shift=0 if x&1 else 4;old=(expected[at]>>shift)&15
                                    if c and not(flags&128 and old&12==8):expected[at]=(expected[at]&~(15<<shift))|((c|8 if flags&64 else c)<<shift)
                            self.assertEqual(cpu.mem[0x1200:0x1220],expected,(stride,start,rows,flags,pattern))
                            self.assertEqual(cpu.mem[0x11ff],165);self.assertEqual(cpu.mem[0x1220],165)
                            self.assertEqual(cpu.mem[0x1100:0x1180],source);self.assertEqual(cpu.r[1],0)
                            self.assertEqual({i:cpu.r[i] for i in saved},saved);cases+=1
        self.assertEqual(cases,576)

    def test_original_recoil_z_trajectory_and_arrow_spin(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes();g=AssetGB(rom)
        g.mem[0xc320]=16;g.mem[0xfff9]=0;g.setpair(0,0)
        for tick in range(1,24):
            g.call(0x6b7b,3)
            z=g.mem[0xc310];z=z-256 if z&128 else z
            self.assertEqual(z,tick*(17-tick)//16,tick)
        gb_to_native=(3,2,1,0)
        self.assertEqual(tuple(gb_to_native[x] for x in rom[3*0x4000+0x2b48:3*0x4000+0x2b4c]),(3,0,2,1))

    def test_spi_profile_excludes_legacy_tile_scanout(self):
        s=symbols('combat')
        for name in ('vm14_lut_flash','live_fallback','render_tile_line_2bpp','next_tile_line'):
            self.assertNotIn(name,s)
        for name in ('live_render','live_blank','text_frame_end','sub_video_mode14'):
            self.assertIn(name,s)


if __name__=='__main__':unittest.main(verbosity=2)
