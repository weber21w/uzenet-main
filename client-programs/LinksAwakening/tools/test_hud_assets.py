"""Compare packed HUD graphics with executed original ROM draw commands."""
import unittest
from pathlib import Path
from hud_assets import PALETTE
from original_hud import render

ROOT=Path(__file__).resolve().parents[1]

class HudTests(unittest.TestCase):
    def test_original_status_bar(self):
        raw=(ROOT/'default/combat/BEDROOM.DAT').read_bytes()
        font=(ROOT/'default/combat/TEXTFONT.DAT').read_bytes()
        for health,money in ((0,0),(1,9),(2,10),(3,99),(4,100),(5,123),(6,999)):
            for equipment in range(4):
                with self.subTest(health=health,money=money,equipment=equipment):
                    tiles=bytearray(raw[10240:11520])
                    def put(cell,glyph):tiles[cell*32:(cell+1)*32]=font[glyph*32:(glyph+1)*32]
                    for item in range(2):
                        if equipment&(1<<item):
                            for offset,glyph in zip((0,20,21,22),((175,176,177,178) if item==0 else (173,174,177,178))):
                                put(1+item*5+offset,glyph)
                    for i in range(3):put(13+i,160 if health>=i*2+2 else 161 if health==i*2+1 else 162)
                    for cell,digit in zip((30,31,32),(money//100,money//10%10,money%10)):put(cell,163+digit)
                    actual=[PALETTE[(tiles[(y//8*20+x//8)*32+y%8*4+x%8//2]>>(0 if x&1 else 4))&15] for y in range(16) for x in range(160)]
                    self.assertEqual(actual,render(health,money,bool(equipment&1),bool(equipment&2)))

if __name__=='__main__':unittest.main()
