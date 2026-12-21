#!/usr/bin/env python3
"""Compile the actual portal blitter and compare it with a coordinate oracle.

Requires a host C compiler (CC or cc). Exercises both map preprocessor paths,
all clipping offsets/quadrants, flip and unrelated flags, transparent pixels
and write guards.
"""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "kernel/videoMode3/videoMode3.c").read_text()
start = source.index("void SlowBlitSprite(")
end = source.index("void ProcessSprites(", start)
function = source[start:end]
header = r"""
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8;
#define MYSTERY_CART_GIMMICK 1
#define MAP4_PORTAL0 1
#define MYSTERY_PORTAL0 1
#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define SPRITE_FLIP_X 1
#define TRANSLUCENT_COLOR 254
#define pgm_read_byte(p) (*(p))
static struct { u8 tileIndex, flags; } sprites[2];
static u8 MapTiles[192], ram_tiles[192];
"""
harness = r"""
int main(void) {
    unsigned long cases = 0;
    for (int pattern=0; pattern<256; ++pattern) {
        for (int i=0; i<192; ++i) MapTiles[i]=(u8)(i*37+pattern);
        for (int flags=0; flags<4; ++flags)
        for (int y=0; y<2; ++y) for (int x=0; x<2; ++x)
        for (int dy=0; dy<8; ++dy) for (int dx=0; dx<8; ++dx) {
            u8 expected[192];
            memset(ram_tiles, 0xa5, sizeof ram_tiles);
            memset(expected, 0xa5, sizeof expected);
            /* Exercise unrelated flag bits as well as horizontal flip. */
            sprites[1].flags=(flags&1) | ((flags&2)?0xfe:0);
            sprites[1].tileIndex=0;
            int sx=x?8-dx:0, sy=y?8-dy:0;
            int tx=x?0:dx, ty=y?0:dy;
            int width=x?dx:8-dx, height=y?dy:8-dy;
            for (int row=0; row<height; ++row)
            for (int col=0; col<width; ++col) {
                int source_x=(flags&1)?7-(sx+col):sx+col;
                u8 pixel=MapTiles[64+(sy+row)*8+source_x];
                if (pixel!=TRANSLUCENT_COLOR)
                    expected[64+(ty+row)*8+tx+col]=pixel;
            }
            SlowBlitSprite(1, 1, (y<<8)|x, (dy<<8)|dx);
            if (memcmp(expected, ram_tiles, sizeof expected)) {
                fprintf(stderr,"MAP%d pattern=%d flags=%d x=%d y=%d dx=%d dy=%d\n",
                        MAP,pattern,flags,x,y,dx,dy);
                return 1;
            }
            ++cases;
        }
    }
    printf("MAP%d: %lu portal clipping/flip/transparency cases passed\n",MAP,cases);
    return 0;
}
"""
with tempfile.TemporaryDirectory(prefix="portal-blit-") as temp:
    path = Path(temp)
    cfile = path / "test.c"
    cfile.write_text(header + function + harness)
    for map_id in (5, 20):
        binary = path / f"test{map_id}"
        subprocess.run([os.environ.get("CC", "cc"), "-std=c99", "-O2",
                        "-Wall", "-Wextra", "-Werror", f"-DMAP={map_id}",
                        str(cfile), "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
