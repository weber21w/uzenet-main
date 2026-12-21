"""Original west Small Key door art through every torch lighting stage."""
import json,unittest
from pathlib import Path
from export_bottle_stalfos import ROOT,source
from export_hideout import object_tiles
class LockArt(unittest.TestCase):
    def test_closed_and_open_west_door_source_pixels_at_four_light_levels(self):
        folder=ROOT/'default/bottle-lock-stage';m=json.loads((folder/'manifest.json').read_text());raw=(folder/'11.bin').read_bytes()
        a,record=source(0x31);self.assertIn([0x30,0xee],record['commands'])
        for level,colors in enumerate(m['source_palette_stages']):
            pal=raw[13900+level*128:13900+(level+1)*128]
            for index,patch in enumerate(m['lock_patches']):
                expected=object_tiles(a['g'],patch['cell'],patch['object'],colors);actual=[]
                for q in range(4):
                    at=m['lock_patch_base']+index*132+q*33;p=raw[at]&7;inks=[]
                    for b in raw[at+1:at+33]:inks.extend((b>>4,b&15))
                    actual.append([pal[p*16+c] for c in inks])
                self.assertEqual(actual,expected,(level,index))
        for i in range(32):
            data=(folder/f'{i:02X}.bin').read_bytes();old=(ROOT/f'default/dungeons/D01-{i:02X}.bin').read_bytes()
            self.assertEqual(data[11880:11960],old[11880:11960]);self.assertEqual(data[12088:12128],old[12088:12128])
if __name__=='__main__':unittest.main(verbosity=2)
