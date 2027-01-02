/* Compare the real display lists and row cache against the firmware renderer. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "uzenet_coproc.h"
#include "../QbertDamage.h"
#include "../QbertClock.h"
#define QBERT_PLATFORM_STUBS_OFF 1
#define PSTR(s) (s)
void QbertHardwareInit(void);
void WaitVsync(unsigned char n);
#include "../Qbert.c"
#include "../QbertSpans.h"
#define QbertPlatformSprite FirmwareSprite
#define QbertPlatformCircleFill FirmwareCircle
#include "../QbertVideo.c"
#undef QbertPlatformSprite
#undef QbertPlatformCircleFill
static int tracing,trace[512],trace_count;
void QbertPlatformSprite(u16 id,s16 x,s16 y,u8 w,u8 h,u8 flags) {
    if(tracing){assert(trace_count<512);trace[trace_count++]=id;}
    FirmwareSprite(id,x,y,w,h,flags);
}
void QbertPlatformCircleFill(s16 x,s16 y,s16 r,u8 colour) {
    if(tracing){assert(trace_count<512);trace[trace_count++]=1000+colour;}
    FirmwareCircle(x,y,r,colour);
}
static coproc_ctx_t renderer,reference_renderer;
static QbertDamage damage;
static unsigned char arena[10496],reference_arena[10496],banks[2][8192];
static u8 oracle,planned;
#ifdef QBERT_TEST_NATIVE
#include "../native/NativeRaster.h"
static u8 native_pixels[8192],native_band[512],native_only;
static NativeCanvas native_full={native_pixels,0,128,0},native_clip={native_band,0,8,0};
static unsigned native_bands;
#endif
static u8 cache_mode;
static unsigned char cached_ops[QBERT_BOARD_CACHE_BYTES+2];
static unsigned cached_length,cache_hits,cache_rebuilds,cache_overflows;
static u8 previous_actual[16],read_reply[512];
static unsigned read_reply_length;
static u8 *stream_bank,*stream_mask;
static unsigned stream_cursor,stream_rows,stream_bytes;
static u8 row_status[128],repair_limit;
static QbertSpan row_span[128],incoming_spans[128];
static unsigned repair_copies,repair_cursor,empty_rows,repair_bytes,repair_skipped,empty_check_bytes;
static u8 force_full=2;
static void repair_row(unsigned y);
static unsigned front,frames,partial,total_rows,total_bytes,recoveries;
static FILE *native_capture;
static FILE *native_metadata;
static void accept_stream(const uint8_t *p,unsigned n) {
    assert(n>=8);unsigned y=p[0],count=p[2],off=8;
    assert(!p[1]&&!p[3]&&y>=stream_cursor&&y+count<=128&&count<=16);
    repair_limit=y;
    if(!count){assert(y==128);stream_cursor=y;return;}
    unsigned mask=65535;
    if(p[7]!=COPROC_FB_PACK_RLE){mask=p[off++];if(count>8)mask|=(unsigned)p[off++]<<8;}
    for(unsigned i=0;i<count;i++,y++,mask>>=1){
        repair_row((repair_cursor++*37u)&127u);
        if(!(mask&1)){repair_limit=y+1;continue;}
        unsigned x=0,width=64,pos=0;
        if(p[7]==COPROC_FB_PACK_SPAN_RLE){
            assert(off+2<=n);x=p[off++];width=p[off++];
            assert(width&&x+width<=64);
        }
        unsigned char *dst=stream_bank+y*64+x;
        for(;;){
            assert(off<n);u8 c=p[off++];if(c==128)break;
            unsigned len=c&127;assert(len&&pos+len<=width);
            if(c&128){assert(off<n);memset(dst+pos,p[off++],len);pos+=len;}
            else {assert(off+len<=n);memcpy(dst+pos,p+off,len);off+=len;pos+=len;}
        }
        assert(pos==width&&!memcmp(dst,renderer.fb_pixels+y*64+x,width));
        u8 row_or=0;for(unsigned b=0;b<width;b++)row_or|=dst[b];
        if(row_or)row_status[y]&=~(16|32);
        else if(!x&&width==64)row_status[y]=(row_status[y]&~32)|16;
        else if(!(row_status[y]&16))row_status[y]|=32;
        row_status[y]|=4;
        incoming_spans[y]=(QbertSpan){x,width};repair_limit=y+1;
        repair_row(y); /* Repairs must exclude the new data already written. */
        repair_row((repair_cursor++*37u)&127u);
        stream_mask[y>>3]|=1u<<(y&7);stream_rows++;stream_bytes+=width;
    }
    assert(off==n);stream_cursor=y;
}
static void repair_row(unsigned y) {
    if(y>=repair_limit || (row_status[y]&3)!=1)return;
    if(row_status[y]&4){
        QbertSpan needed[2],next=incoming_spans[y],old=row_span[y];
        u8 n=QbertSpanRepairs(old,next.x,next.len,needed),repaired=0;
        for(unsigned i=0;i<n;i++){
            memcpy(banks[front^1]+y*64+needed[i].x,banks[front]+y*64+needed[i].x,needed[i].len);
            repair_bytes+=needed[i].len;repaired+=needed[i].len;repair_copies++;
        }
        repair_skipped+=old.len-repaired;
    }else{
        QbertSpan s=row_span[y];
        memcpy(banks[front^1]+y*64+s.x,banks[front]+y*64+s.x,s.len);repair_bytes+=s.len;repair_copies++;
    }
    row_status[y]|=3;
}
static void reply(void *u,uint8_t op,uint8_t seq,const void *p,uint16_t n) {
    (void)u;(void)seq;
    if(op==COPROC_RSP_ERROR){fprintf(stderr,"renderer error %u (%u bytes)\n",n?*(const unsigned char*)p:255,n);abort();}
    if(op==COPROC_RSP_FB_LINES){
        if(stream_bank)accept_stream(p,n);
        else {assert(n<=sizeof(read_reply));memcpy(read_reply,p,n);read_reply_length=n;}
    }
}
static void command(uint8_t op,const void *data,uint16_t n) {
    coproc_hdr_t h={.magic=COPROC_SYNC_MAGIC,.opcode=op,.flags=COPROC_FLAG_NO_ACK,.length=n};
    coproc_handle_packet(oracle?&reference_renderer:&renderer,&h,data,reply);
}
static void replay_cache(void) {
    cached_ops[0]=cached_length;cached_ops[1]=cached_length>>8;
    for(unsigned off=0;off<cached_length+2;){
        unsigned n=cached_length+2-off;if(n>512)n=512;
        uint8_t packet[518];coproc_cmd_arena_load_t h={5,0,off,QBERT_BOARD_CACHE_BYTES+2};
        memcpy(packet,&h,6);memcpy(packet+6,cached_ops+off,n);command(COPROC_CMD_ARENA_LOAD,packet,n+6);off+=n;
    }
    coproc_cmd_vm_step_t step={.fuel_limit=1024,.reset_pc=1};command(COPROC_CMD_VM_STEP,&step,sizeof(step));
    assert(renderer.vm.r[1]==0);
}
void QbertCoprocCommand(const void *data,u8 n){
#ifdef QBERT_TEST_NATIVE
    if(native_only){NativeRasterCommand(&native_clip,data,n);return;}
    if(oracle)NativeRasterCommand(&native_full,data,n);
#endif
    if(!oracle && cache_mode==1){
        if(cached_length+n>QBERT_BOARD_CACHE_BYTES){replay_cache();cache_mode=2;cache_overflows++;}
        else {memcpy(cached_ops+cached_length+2,data,n);cached_length+=n;return;}
    }
    command(COPROC_CMD_FB_DRAW,data,n);
}
void QbertCoprocBoardBegin(void){cached_length=0;cache_mode=1;cache_rebuilds++;}
u8 QbertCoprocBoardEnd(void){u8 ok=cache_mode==1;if(ok)replay_cache();cache_mode=0;return ok;}
void QbertCoprocBoardReplay(void){cache_hits++;replay_cache();}
void QbertCoprocFrameStart(u8 full){if(!oracle){if(full)force_full=1;QbertDamageBegin(&damage,full);planned=0;}}
void QbertCoprocDirty(s16 y,u16 h){if(!oracle&&!planned)QbertDamageMark(&damage,y,h);}
void QbertCoprocPlanRows(void){if(!planned){QbertDamageResolve(&damage,damage.current,frames<2);for(u8 i=0;i<16;i++)damage.current[i]|=previous_actual[i];planned=1;}}
u8 QbertCoprocRowChanged(s16 y,u16 h){return QbertDamageIntersects(damage.current,y,h);}
void QbertCoprocClearRows(u8 colour){
    for(unsigned y=0;y<128;){
        if(!(damage.current[y>>3]&(1u<<(y&7)))){y++;continue;}
        unsigned start=y;
        do{y++;}while(y<128 && (damage.current[y>>3]&(1u<<(y&7))));
        coproc_fb_op_rect_t r={.op=COPROC_FB_OP_RECT,.color=colour,.x=0,.y=start,.w=128,.h=y-start};
        QbertCoprocCommand(&r,sizeof(r));
    }
}
u16 ReadJoypad(u8 p){(void)p;return 0;}
void QbertHardwareInit(void){}
void WaitVsync(u8 n){(void)n;}
u8 QbertCoprocBegin(u8 n){(void)n;return 1;}
static void load(uint8_t slot,const uint8_t *data,size_t n) {
    for(size_t off=0;off<n;){
        size_t count=n-off;if(count>512)count=512;
        uint8_t packet[518];coproc_cmd_arena_load_t header={slot,0,off,n};
        memcpy(packet,&header,sizeof(header));memcpy(packet+sizeof(header),data+off,count);
        command(COPROC_CMD_ARENA_LOAD,packet,sizeof(header)+count);off+=count;
    }
}
static void present(void) {
    u32 before=QbertStateHash();
    QbertVideoDrawScene(PSTR("ONLINE"),1);
    for(unsigned i=0;i<12;i++)repair_row((repair_cursor++*37u)&127u);
    assert(before==QbertStateHash());
    u8 saved_board=board_valid;
    oracle=1;QbertRedraw();QbertVideoStatus(PSTR("ONLINE"),1);oracle=0;board_valid=saved_board;
#ifdef QBERT_TEST_NATIVE
    assert(!native_full.error);
    for(unsigned y=0;y<128;y++)for(unsigned x=0;x<64;x++){
        if(NativeRasterByte(&native_full,y,x)!=reference_renderer.fb_pixels[y*64+x]){
            fprintf(stderr,"Native full mismatch frame %u x %u y %u got %02x expected %02x\n",frames,x,y,NativeRasterByte(&native_full,y,x),reference_renderer.fb_pixels[y*64+x]);abort();
        }
    }
    native_only=1;oracle=1;
    for(unsigned top=0;top<128;top+=8){
        native_clip.top=top;
        memset(native_band,0xa5,sizeof(native_band));
        QbertRedraw();QbertVideoStatus(PSTR("ONLINE"),1);
        assert(!native_clip.error);
        for(unsigned y=top;y<top+8;y++)for(unsigned x=0;x<64;x++){
            if(NativeRasterByte(&native_clip,y,x)!=reference_renderer.fb_pixels[y*64+x]){
                fprintf(stderr,"Native band mismatch frame %u x %u y %u got %02x expected %02x\n",frames,x,y,NativeRasterByte(&native_clip,y,x),reference_renderer.fb_pixels[y*64+x]);abort();
            }
        }
        native_bands++;
    }
    native_only=0;oracle=0;board_valid=saved_board;
#endif
    assert(before==QbertStateHash());
    assert(!memcmp(renderer.fb_pixels,reference_renderer.fb_pixels,8192));
    unsigned back=front^1,read=0;
    u8 actual[16]={0};
    stream_bank=banks[back];stream_mask=actual;stream_cursor=stream_rows=stream_bytes=0;
    u8 recovery=frames%137==136;
    coproc_cmd_fb_read_stream_t request={.line_count=128,.chunk_rows=16,
        .pack_mode=recovery?COPROC_FB_PACK_RLE:COPROC_FB_PACK_SPAN_RLE,
        .w_bytes=64,.flags=0x20|(recovery?0:COPROC_FB_RSTREAM_SKIP_CLEAN)};
    command(COPROC_CMD_FB_READ_STREAM,&request,sizeof(request));assert(stream_cursor==128);
    if(force_full)force_full--;
    stream_bank=0;read=stream_rows;
    if(recovery){
        request.pack_mode=COPROC_FB_PACK_SPAN_RLE;request.flags|=COPROC_FB_RSTREAM_SKIP_CLEAN;
        command(COPROC_CMD_FB_READ_STREAM,&request,sizeof(request));recoveries++;
    }
    for(unsigned y=0;y<128;y++)repair_row(y);
    for(unsigned y=0;y<128;y++)if(row_status[y]&4){
        row_span[y]=incoming_spans[y];
    }
    memcpy(previous_actual,actual,16);
    front=back;
    for(unsigned y=0;y<128;y++){
        if(row_status[y]&32){
            u8 nonzero=0;
            for(unsigned x=0;x<64;x++){empty_check_bytes++;if(banks[front][y*64+x]){nonzero=1;break;}}
            row_status[y]=(row_status[y]&~(16|32))|(nonzero?0:16);
        }
        u8 empty=row_status[y]&16;
        assert(!!(row_status[y]&4)==!!(actual[y>>3]&(1u<<(y&7))));
        row_status[y]=empty|(empty>>1)|((row_status[y]&4)>>2);
        if(empty){
            empty_rows++;for(unsigned b=0;b<64;b++)if(renderer.fb_pixels[y*64+b]){
                fprintf(stderr,"False empty row %u frame %u byte %u value %u state %u actual %u status %u force %u\n",y,frames,b,renderer.fb_pixels[y*64+b],qbert.gamestate,actual[y>>3],row_status[y],force_full);abort();
            }
        }
        u8 row_or=0;for(unsigned b=0;b<64;b++)row_or|=renderer.fb_pixels[y*64+b];
        assert((empty!=0)==(row_or==0));
    }
    if(memcmp(banks[front],reference_renderer.fb_pixels,8192)){
        for(unsigned y=0;y<128;y++)if(memcmp(banks[front]+y*64,reference_renderer.fb_pixels+y*64,64)){
            fprintf(stderr,"Missed row %u at frame %u mode %u state %u tick %u (simulation %u, wipe %d)\n",y,frames,qbert.mode,qbert.gamestate,qbert.gstatecount,qbert.frame,qbert.transition_value);
            for(unsigned x=0;x<64;x++)if(banks[front][y*64+x]!=reference_renderer.fb_pixels[y*64+x])
                fprintf(stderr,"  byte %u: cached %02x expected %02x\n",x,banks[front][y*64+x],reference_renderer.fb_pixels[y*64+x]);
            break;
        }
        abort();
    }
    repair_limit=0;
    if(native_capture)assert(fwrite(reference_renderer.fb_pixels,1,8192,native_capture)==8192);
    if(native_metadata){u8 m[5]={qbert.colours[0],qbert.colours[1],qbert.colours[2],qbert.camerax&7,qbert.cameray&7};assert(fwrite(m,1,5,native_metadata)==5);}
    frames++;total_rows+=read;total_bytes+=stream_bytes;if(read<128)partial++;
}
static void test_draw_order(void) {
    QbertStartNetworkGame(0,123);
    memset(qbert.creatures,0,sizeof(qbert.creatures));
    memset(qbert.discs,0,sizeof(qbert.discs));
    memset(qbert.particles,0,sizeof(qbert.particles));
    qbert.flicker=0;
    const int positions[6][2]={{12,4},{32,32},{8,8},{16,16},{16,16},{24,8}};
    for(unsigned i=0;i<6;i++){
        QbertCreature *c=&qbert.creatures[i+2];
        c->active=1;c->sprite=20+i;c->type=QBERT_CT_BALL;c->spritew=1;c->spriteh=2;
        c->x=QFX_INT(positions[i][0]);c->y=QFX_INT(positions[i][1]);
    }
    qbert.creatures[2].drawbehind=1;
    qbert.discs[0].active=1;qbert.discs[0].x=qbert.discs[0].y=QFX_INT(16);
    qbert.discs[0].creature_index=0;
    for(unsigned i=0;i<2;i++){
        qbert.particles[i].active=1;qbert.particles[i].r=QFX_INT(1);
        qbert.particles[i].colour=12+i;qbert.particles[i].usescreenpos=i;
    }
    trace_count=0;tracing=1;QbertPlatformClear(0);GameDrawArena();tracing=0;
    assert(trace[0]==20);
    unsigned i=1;while(i<(unsigned)trace_count && trace[i]==128)i++;
    assert(i>1);
    const int expected[]={1012,22,QBERT_SPR_DISC,23,24,25,21,1013};
    assert(trace_count-i==sizeof(expected)/sizeof(expected[0]));
    assert(!memcmp(trace+i,expected,sizeof(expected)));
    /* All supplied tile positions agree with the cartridge's projection. */
    for(unsigned level=0;level<13;level++){
        QbertLevelDef def;ReadLevelDef(level,&def);qbert.heights=def.heights;
        for(unsigned y=0;y<16;y++)for(unsigned x=0;x<16;x++)if(TileDepthAt(x,y)){
            assert(QFX_TO_INT(TileIsoX(x,y))-8==(int)(x-y)*8-8);
            assert(QFX_TO_INT(TileTopY(x,y))==(int)(x+y)*4-4-TileDepthAt(x,y)*9);
        }
    }
}
int main(int argc,char **argv) {
    if(argc>2){native_capture=fopen(argv[2],"wb");assert(native_capture);}
    if(argc>3){native_metadata=fopen(argv[3],"wb");assert(native_metadata);}
    coproc_platform_t platform={0};coproc_ctx_init(&renderer,&platform,arena,sizeof(arena));
    load(0,cp_art,sizeof(cp_art));load(1,cp_font,sizeof(cp_font));
    load(2,cp_cube_masks,sizeof(cp_cube_masks));load(3,cp_long_masks,sizeof(cp_long_masks));
    coproc_cmd_fb_config_t cfg={.width=128,.height=128,.out_fmt=COPROC_FMT_4BPP,.flags=COPROC_FB_FLAG_PACKED_4BPP|COPROC_FB_FLAG_KEEP_PREV};
    command(COPROC_CMD_FB_CONFIG,&cfg,sizeof(cfg));assert(renderer.fb_row_stride==64);
    static const u16 program[]={0x2100,2,0x9200,2,0};load(4,(const u8 *)program,sizeof(program));
    u8 cache_init[8]={5,0,0,0,(QBERT_BOARD_CACHE_BYTES+2)&255,(QBERT_BOARD_CACHE_BYTES+2)>>8,0,0};command(COPROC_CMD_ARENA_LOAD,cache_init,8);
    coproc_cmd_vm_config_t vm={.code_slot=4,.data_slot=5,.stack_top=QBERT_BOARD_CACHE_BYTES+2};
    command(COPROC_CMD_VM_CONFIG,&vm,sizeof(vm));
    coproc_ctx_init(&reference_renderer,&platform,reference_arena,sizeof(reference_arena));oracle=1;
    load(0,cp_art,sizeof(cp_art));load(1,cp_font,sizeof(cp_font));
    load(2,cp_cube_masks,sizeof(cp_cube_masks));load(3,cp_long_masks,sizeof(cp_long_masks));
    command(COPROC_CMD_FB_CONFIG,&cfg,sizeof(cfg));oracle=0;
    memset(row_status,24,sizeof(row_status));
    test_draw_order();
    for(unsigned mode=0;mode<2;mode++){
        QbertStartNetworkGame(mode,0x12345678);
        for(unsigned tick=0;tick<1500;tick++){
            unsigned d=(tick/19)%4,e=(tick/31)%4;
            QbertSetPlayerInput(0,d==0,d==1,d==2,d==3,0,0);
            QbertSetPlayerInput(1,e==1,e==2,e==3,e==0,0,0);
            QbertTick();
            if(tick%113==0){qbert.camerax+=3;qbert.cameray-=2;}
            if(tick==720)qbert.freezecounter=24;
            if(tick%197==0)qbert.colours[0]=(qbert.colours[0]+1)&15;
            present();
        }
    }
    /* Exercise the full bounded catch-up range between displays. */
    for(unsigned mode=0;mode<2;mode++){
        QbertStartNetworkGame(mode,0x87654321);
        for(unsigned frame=0;frame<300;frame++){
            unsigned batch=1+frame%QBERT_MAX_BATCH;
            for(unsigned tick=0;tick<batch;tick++){
                QbertSetPlayerInput(0,0,frame%3==0,0,frame%3==1,0,0);
                QbertSetPlayerInput(1,0,frame%4==0,0,frame%4==1,0,0);
                QbertTick();
            }
            present();
        }
    }
    /* Exercise every adventure geometry and each colour-cycle stage. */
    for(unsigned level=1;level<=11;level++){
        QbertStartNetworkGame(1,level);qbert.level=level;qbert.round=1;
        GameResetLevel(0);qbert.transition_value=128;
        for(unsigned tick=0;tick<45;tick++){
            qbert.gamestate=QBERT_S_PLAYING;
            if(tick%12==0){
                for(unsigned i=0;i<256;i++)if(TileDepth(&qbert.tile_state[i])){
                    QbertTileState *t=&qbert.tile_state[i];t->fromcolour=t->colour;
                    t->colour=(t->colour+1)%3;t->transition_ticks=0;
                }
            }
            QbertTick();present();
        }
    }
    assert(partial>100);assert(total_rows<frames*128u*9u/10u);assert(cache_hits>100);
    assert(total_bytes<total_rows*64u*3u/4u);assert(repair_skipped>10000);
    printf("Board cache: %u replays, %u rebuilds, %u overflow fallbacks.\n",cache_hits,cache_rebuilds,cache_overflows);
    printf("Graphics row cache passed: %u frames, %u partial updates, %.1f rows/frame; every SPI bank matches the full firmware-rendered image.\n",frames,partial,(double)total_rows/frames);
    printf("Span payload: %u bytes versus %u whole-row bytes; %u repair bytes, %u overwritten repair bytes skipped; %u recovery frames.\n",total_bytes,total_rows*64u,repair_bytes,repair_skipped,recoveries);
    if(argc>1){
        FILE *out=fopen(argv[1],"w");assert(out);
        fprintf(out,"{\n  \"result\": \"PASS\",\n  \"frames\": %u,\n  \"partial_updates\": %u,\n  \"average_rows_read\": %.3f,\n  \"adventure_layouts\": 11,\n  \"maximum_updates_between_draws\": %u,\n  \"draw_does_not_mutate_simulation\": true,\n  \"original_draw_order_regressions\": true,\n  \"all_framebuffers_match_full_renderer\": true,\n  \"retained_esp_matches_full_renderer\": true,\n  \"lossless_horizontal_span_rle_stream_decoded\": true,\n  \"verified_blank_scanout_rows\": %u,\n  \"local_bank_repair_copies\": %u,\n  \"board_cache_replays\": %u,\n  \"board_cache_rebuilds\": %u,\n  \"board_cache_overflow_fallbacks\": %u,\n  \"decoded_span_bytes\": %u,\n  \"equivalent_whole_row_bytes\": %u,\n  \"repair_bytes\": %u,\n  \"overwritten_repair_bytes_skipped\": %u,\n  \"emptiness_check_bytes\": %u,\n  \"full_recovery_frames\": %u\n}\n",frames,partial,(double)total_rows/frames,QBERT_MAX_BATCH,empty_rows,repair_copies,cache_hits,cache_rebuilds,cache_overflows,total_bytes,total_rows*64u,repair_bytes,repair_skipped,empty_check_bytes,recoveries);
        assert(fclose(out)==0);
    }
    #ifdef QBERT_TEST_NATIVE
    printf("Native tile/sprite renderer: %u complete frames and %u eight-row bands match every reference pixel.\n",frames,native_bands);
    FILE *native_result=fopen("verification/native-graphics.json","w");assert(native_result);
    fprintf(native_result,"{\n  \"result\": \"PASS\",\n  \"frames\": %u,\n  \"bands\": %u,\n  \"all_pixels_match_firmware\": true,\n  \"simulation_unchanged\": true,\n  \"adventure_layouts\": 11\n}\n",frames,native_bands);
    assert(!fclose(native_result));
#endif
    coproc_ctx_free(&renderer);
    coproc_ctx_free(&reference_renderer);
    if(native_capture)assert(fclose(native_capture)==0);
    if(native_metadata)assert(fclose(native_metadata)==0);
    return 0;
}
