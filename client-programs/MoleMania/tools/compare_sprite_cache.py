#!/usr/bin/env python3
"""Compare identical game traces with the previous full-rectangle sprite loop.

Run test_spi_backend.py first. The baseline uses the same current asset pack,
gameplay, cache and blitter; only the sprite traversal is the previous version.
"""
import argparse,json,os,shutil,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];D=R/'build/spi-tests'
BASELINE=r'''
static void DrawSprite(const struct MoleSprite *s) {
    if(Incremental() && !SpriteCells(s,0))return;
    int16_t sx=s->x, sy=s->y;
    if (sx>248) sx-=256;
    if (sy>248) sy-=256;
    if (sx>=160 || sy>=144 || sx<=-8 || sy<=-8) return;
    if (s->tileIndex>=MOLE_SPI_SPRITE_COUNT) { Fail(8); return; }
    uint16_t address=SPRITE_ATLAS+((uint16_t)(s->flags&3)*MOLE_SPI_SPRITE_COUNT+s->tileIndex)*MOLE_SPI_SPRITE_BYTES;
    SpiRamReadInto(0,address,staging,32);
    uint8_t left=sx<0?0:sx, right=sx+8>160?160:sx+8;
    uint8_t top=sy<0?0:sy, bottom=sy+8>144?144:sy+8;
    for (uint8_t ty=top/8;ty<=(bottom-1)/8;++ty) {
        for (uint8_t tx=left/8;tx<=(right-1)/8;++tx) {
            uint16_t cell=(uint16_t)ty*20+tx;
            if(Incremental() && !(attributes[cell]&128))continue;
            uint8_t slot=Cache(cell);
            if (slot==255) return;
            vram[cell]=slot;
            uint8_t x=left>tx*8?left:tx*8;
            uint8_t end=right<(tx+1)*8?right:(tx+1)*8;
            uint8_t y=top>ty*8?top:ty*8;
            uint8_t yend=bottom<(ty+1)*8?bottom:(ty+1)*8;
            for (;y<yend;++y)
                MoleBlitRow(staging+(y-sy)*4,pixels[slot]+(y&7)*4,x-sx,x&7,end-x);
        }
    }
}
'''
def main():
 global D
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--cc');p.add_argument('--out');a=p.parse_args()
 if a.out:D=Path(a.out).resolve()
 source=(R/'spi_video/mole_video.c').read_text()
 start=source.index('static void DrawSprite(');end=source.index('uint8_t MoleVideoInit(',start)
 source=source[:start]+BASELINE+source[end:]
 source=source.replace('../data/spi_graphics.inc',(R/'data/spi_graphics.inc').as_posix())
 (D/'compositor-baseline.c').write_text(source)
 driver=(D/'backend.c').read_text().replace((R/'spi_video/mole_video.c').as_posix(),'compositor-baseline.c')
 (D/'backend-baseline.c').write_text(driver)
 exe=D/('baseline.exe' if os.name=='nt' else 'baseline')
 compiler=a.cc or shutil.which('gcc') or 'C:/mingw32/bin/gcc.exe'
 cmd=[compiler,'-std=gnu99','-O2','-g','-DMOLE_SPI_VIDEO=1','-DMOLE_BASELINE_BUILD=1','-I'+str(D),'-I'+str(R/'spi_video'),str(D/'backend-baseline.c'),str(R/'vs_game.c'),str(R/'vs_view.c'),'-o',str(exe)]
 subprocess.run(cmd,check=True)
 subprocess.run([str(exe)],cwd=D,env={**os.environ,'MOLE_BASELINE':'1'},check=True)
 old=json.loads((D/'cache-baseline.json').read_text());new=json.loads((D/'cache-optimized.json').read_text())
 assert new['peak']<=old['peak'] and new['background_reads']<old['background_reads'] and new['spi_write_bytes']<old['spi_write_bytes']
 report=dict(passed=True,baseline=old,optimized=new,coverage=json.loads((D/'sprite-coverage.json').read_text()))
 (D/'sprite-optimization.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
