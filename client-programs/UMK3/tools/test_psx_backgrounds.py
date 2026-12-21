import struct,unittest
from pathlib import Path
import numpy as np
from psx_assets import Disc
from psx_backgrounds import Arena,OVERLAY_BASE,STAGES,rgba_palette,texture_page
from source_arena_effects import recover as recover_effect,image as effect_image
from PIL import Image


def sixbit(values):
    padding=(-len(values))%4;values=values+[0]*padding;raw=bytearray()
    for a,b,c,d in zip(values[::4],values[1::4],values[2::4],values[3::4]):
        raw.extend(((a<<2)|(b>>4),((b&15)<<4)|(c>>2),((c&3)<<6)|d))
    return struct.pack('<I',(padding<<30)|(3<<24)|(len(raw)+4))+raw


class BackgroundTests(unittest.TestCase):
    def test_ps1_palette_channels_and_transparent_black(self):
        self.assertEqual(rgba_palette([0,31,31<<5,31<<10,32767,32768]).tolist(),
            [[0,0,0,0],[255,0,0,255],[0,255,0,255],[0,0,255,255],[255,255,255,255],[0,0,0,255]])

    def test_complete_sixbit_page(self):
        data=sixbit([31,7]*2048)
        self.assertEqual(texture_page(data,0),bytes([7])*65536)

    def test_incomplete_unused_page_tail(self):
        data=sixbit([31,7]*2047+[63,1])
        self.assertEqual(texture_page(data,0),bytes([7])*65504)

    def test_incomplete_live_page_rejected(self):
        with self.assertRaises(AssertionError):texture_page(sixbit([31,7]),0)

    def test_tile_flip_and_native_origin(self):
        a=Arena.__new__(Arena);a.key='fixture';a.ceiling=4
        a.planes=[dict(module=0,x=1,y=6,world=3,plane=0)]
        a.pages=[np.zeros((256,256),np.uint8)];a.pages[0][:2,:2]=[[1,2],[3,4]];a.page_lengths=[65536]
        a.palette=lambda address:np.array([[0,0,0,0],[10,0,0,255],[20,0,0,255],[30,0,0,255],[40,0,0,255]],np.uint8)
        a.exe_word=lambda address:0
        for flags,expected in [(0,[[10,20],[30,40]]),(16,[[20,10],[40,30]]),(32,[[30,40],[10,20]]),(48,[[40,30],[20,10]])]:
            a.data=struct.pack('<HHIIII',320,240,1,OVERLAY_BASE+20,OVERLAY_BASE+30,0)+struct.pack('<hhHHH',0,0,0,flags,0)+struct.pack('<5H',0,0,0,2,2)
            self.assertEqual(np.asarray(a.plane_image(0))[2:4,94:96,0].tolist(),expected)

    def test_all_native_module_selections_and_visible_floor_indices(self):
        root=Path(__file__).resolve().parents[1]
        d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')));exe=d.get('MK3.EXE')
        offsets=[0x1090,0x160c,0x11a4,0xa30,0x1530,0x6ac,0xfb0,0x874,0x8bc,0xadc,0x1849c]
        grounds=[229,224,224,221,220,218,220,220,217,224,212]
        self.addCleanup(d.file.close)
        for i in range(len(STAGES)):
            a=Arena(d,exe,i);self.assertEqual(a.start,offsets[i]);self.assertEqual(a.ground,grounds[i]);a.image()
        d.file.close()

    def test_native_overlap_priority_and_equal_priority_order(self):
        a=Arena.__new__(Arena);a.key='priority';a.ceiling=0
        a.planes=[dict(module=0,x=0,y=0,world=0,plane=0)]
        a.pages=[np.zeros((256,256),np.uint8)];a.pages[0][:2,:2]=1;a.pages[0][:2,2:4]=2;a.page_lengths=[65536]
        a.palette=lambda address:np.array([[0,0,0,0],[10,0,0,255],[20,0,0,255]],np.uint8)
        a.exe_word=lambda address:0
        for z,expected in [(9,20),(1,10)]:
            a.data=struct.pack('<HHIIII',320,240,2,OVERLAY_BASE+20,OVERLAY_BASE+40,0)
            a.data+=struct.pack('<hhHHH',0,0,1,0,0)+struct.pack('<hhHHH',0,0,z,0,1)
            a.data+=struct.pack('<5H',0,0,0,2,2)+struct.pack('<5H',0,2,0,2,2)
            self.assertTrue(np.all(np.asarray(a.plane_image(0))[:2,96:98,0]==expected))

    def test_native_effect_tables_scripts_and_timing(self):
        root=Path(__file__).resolve().parents[1];disc=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')))
        self.addCleanup(disc.file.close);exe=disc.get('MK3.EXE')
        for stage,rate,count,plane in [(3,5,8,3),(8,4,6,6)]:
            a=Arena(disc,exe,stage);effect=recover_effect(a)
            self.assertEqual((effect['rate'],effect['count'],effect['plane'],effect['phase_at_entry']),(rate,count,plane,1))
            self.assertEqual(len(effect['images']),count)
            for image in effect['images']:self.assertGreater(np.count_nonzero(np.asarray(image)[:,:,3]),20)

    def test_dynamic_torch_list_uses_native_wall_scroll_origin(self):
        root=Path(__file__).resolve().parents[1];disc=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')))
        self.addCleanup(disc.file.close);a=Arena(disc,disc.get('MK3.EXE'),8)
        self.assertNotIn(6,a.order);self.assertIn(6,a.draw_order)
        self.assertEqual(a.draw_world[6],1);self.assertEqual(a.worlds[1],320)
        self.assertEqual([e['flip'] for e in recover_effect(a)['entries']],[False,False,True,True])

    def test_effect_anchor_and_mirroring_follow_ganiof(self):
        a=Arena.__new__(Arena);a.ceiling=3;a.worlds=[7];a.draw_world={0:0}
        pixels=np.zeros((3,6,4),np.uint8);pixels[:]=[10,0,0,255];pixels[:,0,0]=20
        effect=dict(origins=[(4,2,1,2),(6,3,2,4)],images=[None,Image.fromarray(pixels)],entries=[dict(x=20,y=30,flip=False,plane=0)])
        self.assertEqual(effect_image(a,effect,1).getbbox(),(108,25,114,28))
        effect['entries'][0]['flip']=True
        image=effect_image(a,effect,1)
        self.assertEqual(image.getbbox(),(107,25,113,28));self.assertEqual(image.getpixel((112,25))[0],20)


if __name__=='__main__':unittest.main()
