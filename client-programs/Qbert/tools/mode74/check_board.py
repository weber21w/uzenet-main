#!/usr/bin/env python3
"""Compare a real small-memory board rasterizer against the firmware in all scenes."""
from pathlib import Path
import json,subprocess
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'build/mode74';OUT.mkdir(exist_ok=True,parents=True)
s=(ROOT/'tests/graphics.c').read_text().replace('"../','"'+str(ROOT)+'/')
s=s.replace('static FILE *native_capture;','''#include "'''+str(ROOT/'mode74/BoardRaster.h')+'''"
static unsigned board_cells,board_cases;
#include <zlib.h>
static gzFile world_tiles;
static const QbertTileState *BoardLookup(u8 x,u8 y){return TileStateAt(x,y);}
static FILE *native_capture;''')
a='frames++;total_rows+=read;';assert a in s
s=s.replace(a,'''{
        QbertGame saved=qbert;typeof(scene) old_scene=scene;
        u8 old_valid=board_valid,old_building=board_building;
        for(unsigned i=0;i<QBERT_MAX_CREATURES;i++)qbert.creatures[i].active=0;
        for(unsigned i=0;i<QBERT_MAX_DISCS;i++)qbert.discs[i].active=0;
        for(unsigned i=0;i<QBERT_MAX_PARTICLES;i++)qbert.particles[i].active=0;
        oracle=1;QbertPlatformClear(0);GameDrawArena();oracle=0;
        qbert=saved;scene=old_scene;board_valid=old_valid;board_building=old_building;
        for(unsigned ty=0;ty<16;ty++)for(unsigned tx=0;tx<16;tx++){
            u8 tile[32];Mode74BoardTile(&qbert,BoardLookup,qbert.camerax+tx*8,qbert.cameray+ty*8,0,0,tile);
            for(unsigned y=0;y<8;y++)for(unsigned x=0;x<4;x++){
                u8 expect=reference_renderer.fb_pixels[(ty*8+y)*64+tx*4+x];
                if(tile[y*4+x]!=expect){
                    fprintf(stderr,"Board mismatch scene %u camera %d,%d layout %u cell %u,%u pixelpair %u,%u got %02x expected %02x\\n",frames,qbert.camerax,qbert.cameray,qbert.layout_index,tx,ty,x,y,tile[y*4+x],expect);abort();
                }
            }
            board_cells++;
        }
        assert(before==QbertStateHash());board_cases++;
        for(unsigned ty=0;ty<17;ty++)for(unsigned tx=0;tx<17;tx++){
            u8 tile[32];Mode74BoardTile(&qbert,BoardLookup,(qbert.camerax&~7)+tx*8,(qbert.cameray&~7)+ty*8,
                qbert.freezecounter?((qbert.freezecounter>>1)&15):0,0,tile);
            u8 semantic[32];Mode74BoardTemplate(&qbert,BoardLookup,(qbert.camerax&~7)+tx*8,(qbert.cameray&~7)+ty*8,semantic);
            u8 colours[16];for(unsigned c=0;c<16;c++)colours[c]=c;
            colours[0]=qbert.freezecounter?((qbert.freezecounter>>1)&15):0;
            for(unsigned c=0;c<3;c++)colours[c+1]=qbert.colours[c];
            for(unsigned c=0;c<32;c++)assert(tile[c]==(colours[semantic[c]>>4]*16+colours[semantic[c]&15]));
            assert(gzwrite(world_tiles,semantic,32)==32);
        }
    }
    frames++;total_rows+=read;''')
s=s.replace('int main(int argc,char **argv) {','int main(int argc,char **argv) { world_tiles=gzopen("build/mode74/world-templates.bin.gz","wb6");assert(world_tiles);')
s=s.replace('return 0;\n}', '''FILE *out=fopen("verification/mode74-board-raster.json","w");assert(out);
    fprintf(out,"{\\n  \\"result\\": \\"PASS\\",\\n  \\"reference_frames\\": %u,\\n  \\"tile_cells_compared\\": %u,\\n  \\"bytes_compared\\": %u,\\n  \\"tile_buffer_bytes\\": 32,\\n  \\"simulation_unchanged\\": true\\n}\\n",board_cases,board_cells,board_cells*32);
    assert(!fclose(out));assert(gzclose(world_tiles)==Z_OK);return 0;\n}''')
(OUT/'board-check.c').write_text(s);fw=ROOT/'build/uzenet-current/custom-firmware'
subprocess.run(['gcc','-std=gnu99','-O2','-DCOPROC_ENABLE_68K=0','-DQBERT_MAX_CREATURES=8','-DQBERT_MAX_DISCS=6','-DQBERT_MAX_PARTICLES=6','-DQBERT_MAX_STARS=4','-I'+str(ROOT/'tests/host'),'-I'+str(fw/'include'),str(OUT/'board-check.c'),str(ROOT/'mode74/BoardRaster.c'),str(fw/'src/uzenet_coproc.c'),str(fw/'src/uzenet_coproc_cpu.c'),'-lm','-lz','-o',str(OUT/'board-check')],check=True)
subprocess.run([str(OUT/'board-check'),str(OUT/'board-row-results.json')],cwd=ROOT,check=True)
print((ROOT/'verification/mode74-board-raster.json').read_text())
