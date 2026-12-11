"""Check every generated checker variant against its original arrow pixels."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]

def array(source, name):
    body = source.split(name + '[] PROGMEM')[1].split('};')[0]
    return [int(v, 16) for v in re.findall(r'0x([0-9a-fA-F]+)', body)]

source = (ROOT / 'data/graphics.inc').read_text()
tiles = array(source, 'game_tiles')
board = array(source, 'board_map')[2:]
lookup = array(source, 'checker_lookup')
checkers = array(source, 'checker_tiles')
original = (ROOT / 'data/tiles.inc').read_text()
original_tiles = array(original, 'tile_data')
original_board = array(original, 'game_board')
# Original map dimensions are decimal and aren't included by the hex parser.

def tile_pixel(data, index, x, y):
    return data[index*64+y*8+x]

def board_pixel(x, y, original=False):
    mapping, data = (original_board, original_tiles) if original else (board, tiles)
    return tile_pixel(data, mapping[(y//8)*32+x//8], x%8, y%8)

def checker_pixel(color, top, col, stack, x, y):
    variant = ((color*2+top)*12+col)*5+stack
    index = checkers[lookup[variant]+(y//8)*2+x//8]
    return tile_pixel(tiles, index, x%8, y%8)

class GraphicsTests(unittest.TestCase):
    def test_all_240_checker_variants(self):
        self.assertEqual(len(lookup), 240)
        for color in range(2):
            for top in range(2):
                for col in range(12):
                    bx = (3+2*col if col<6 else 17+2*(col-6))*8
                    for stack in range(5):
                        by = (1+2*stack if top else 22-2*stack)*8
                        for y in range(16):
                            for x in range(16):
                                radius = (x-7.5)**2+(y-7.5)**2
                                expected = board_pixel(bx+x,by+y,True) if radius>60 else (146 if radius>43 else (255 if color else 0))
                                self.assertEqual(checker_pixel(color,top,col,stack,x,y), expected,
                                                 (color,top,col,stack,x,y))

    def test_original_board_and_mode3_limits(self):
        self.assertEqual(len(board), 32*25)
        self.assertLessEqual(len(tiles)//64+8,256)
        self.assertLess(max(checkers),len(tiles)//64)
        for y in range(200):
            for x in range(256):
                self.assertEqual(board_pixel(x,y),board_pixel(x,y,True))

    def test_game_font_preserves_glyphs(self):
        font = array(source,'font_tiles')
        mapping = array(source,'game_glyphs')
        game = (ROOT / 'Backgammon.c').read_text().split('static void refresh(void) {')[1].split('static void updateMoves')[0]
        chars = set(' >*+?0123456789'+''.join(re.findall(r'PSTR\("([^"]*)"\)',game))+''.join(re.findall(r"'([^']*)'",game)))
        for c in chars:
            offset = mapping[ord(c)-32]*64
            self.assertEqual(tiles[offset:offset+64],font[(ord(c)-32)*64:(ord(c)-31)*64],c)

def preview(path):
    from PIL import Image
    def rgb(v):
        return ((v&7)*255//7,((v>>3)&7)*255//7,((v>>6)&3)*255//3)
    picture = Image.new('RGB',(256,200))
    for y in range(200):
        for x in range(256): picture.putpixel((x,y),rgb(board_pixel(x,y)))
    # Every stack position and alternating arrows, with both checker colors.
    for top in range(2):
        for col in range(12):
            color = (col//2+top)%2
            bx = (3+2*col if col<6 else 17+2*(col-6))*8
            for stack in range(5):
                by = (1+2*stack if top else 22-2*stack)*8
                for y in range(16):
                    for x in range(16): picture.putpixel((bx+x,by+y),rgb(checker_pixel(color,top,col,stack,x,y)))
    picture.resize((768,600),Image.Resampling.NEAREST).save(path)

if __name__ == '__main__':
    import sys
    if len(sys.argv)>1 and sys.argv[1]=='--preview': preview(sys.argv[2])
    else: unittest.main()
