import unittest
from pathlib import Path
from psx_assets import Disc,Fighter
from psx_title import Title,source_logo
from source_victory import recipe

ROOT=Path(__file__).resolve().parents[1]


class TitleVictoryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.disc=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')))
        cls.exe=cls.disc.get('MK3.EXE')
    @classmethod
    def tearDownClass(cls):cls.disc.file.close()

    def test_title_module_uses_original_palette_tiles_and_coordinates(self):
        image=Title(self.disc).image()
        self.assertEqual(image.size,(320,240))
        self.assertEqual(image.getbbox(),(25,24,279,225))
        self.assertEqual(image.getpixel((0,0)),(0,0,0))

    def test_source_logo_decodes_cmyk_composite_without_wrapped_rows(self):
        image=source_logo()
        self.assertEqual(image.size,(1333,1000))
        self.assertEqual(image.getbbox(),(72,87,1273,908))
        self.assertEqual(image.getpixel((0,0)),(0,0,0))
        self.assertEqual(image.getpixel((333,500)),(144,144,144))

    def test_native_victory_parts_and_per_fighter_sleeps(self):
        for name,slot,count,ticks in [('KANO',1,10,[4]*10),('SUBZERO',2,4,[5]*4),
                ('SONYA',3,8,[5,5,17]+[4]*5),('LKANG',5,15,[5]*15)]:
            fighter=Fighter(self.disc.get(f'{name}/{name}.BIN'),self.exe)
            frames,actual=recipe(fighter,slot)
            self.assertEqual(len(frames),count);self.assertEqual(actual,ticks)
            self.assertTrue(all(fighter.image(f).getbbox() for f in frames))


if __name__=='__main__':unittest.main()
