import hashlib,unittest
import numpy as np
from pathlib import Path
from psx_assets import Disc
from psx_select import Select,NativeFont,ROSTER

ROOT=Path(__file__).resolve().parents[1]


class SelectionTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.disc=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')))
        cls.exe=cls.disc.get('MK3.EXE');cls.select=Select(cls.disc,cls.exe)
    @classmethod
    def tearDownClass(cls):cls.disc.file.close()

    def test_portraits_use_native_character_mapping(self):
        self.assertEqual([self.select.mugs[n]['address'] for _,n,_ in ROSTER],
            [0x8019a500,0x8019a470,0x8019a4e8,0x8019a530,0x8019a578,0x8019a518,0x8019a488,0x8019a5f0])
        hashes=[]
        for _,native,_ in ROSTER:
            image=self.select.portrait(native)
            # Cyrax's retail mug has one transparent pixel.
            self.assertEqual(image.size,(38,50));self.assertLessEqual((np.array(image)[:,:,3]<255).sum(),1)
            hashes.append(hashlib.sha256(image.tobytes()).hexdigest())
        self.assertEqual(len(set(hashes)),len(ROSTER))

    def test_native_background_has_original_empty_portrait_cells(self):
        image=self.select.image()
        self.assertEqual(image.size,(320,240))
        self.assertEqual(image.getpixel((70,60)),(0,0,0))
        self.assertNotEqual(image.getpixel((30,60)),(0,0,0))

    def test_font_rectangles_match_retail_executable(self):
        font=NativeFont(self.disc,(ROOT/'build/reference/umk3/src/MKTEXT.C').read_text(),self.exe)
        for text in ('SELECT YOUR FIGHTER','KANO','SUB-ZERO','SONYA','LIU KANG','SEKTOR','CYRAX','STRYKER'):
            self.assertIsNotNone(font.text(text).getbbox())
        with self.assertRaises(AssertionError):
            NativeFont(self.disc,(ROOT/'build/reference/umk3/src/MKTEXT.C').read_text(),bytes(len(self.exe)))


if __name__=='__main__':unittest.main()
