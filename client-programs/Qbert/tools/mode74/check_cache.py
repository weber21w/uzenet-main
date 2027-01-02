#!/usr/bin/env python3
"""Exercise the actual incremental cache against independently rendered cells."""
from pathlib import Path
import json,subprocess
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'build/mode74';OUT.mkdir(exist_ok=True,parents=True)
s=(ROOT/'tests/graphics.c').read_text().replace('"../','"'+str(ROOT)+'/')
s=s.replace('static FILE *native_capture;',r'''
#include "CACHE_HEADER"
static M74BoardCache native_cache;
static u8 cache_bytes[M74_BOARD_STORAGE];
static unsigned cache_reads,cache_writes,cache_written,cache_tiles,cache_max_tiles,cache_frames,cache_extra,cache_verifies;
static unsigned dirty_hist[290];
static void CacheRead(void *ctx,u16 off,u8 *out,u8 n){
    (void)ctx;assert(n<=32&&off+n<=sizeof(cache_bytes));memcpy(out,cache_bytes+off,n);cache_reads+=n;
}
static void CacheWrite(void *ctx,u16 off,const u8 *in,u8 n){
    (void)ctx;assert(n<=32&&off+n<=sizeof(cache_bytes));memcpy(cache_bytes+off,in,n);cache_writes++;cache_written+=n;
}
static const M74CacheIO cache_io={0,CacheRead,CacheWrite};
static const QbertTileState *CacheLookup(u8 x,u8 y){return TileStateAt(x,y);}
static void CacheVerify(void){
    cache_verifies++;
    assert(!Mode74CachePending(&native_cache));
    for(u8 y=0;y<17;y++)for(u8 x=0;x<17;x++){
        u8 got[32],expected[32];Mode74CacheReadTile(&native_cache,&cache_io,x,y,got);
        Mode74BoardTemplate(&qbert,CacheLookup,(qbert.camerax&~7)+x*8,(qbert.cameray&~7)+y*8,expected);
        if(memcmp(got,expected,32)){fprintf(stderr,"Cache mismatch frame %u camera %d,%d cell %u,%u\n",frames,qbert.camerax,qbert.cameray,x,y);abort();}
    }
}
static void CacheStep(void){
    u8 tile[32],changed=0;
    /* This workload also mutates tile states directly. Derive its accurate
     * notification independently, then exercise the notification-aware path. */
    for(u8 y=0;y<16;y++)for(u8 x=0;x<16;x++){
        u8 d=qbert.heights?pgm_read_byte(&qbert.heights[y][x/2]):0;d=(x&1)?d&15:d>>4;
        if(d&&*(const u8 *)CacheLookup(x,y)!=cache_bytes[M74_BOARD_PIXELS+y*16+x])changed=1;
    }
    Mode74CachePrepareKnown(&native_cache,&cache_io,&qbert,CacheLookup,changed);
    unsigned pending=Mode74CachePending(&native_cache);assert(pending<=289);
    assert(Mode74CacheRebuild(&native_cache,&cache_io,&qbert,CacheLookup,0,tile)==0);
    assert(Mode74CachePending(&native_cache)==pending);
    /* Deliberately interrupt every rebuild after a small nonuniform budget. */
    unsigned rebuilt=0;
    while(Mode74CachePending(&native_cache))rebuilt+=Mode74CacheRebuild(&native_cache,&cache_io,&qbert,CacheLookup,1+(frames%11),tile);
    assert(rebuilt==pending);dirty_hist[rebuilt]++;cache_tiles+=rebuilt;
    if(rebuilt>cache_max_tiles)cache_max_tiles=rebuilt;
    CacheVerify();cache_frames++;
}
static void CacheAdversarial(void){
    u8 tile[32];QbertGame saved=qbert;
    /* Keep a partially rebuilt dirty map across small, large and negative
     * shifts, a wrap of both ring origins, and a reversed frame counter. */
    static const s16 cameras[][2]={{0,0},{8,0},{8,8},{0,8},{0,0},{-8,-8},{-9,-9},{0,0},{128,128},{136,136},{-160,-144},{-152,-136},{32,32}};
    for(unsigned i=0;i<sizeof(cameras)/sizeof(cameras[0]);i++){
        qbert.camerax=cameras[i][0];qbert.cameray=cameras[i][1];qbert.frame=saved.frame+i+1;
        Mode74CachePrepare(&native_cache,&cache_io,&qbert,CacheLookup);
        Mode74CacheRebuild(&native_cache,&cache_io,&qbert,CacheLookup,7,tile);
    }
    Mode74CacheRebuild(&native_cache,&cache_io,&qbert,CacheLookup,289,tile);CacheVerify();
    for(unsigned i=0;i<40;i++){
        qbert.camerax=(s16)(i*8)-160;qbert.cameray=64-(s16)i*8;CacheStep();cache_extra++;
    }
    /* Colour/clear changes must not rebuild any geometry. */
    u8 prior[sizeof(cache_bytes)];memcpy(prior,cache_bytes,sizeof(prior));
    qbert.colours[0]^=15;qbert.colours[1]^=7;qbert.colours[2]^=3;qbert.freezecounter=127;
    Mode74CachePrepare(&native_cache,&cache_io,&qbert,CacheLookup);assert(!Mode74CachePending(&native_cache));
    assert(!memcmp(prior,cache_bytes,sizeof(prior)));
    qbert=saved;CacheStep();cache_extra++;
}
static FILE *native_capture;
'''.replace('CACHE_HEADER',str(ROOT/'mode74/BoardCache.h')))
assert 'frames++;total_rows+=read;' in s
s=s.replace('frames++;total_rows+=read;',r'''
    CacheStep();
    if((frames%137)==0){CacheAdversarial();assert(before==QbertStateHash());}
    frames++;total_rows+=read;''')
s=s.replace('return 0;\n}',r'''
    FILE *out=fopen("verification/mode74-board-cache.json","w");assert(out);
    fprintf(out,"{\n  \"result\": \"PASS\",\n  \"reference_frames\": %u,\n  \"additional_scroll_frames\": %u,\n  \"cells_compared\": %u,\n  \"tiles_rebuilt\": %u,\n  \"max_tiles_rebuilt\": %u,\n  \"host_cache_state_bytes\": %u,\n  \"external_cache_bytes\": %u,\n  \"writes\": %u,\n  \"bytes_written\": %u,\n  \"rebuild_histogram\": [",frames,cache_extra,cache_verifies*289,cache_tiles,cache_max_tiles,(unsigned)sizeof(native_cache),M74_BOARD_STORAGE,cache_writes,cache_written);
    for(unsigned i=0;i<290;i++)fprintf(out,"%s%u",i?",":"",dirty_hist[i]);
    fprintf(out,"]\n}\n");assert(!fclose(out));return 0;
}''')
(OUT/'cache-check.c').write_text(s);fw=ROOT/'build/uzenet-current/custom-firmware'
subprocess.run(['gcc','-std=gnu99','-O2','-DCOPROC_ENABLE_68K=0','-DQBERT_MAX_CREATURES=8','-DQBERT_MAX_DISCS=6','-DQBERT_MAX_PARTICLES=6','-DQBERT_MAX_STARS=4','-I'+str(ROOT/'tests/host'),'-I'+str(fw/'include'),str(OUT/'cache-check.c'),str(ROOT/'mode74/BoardCache.c'),str(ROOT/'mode74/BoardRaster.c'),str(fw/'src/uzenet_coproc.c'),str(fw/'src/uzenet_coproc_cpu.c'),'-lm','-o',str(OUT/'cache-check')],check=True)
subprocess.run([str(OUT/'cache-check'),str(OUT/'cache-row-results.json')],cwd=ROOT,check=True)
report=json.loads((ROOT/'verification/mode74-board-cache.json').read_text())
print(json.dumps({k:v for k,v in report.items() if k!='rebuild_histogram'},indent=2))
