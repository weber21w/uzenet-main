/* Maximum-load fixture and deadline instrumentation; never linked into ROM. */
#include "deadline_symbols.h"
#include "jnb_edge_cache.h"
#include "jnb_net_memory.h"
#include "cu_types.h"
#include "cu_avr.h"
#include "cu_ctr.h"
#include "cu_spir.h"
#include "filesys.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static cu_state_cpu_t *cpu;
static FILE *csv;
static unsigned target,issued,finished,measured,active;
static unsigned start_cycle,end_cycle,deadline_cycle,ended,has_deadline;
static unsigned cx,cy,ax,ay,image,profile,used,overflow,blocks;
static unsigned first_blocked;
static unsigned on_time,late,invalid,blocked,total_deadlines,max_elapsed,max_budget;
static int32_t min_margin=INT32_MAX,max_margin=INT32_MIN;
static unsigned worst_id;
static unsigned profile_count[4],profile_late[4];
#define WARMUP 64
static uint64_t pc_cycles[32768];
static unsigned min_sp=65535;
static unsigned min_sp_pc,min_sp_foreground_pc,last_foreground_pc;
static unsigned net_initialized,net_pumps,net_pump_blocked,net_rx_bytes,net_tx_bytes;
static unsigned net_pump_checks,net_pump_live,net_pump_gate,net_host_inputs;
static unsigned net_service_started,net_service_cycles,net_service_live;
static unsigned net_service_max;static uint64_t net_service_total;
static unsigned char net_pump_tiles[2304];
static unsigned net_queue_head,net_queue_tail,net_rx_ready,net_tx_ready;
static unsigned char net_queue[4096];
static unsigned net_offered_records,net_drain_live;
#if CHAT_FLOW
static unsigned chat_offset,chat_last_count,chat_acks,chat_pages,chat_page_at,ui_was_busy,menu_services,menu_physics;
static unsigned char chat_data[128];
#endif
static void network_control_byte(unsigned);
#if DEADLINE_INPUT_LATENCY
static void input_queue_watch(unsigned);
static void input_wire(unsigned,unsigned);
static void input_field(unsigned);
#endif
void jnb_deadline_account(unsigned pc,unsigned cycles){
    if(net_drain_live)return;
#if DEADLINE_INPUT_LATENCY
    if(net_initialized)input_queue_watch(cpu->cycle);
#endif
    if(issued>WARMUP){
#if DEADLINE_PROFILE
        if(active && !ended)pc_cycles[pc]+=cycles;
#endif
      if((active && !ended) || (DEADLINE_NETWORK && net_initialized) || DEADLINE_BOT_BUDGET){
        if(cpu->iors[0x5f]&128)last_foreground_pc=pc;
        unsigned sp=cpu->iors[0x5d]|(cpu->iors[0x5e]<<8);
        if(sp<min_sp){min_sp=sp;min_sp_pc=pc;min_sp_foreground_pc=last_foreground_pc;}
        if(sp<STACK_FLOOR){fprintf(stderr,"INVALID: stack overlaps static SRAM at pc=%04x foreground=%04x sp=%04x\n",pc*2,last_foreground_pc*2,sp);exit(2);}
      }
    }
}
unsigned jnb_deadline_stop;
static unsigned read8(unsigned a){return cpu->sram[a&4095];}
static void write8(unsigned a,unsigned v){cpu->sram[a&4095]=v;}
static void write16(unsigned a,unsigned v){write8(a,v);write8(a+1,v>>8);}
static void fail(const char *s){fprintf(stderr,"INVALID: %s at attempt %u\n",s,issued);exit(2);}
static unsigned sx[4],sy[4],images[4],flips[4];
static unsigned primary_sprites=4,butterfly_drawn_updates,butterfly_phase;
static unsigned butterfly_unique_positions;
static unsigned char butterfly_seen[256][352];
#if DEADLINE_NETWORK
static unsigned stats_called,stats_row,stats_seen;
static unsigned char stats_render[4][12];
static unsigned char stats_before[8][60];
static const unsigned char stats_fixture[4][13]={"025 KPH00180","999+KPH65535","000 KPH00000","273 KPH00600"};
#endif
#if FOOTER_LOAD
static unsigned footer_row;
static unsigned char footer_text[28],footer_before[8][60];
#endif
#if FOOTER_LOAD || DEADLINE_NETWORK
static unsigned footer_glyph(unsigned c){
    if(c>='A' && c<='Z')return c-'A';if(c>='1' && c<='9')return c-'1'+26;
    return c=='0'?35:c==' '?255:c=='.'?37:c==','?38:c=='-'?39:c=='<'?40:c=='>'?41:36;
}
#endif
#if DEADLINE_BOT_BUDGET
static unsigned sim_start[2],sim_live[2],sim_count[2],sim_peak[2],sim_max_bots;
#endif
#if HAS_BUTTERFLY
static void butterfly_position(unsigned *x,unsigned *y,unsigned *image){
#if BUTTERFLY_MOTION
    unsigned char *ram=cu_spir_get_state()->ram;
    *x=ram[0xd0b1]|ram[0xd0b2]<<8;*y=ram[0xd0b8];
    unsigned phase=ram[0xd0c0]&127;*image=(phase<6?phase:10-phase)|(ram[0xd0c0]&128);
#else
    unsigned phase=butterfly_phase,t=(phase&128)?(~phase)&255:phase;
    *x=64+t;*y=112+(t>>4);*image=(phase>>2)&7;if(*image>=6)*image=10-*image;
#endif
}
#endif
static unsigned expected_tiles(void){
    unsigned char occupied[32][44]={{0}};unsigned count=0;
    for(unsigned k=0;k<primary_sprites;k++)for(unsigned y=0;y<16;y++)for(unsigned x=0;x<16;x++){
#if OPAQUE_CELLS
        unsigned rx=flips[k]?15-x:x,m=FLASH_MASKS+images[k]*32+y*2;
        if(!(cpu->crom[m+rx/8]&(128u>>(rx&7))))continue;
#endif
        unsigned tx=(cx+sx[k]+x)>>3,ty=(cy+sy[k]+y)>>3;
        if(!occupied[ty][tx]++){count++;}
    }
#if HAS_BUTTERFLY
    if(read8(S_BUTTERFLY)){
        unsigned bx,by,bi;butterfly_position(&bx,&by,&bi);
        for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++)if(!occupied[(by+y)>>3][(bx+x)>>3]++)count++;
    }
#endif
    return count;
}
unsigned cu_esp_uzebox_status(unsigned cycle){
    if(!DEADLINE_NETWORK || !net_initialized)return 32;
    unsigned status=(int32_t)(cycle-net_tx_ready)>=0?32:0;
    /* PA7 asserted low (output) means that the AVR grants RX credit. */
    if(net_queue_head!=net_queue_tail && (cpu->iors[0x21]&128) &&
       (int32_t)(cycle-net_rx_ready)>=0)status|=128;
    return status;
}
/* Current CUEX separates incoming peer readiness from the MCU's TX flags.
 * Keep the same paced synthetic peer; do not override the core's UDRE/TXC. */
unsigned cu_esp_uzebox_read_ready(unsigned cycle){
    return cu_esp_uzebox_status(cycle)&128;
}
unsigned cu_esp_uzebox_write_ready(unsigned cycle){
    return !DEADLINE_NETWORK || !net_initialized || (int32_t)(cycle-net_tx_ready)>=0;
}
unsigned cu_esp_uzebox_read(unsigned cycle){
    if(!DEADLINE_NETWORK || !net_initialized)return 0;
    if(net_queue_tail==net_queue_head)fail("UART read without peer byte");
    unsigned value=net_queue[net_queue_tail++&4095];
    net_rx_ready=cycle+4960u;net_rx_bytes++;return value;
}
unsigned cu_esp_uzebox_write(unsigned value,unsigned cycle){
    (void)value;
    if(DEADLINE_NETWORK && net_initialized){
#if DEADLINE_INPUT_LATENCY
        input_wire(value,cycle);
#endif
        net_tx_ready=cycle+4960u;net_tx_bytes++;
        network_control_byte(value);
    }
    return 0;
}
#if DEADLINE_NETWORK
static unsigned crc8(unsigned crc,unsigned b){
    crc^=b;for(unsigned k=0;k<8;k++)crc=((crc<<1)^((crc&128)?7:0))&255;return crc;
}
static void enqueue(unsigned b){
    if(net_queue_head-net_queue_tail>=4096)fail("native peer queue overflow");
    net_queue[net_queue_head++&4095]=b;
}
static void escaped(unsigned b){if(b==0x7e || b==0x7d){enqueue(0x7d);b^=32;}enqueue(b);}
static void network_frame(unsigned first,unsigned count){
    net_offered_records+=count;
    unsigned char body[25]={0xb2,1,0};unsigned length=3+11*count;
    for(unsigned k=0;k<count;k++){
        unsigned car=first+k,p=S_PLAYER+car*14;unsigned char *v=body+3+11*k;
        v[0]=car;
#if DEADLINE_NETWORK==1
        v[7]=7;
#else
        unsigned x=read8(p)|(read8(p+1)<<8),y=read8(p+2)|(read8(p+3)<<8);
        int py=((int16_t)y>>6)+512;
        v[1]=x>>6;v[2]=(x>>14)|((py&63)<<2);v[3]=py>>6;
        v[4]=(x&63)|((y&3)<<6);v[5]=((y&63)>>2)|(((issued-1)%6)<<4);
        v[6]=0;v[7]=read8(p+9);v[8]=read8(p+11);v[9]=0;v[10]=issued;
#endif
    }
    unsigned crc=0;enqueue(0x7e);
    for(unsigned k=0;k<length;k++){crc=crc8(crc,body[k]);escaped(body[k]);}
    escaped(crc);enqueue(0x7e);
}
static void network_stats(void){
#if DEADLINE_NETWORK
    for(unsigned car=0;car<4;car++){
        unsigned char body[17]={0xb2,1,0,254,car};
        memcpy(body+5,stats_fixture[car],12);
        unsigned crc=0;enqueue(0x7e);
        for(unsigned k=0;k<17;k++){crc=crc8(crc,body[k]);escaped(body[k]);}
        escaped(crc);enqueue(0x7e);
    }
#endif
}
static void network_prepare(void){
    if(!net_initialized){
        unsigned char *n=cu_spir_get_state()->ram+JNB_NET_STORE;
        memset(n,0,JNB_NET_STATE_BYTES);
        n[34]=6;n[35]=1;n[36]=7;n[37]=9;
        n[JNB_NET_EPOCH_OFFSET]=1;n[JNB_NET_STREAM_OFFSET]=1;
        n[JNB_NET_PHASE_OFFSET]=2;n[JNB_NET_STARTED_OFFSET]=1;
        n[JNB_NET_LOADED_OFFSET]=1;n[JNB_NET_CONFIGURED_OFFSET]=1;
        write8(S_ACTIVE,1);write8(S_LOCAL_MASK,DEADLINE_NETWORK==1?1:2);
        write8(S_NETWORK_MASK,15);write8(S_NET_RUN,1);write8(S_NET_CHANGED,1);
        cpu->iors[0x21]|=128;cpu->iors[0x22]&=~128;
        net_rx_ready=net_tx_ready=cpu->cycle;
        /* Established idle UART: U2X plus empty transmit data register.
         * Current CUEX owns UDRE rather than importing it from peer status. */
        cpu->iors[0xc0]=2|32;cpu->iors[0xc1]=24;cpu->iors[0xc2]=6;
        cpu->iors[0xc4]=61;cpu->iors[0xc5]=0;
        for(unsigned k=0;k<4;k++)memcpy(cu_spir_get_state()->ram+0xd0c4+k*12,"000 KPH00000",12);
        net_initialized=1;
    }
    if(net_queue_head-net_queue_tail<256){
#if DEADLINE_NETWORK==1
        network_frame(1,2);network_frame(3,1);
#else
        network_frame(0,2);network_frame(2,2);
#endif
        if(issued%60==1)network_stats();
    }
}
/* Decode actual AVR control requests; empty chat reads must receive a real
 * tagged/CRC-framed reply, rather than timing out while snapshots arrive. */
static void network_control_byte(unsigned b){
    static unsigned char body[27];static unsigned n,escape;
    static unsigned last_tag=256,last_op;static unsigned char cached[22];static unsigned cached_n;
    if(b==0x7e){
        if(n>=4 && body[0]==0x30 && (body[2]==6 || body[2]==7)){
            unsigned crc=0;for(unsigned k=0;k<n;k++)crc=crc8(crc,body[k]);
            if(crc)fail("invalid AVR chat-control CRC");
            unsigned char reply[22]={0xb1,body[1],0x80};unsigned length=3;
#if CHAT_FLOW
            if(body[1]==last_tag && body[2]==last_op){memcpy(reply,cached,cached_n);length=cached_n;}
            else{
                if(body[2]==7 && chat_last_count){
                    unsigned page=chat_offset/28*28,count=chat_offset%28+chat_last_count;
                    unsigned char *ram=cu_spir_get_state()->ram;
                    for(unsigned k=0;k<count;k++){
                        unsigned c=chat_data[page+k];if(c>='a' && c<='z')c-=32;
                        if(ram[0xd090+k]!=c)fail("chat ACK before correct SPI message storage");
                    }
                    if(count==28 || chat_offset+chat_last_count==128){
                        unsigned now=read8(S_VSYNC)|(read8(S_VSYNC+1)<<8);
                        if(((now-chat_page_at)&65535)<180)fail("chat page acknowledged before its display lifetime");
                        chat_pages++;
                    }
                    chat_offset+=chat_last_count;chat_last_count=0;chat_acks++;
                }
                if(chat_offset<128){
                    unsigned count=128-chat_offset;if(count>14)count=14;
                    reply[2]=0xc0;reply[3]=DEADLINE_NETWORK==1?2:1;reply[4]=DEADLINE_NETWORK==1?1:2;
                    reply[5]=0;reply[6]=128;reply[7]=chat_offset;memcpy(reply+8,chat_data+chat_offset,count);
                    length=8+count;chat_last_count=count;
                    if(chat_offset%28+count==28 || chat_offset+count==128)chat_page_at=read8(S_VSYNC)|(read8(S_VSYNC+1)<<8);
                }
                last_tag=body[1];last_op=body[2];cached_n=length;memcpy(cached,reply,length);
            }
#endif
            crc=0;enqueue(0x7e);
            for(unsigned k=0;k<length;k++){crc=crc8(crc,reply[k]);escaped(reply[k]);}
            escaped(crc);enqueue(0x7e);
        }
        n=escape=0;return;
    }
    if(b==0x7d){escape=1;return;}
    if(escape){b^=32;escape=0;}
    if(n<sizeof body)body[n++]=b;
}
#endif
#if !DEADLINE_NETWORK
static void network_control_byte(unsigned b){(void)b;}
#endif
#if DEADLINE_INPUT_LATENCY
#include "input_latency.h"
#endif
static void check_edge_boot_cache(void){
    unsigned char *ram=cu_spir_get_state()->ram;
    for(unsigned x=0;x<JNB_EDGE_CACHE_PAIRS;x++)for(unsigned y=0;y<JNB_EDGE_CACHE_LINES;y++){
        unsigned a=(y*44+x)*2,p=(ram[a]|((unsigned)ram[a+1]<<8))>>3;
        unsigned q=(ram[a+2]|((unsigned)ram[a+3]<<8))>>3,packed=p|(q<<12);
        unsigned at=JNB_EDGE_CACHE_BASE+x*JNB_EDGE_CACHE_PAIR_BYTES+y*3;
        for(unsigned k=0;k<3;k++)if(ram[at+k]!=(uint8_t)(packed>>(k*8)))fail("boot edge cache differs from arena map");
    }
}
/* Check completed RAM tiles directly against flash scenery, sprite masks,
 * palettes and the foreground bitmap. Native work adds no emulated cycles. */
static void check_pixels(void){
    unsigned char seen[36]={0};unsigned pos=0;
    unsigned char coverage[32][44]={{0}};
    unsigned count=expected_tiles();
    for(unsigned k=0;k<primary_sprites;k++)for(unsigned y=0;y<16;y++)for(unsigned x=0;x<16;x++){
#if OPAQUE_CELLS
        unsigned rx=flips[k]?15-x:x,m=FLASH_MASKS+images[k]*32+y*2;
        if(!(cpu->crom[m+rx/8]&(128u>>(rx&7))))continue;
#endif
        coverage[(cy+sy[k]+y)>>3][(cx+sx[k]+x)>>3]=1;
    }
#if HAS_BUTTERFLY
    unsigned bx,by,bi;butterfly_position(&bx,&by,&bi);
    if(read8(S_BUTTERFLY)){
        if((int)bx-(int)cx<0 || bx+8>cx+240 || (int)by-(int)cy<0 || by+8>cy+160)fail("butterfly clipping");
        for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++)coverage[(by+y)>>3][(bx+x)>>3]=1;
    }
#endif
    unsigned char *ram=cu_spir_get_state()->ram;
    unsigned edges[168][2];
    for(unsigned y=0;y<168;y++)for(unsigned col=0;col<2;col++){
        unsigned wy=y<160?cy+y:256+y-160;
        unsigned at=(wy*44+(y<160?(cx>>3):0)+col)*2;
        edges[y][col]=ram[at]|((unsigned)ram[at+1]<<8);
    }
#if FOOTER_LOAD
    for(unsigned y=0;y<8;y++)for(unsigned x=0;x<30;x++){
        unsigned at=22528+y*88+x*2,expected=footer_before[y][x*2]|(footer_before[y][x*2+1]<<8);
        if(y==footer_row && x>=2){
            unsigned glyph=footer_glyph(footer_text[x-2]),bits=0;
            if(glyph!=255){
                if(PACKED_STATUS_FONT){unsigned at=FLASH_FONT+glyph*2;bits=((cpu->crom[at]|cpu->crom[at+1]<<8)>>((y-1)*3))&7;}
                else bits=cpu->crom[FLASH_FONT+glyph*5+y-1];
            }
            expected=FLASH_NET_ROWS+bits*8;
        }
        if((ram[at]|(ram[at+1]<<8))!=expected)fail("chat footer row differs from independent oracle or touched another row");
    }
#elif CHAT_FLOW
    if(!ui_was_busy && !read8(S_UI_OWNER) && !read8(S_UI_ROW))
#endif
#if !FOOTER_LOAD
#if DEADLINE_NETWORK
    if(stats_called)for(unsigned y=0;y<8;y++)for(unsigned x=0;x<30;x++){
        unsigned expected=stats_before[y][x*2]|stats_before[y][x*2+1]<<8;
        if(y==stats_row && x>=2 && x<30 && (x-2)%7<6){
            unsigned slot=(x-2)/7,pair=(x-2)%7,bits[2]={0,0};
            if(y>=1 && y<=5)for(unsigned g=0;g<2;g++){
                unsigned c=stats_render[slot][pair*2+g],glyph=footer_glyph(c);
                if(c=='+')bits[g]=y==3?7:(y==2 || y==4?2:0);
                else if(glyph!=255){unsigned a=FLASH_FONT+glyph*2;bits[g]=((cpu->crom[a]|cpu->crom[a+1]<<8)>>((y-1)*3))&7;}
            }
            expected=FLASH_STATS_ROWS+(bits[0]|bits[1]<<3)*8;
        }
        unsigned at=22528+y*88+x*2;
        if((ram[at]|ram[at+1]<<8)!=expected)fail("KPH HUD pointer differs from font oracle or changed icon/other row");
    }
#else
    for(unsigned k=0;k<4;k++)for(unsigned y=0;y<8;y++){
        unsigned score=(issued+k*23)%100,col=cpu->crom[FLASH_HUD_COLS+k];
        for(unsigned digit=0;digit<2;digit++){
            unsigned d=digit?score%10:score/10,fa=FLASH_HUD_ROWS+(d*8+y)*2;
            unsigned expected=(FLASH_BG_PIXELS+cpu->crom[fa]+((unsigned)cpu->crom[fa+1]<<8))&65535;
            unsigned at=22528+y*88+(col+digit)*2;
            if((ram[at]|((unsigned)ram[at+1]<<8))!=expected)fail("HUD row pointer differs from independent oracle");
        }
    }
#endif
#endif
    for(unsigned run=0;run<read8(S_RUN_COUNT);run++){
        unsigned first=read8(S_RUN_START+run);
        unsigned end=run+1<read8(S_RUN_COUNT)?read8(S_RUN_START+run+1):168;
#if HAS_BUTTERFLY
        /* Independent sparse-head decode, including later pointers shifted
         * by optional cell insertion. Check all rows, including empty/HUD. */
        unsigned hp=S_HOT_ROWS+run*11,head_pos=pos,gap=read8(S_STREAM+head_pos++),idx=read8(S_STREAM+head_pos++),flags=0;
        unsigned fine=first<160?(cx&7):0,tile_y=first<160?((cy+first)&7):0;
        if(!gap)flags|=1;
        if(fine){if(flags&1){gap=read8(S_STREAM+head_pos++);idx=read8(S_STREAM+head_pos++);}else gap=(gap-1)&255;if(!gap)flags|=2;}
        unsigned ptr=S_STREAM+head_pos;
        if(read8(hp)!=gap || (read8(hp+1)|(read8(hp+2)<<8))!=idx*64 ||
           (read8(hp+3)|(read8(hp+4)<<8))!=ptr || read8(hp+8)!=(flags|(fine<<2)|(tile_y<<5)))fail("sparse hot head differs from row stream");
#endif
        unsigned col=0,have=0;
        for(;;){
            if(pos>=256)fail("row stream did not terminate");
            unsigned gap=read8(S_STREAM+pos++),ri=read8(S_STREAM+pos++);
            if(gap==255)break;
            col=have?col+gap+1:gap;have=1;
            if(ri>=36 || seen[ri]++ || col>=31)fail("invalid RAM tile mapping");
            if(first>=160)fail("sprite allocation entered HUD");
            unsigned tx=(cx>>3)+col,ty=(cy+first)>>3;
            if(!coverage[ty][tx])fail("allocated cell absent from independent footprint");
            coverage[ty][tx]=0;
            for(unsigned y=first;y<end;y++){
                unsigned wy=y<160?cy+y:256+y-160,py=wy&7;
                if(y<160 && (col==0 || (col==1 && (cx&7))))edges[y][col]=S_RAMBASE+ri*64+py*8;
                unsigned at=(wy*44+(y<160?(cx>>3):0)+col)*2;
                unsigned source=ram[at]|(ram[at+1]<<8);
                for(unsigned px=0;px<8;px++){
                    unsigned value=cpu->crom[(source+px)&65535];
                    int screen_x=(int)(col*8+px)-(int)(y<160?(cx&7):0);
                    if(y<160 && screen_x>=0 && screen_x<240){
                        unsigned wx=cx+screen_x;
                        for(unsigned k=0;k<primary_sprites;k++){
                            if(screen_x<(int)sx[k] || screen_x>=(int)(sx[k]+16) || y<sy[k] || y>=sy[k]+16)continue;
                            unsigned rx=flips[k]?15-(screen_x-sx[k]):screen_x-sx[k],ry=y-sy[k];
                            unsigned m=FLASH_MASKS+images[k]*32+ry*2;
                            unsigned bits=(cpu->crom[m]<<8)|cpu->crom[m+1];
                            if(!(bits&(32768u>>rx)))continue;
                            unsigned fg=(read8(S_BANKS)-1)*65536u+0xd000u+wy*44+(wx>>3);
                            if(ram[fg]&(128u>>(wx&7)))continue;
                            unsigned index=images[k]*256+ry*16+rx;
                            unsigned material=PACKED_SOURCE_ROWS?(cpu->crom[FLASH_PIXELS+index/2]>>((index&1)*4))&15:cpu->crom[FLASH_PIXELS+index];
                            value=cpu->crom[FLASH_PALETTES+k*16+material];
                        }
#if HAS_BUTTERFLY
                        if(read8(S_BUTTERFLY) && wx>=bx && wx<bx+8 && wy>=by && wy<by+8){
                            unsigned color=butterfly_artwork[bi&127][(wy-by)*8+((bi&128)?7-(wx-bx):wx-bx)];
                            if(color!=207)value=color;
                        }
#endif
                    }
                    if(read8(S_RAMBASE+ri*64+py*8+px)!=value){
                        fprintf(stderr,"pixel mismatch attempt=%u tile=%u screen=(%d,%u) actual=%u expected=%u bg=%u image=%u camera=(%u,%u) py=%u source=%u sp=%u minpc=%04x fgpc=%04x banks=%u\n",issued,ri,screen_x,y,read8(S_RAMBASE+ri*64+py*8+px),value,cpu->crom[(source+px)&65535],image,cx,cy,py,source,min_sp,min_sp_pc*2,min_sp_foreground_pc*2,read8(S_BANKS));
                        for(unsigned k=0;k<4;k++)fprintf(stderr,"sprite%u=(%u,%u) mask=%u pixels=%u palette=%u flags=%u\n",k,sx[k],sy[k],read8(S_SPRITES+k*16+10)|(read8(S_SPRITES+k*16+11)<<8),read8(S_SPRITES+k*16+8)|(read8(S_SPRITES+k*16+9)<<8),read8(S_SPRITES+k*16+12)|(read8(S_SPRITES+k*16+13)<<8),read8(S_SPRITES+k*16+14));
                        fail("completed tile differs from independent pixel oracle");
                    }
                }
            }
        }
    }
    for(unsigned k=0;k<36;k++)if(seen[k]!=(k<count))fail("allocated tile absent from row stream");
    for(unsigned y=0;y<32;y++)for(unsigned x=0;x<44;x++)
        if(coverage[y][x])fail("visible mask cell omitted from compositor");
    for(unsigned y=0;y<168;y++){
        unsigned packed=(edges[y][0]>>3)|((edges[y][1]>>3)<<12);
        for(unsigned k=0;k<3;k++)if(read8(S_EDGE_POINTERS+y*3+k)!=(uint8_t)(packed>>(k*8)))fail("published edge pointers differ from independent oracle");
    }
}
static unsigned rng;
static unsigned random32(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static unsigned fits(unsigned x,unsigned y,unsigned count){
    if(x+16>240 || y+16>160 || !((cx+x)&7) || !((cy+y)&7))return 0;
    int tx=(cx+x)>>3,ty=(cy+y)>>3;
    for(unsigned k=0;k<count;k++){
        int dx=tx-(int)((cx+sx[k])>>3),dy=ty-(int)((cy+sy[k])>>3);
        if(dx>-3 && dx<3 && dy>-3 && dy<3)return 0;
    }
    return 1;
}
static unsigned foreground_cost(unsigned x,unsigned y,unsigned frame){
    unsigned cost=0;
    for(unsigned row=0;row<16;row++){
        unsigned m=FLASH_MASKS+frame*32+row*2;
        if(!(cpu->crom[m]|cpu->crom[m+1]))continue;
        unsigned wx=cx+x,wy=cy+y+row;
        if(cpu->crom[FLASH_FG_PRESENCE+(wy>>3)*11+(wx>>5)])cost+=32;
    }
    if(((cx+x)>>3)==(cx>>3))cost+=24;
    return cost;
}
static void geometry(unsigned n){
#if DEADLINE_SEARCH
    rng=DEADLINE_SEED^(n*0x9e3779b9U)^0xa341316cU;
    if(!rng)rng=1;
    cx=random32()%113;cy=random32()%97;profile=n%4;
    unsigned old_y=read8(S_EDGE_Y)|(read8(S_EDGE_Y+1)<<8);
    if(read8(S_EDGE_X)==(cx>>3) && old_y==cy)cy=(cy+1)%97;
    static const unsigned ys[4]={0,40,80,136};
    for(unsigned k=0;k<4;k++){
        images[k]=(n%3)?6:random32()%9;flips[k]=random32()&1;
        if(profile<2){
            unsigned phase_x=1+random32()%7,phase_y=1+random32()%7;
            sx[k]=(profile?8*(random32()%28):0)+((phase_x+8-(cx&7))&7);
            sy[k]=ys[k]+((phase_y+8-(cy&7))&7);
        }else{
            unsigned best=0,found=0;
            for(unsigned tries=0;tries<512;tries++){
                unsigned x=random32()%225,y=random32()%145;
                if(!fits(x,y,k))continue;
                unsigned score=foreground_cost(x,y,images[k]);
                if(!found || score>best){sx[k]=x;sy[k]=y;best=score;found=1;}
                if(profile==3 || tries>=63)break;
            }
            if(!found)fail("search could not place four disjoint sprites");
        }
        if(!fits(sx[k],sy[k],k))fail("search footprint is clipped, aligned or overlapping");
    }
    ax=(cx+sx[0])&7;ay=(cy+sy[0])&7;image=images[0];
#else
    cx=(n*17u)%113u;cy=72u+(n*7u)%25u;
    ax=1u+n%7u;ay=1u+(n/7u)%7u;image=(n/49u)%9u;profile=(n/441u)%4u;
    static const unsigned xs[4][4]={{0,64,128,192},{0,64,128,192},{0,128,0,128},{0,0,0,0}};
    static const unsigned ys[4][4]={{0,40,80,136},{80,80,80,80},{24,24,112,112},{0,40,80,136}};
    for(unsigned k=0;k<4;k++){
        sx[k]=xs[profile][k]+((ax+8-(cx&7))&7);
        sy[k]=ys[profile][k]+((ay+8-(cy&7))&7);
        images[k]=image;flips[k]=1;
        if(sx[k]+16>240 || sy[k]+16>160)fail("sprite clipped");
    }
#endif
    primary_sprites=4;
#if DEADLINE_DECORATIONS
    unsigned kind=n%5;
    if(kind>=3)primary_sprites=6-kind;
    else for(unsigned k=0;k<kind;k++){
        unsigned delta=(8-((cx+sx[k])&7))&7;
        if(sx[k]+delta+16<=240)sx[k]+=delta;else sx[k]-=(cx+sx[k])&7;
    }
#endif
}
static void finish(void){
    if(!ended || !has_deadline)return;
    unsigned elapsed=end_cycle-start_cycle,budget=deadline_cycle-start_cycle;
    int32_t margin=(int32_t)(deadline_cycle-end_cycle);
    unsigned timely=margin>=0;
    if(timely==first_blocked)fail("deadline timestamp and actual raster gate disagree");
    finished++;
    if(issued>WARMUP){
        measured++;on_time+=timely;late+=!timely;blocked+=blocks;
#if HAS_BUTTERFLY
        butterfly_drawn_updates+=read8(S_BUTTERFLY)!=0;
        if(read8(S_BUTTERFLY)){
            unsigned x,y,image;butterfly_position(&x,&y,&image);
            if(x>=352 || y>=256)fail("butterfly world bounds");
            if(!butterfly_seen[y][x]){butterfly_seen[y][x]=1;butterfly_unique_positions++;}
        }
#endif
        invalid+=used!=expected_tiles() || overflow;
        profile_count[profile]++;profile_late[profile]+=!timely;
        if(elapsed>max_elapsed)max_elapsed=elapsed;
        if(budget>max_budget)max_budget=budget;
        if(margin<min_margin){min_margin=margin;worst_id=measured;}
        if(margin>max_margin)max_margin=margin;
        fprintf(csv,"%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%u,%u",
            measured,profile,cx,cy,ax,ay,image,used,overflow,start_cycle,deadline_cycle,end_cycle,elapsed,margin,timely,blocks);
        for(unsigned k=0;k<4;k++)fprintf(csv,",%u,%u,%u,%u",sx[k],sy[k],images[k],flips[k]);
        fprintf(csv,",%u,%u\n",issued-1,net_service_cycles);
        net_service_total+=net_service_cycles;
        if(net_service_cycles>net_service_max)net_service_max=net_service_cycles;
        if(!(measured%500)){fprintf(stderr,"attempts=%u on_time=%u late=%u min_margin=%d cycles\n",measured,on_time,late,min_margin);fflush(stderr);}
        if(measured==target)jnb_deadline_stop=1;
    }
    active=0;
}
void jnb_deadline_hook(unsigned pc){
#if DEADLINE_NETWORK
    if(net_initialized && read8(S_STAGE)==4)fail("production network protocol error");
    if(net_drain_live)return;
#if DEADLINE_INPUT_LATENCY
    if(net_initialized && pc==PC_INPUT_FIELD)input_field(cpu->cycle);
#endif
    if(pc==PC_STATS && active && !ended){
        stats_called=1;stats_row=read8(S_HUD)&7;
        unsigned char *ram=cu_spir_get_state()->ram;
        for(unsigned y=0;y<8;y++)memcpy(stats_before[y],ram+22528+y*88,60);
        for(unsigned k=0;k<4;k++){
            memcpy(stats_render[k],ram+0xd0c4+k*12,12);
            if(!memcmp(stats_render[k],stats_fixture[k],12))stats_seen|=1u<<k;
            else if(memcmp(stats_render[k],"000 KPH00000",12))fail("stats UART parser stored corrupt text");
        }
    }
    if(pc==PC_NET_SERVICE && active && !ended){net_service_started=cpu->cycle;net_service_live=1;}
    if(pc==PC_NET_SERVICE_RETURN && net_service_live){
        net_service_cycles=cpu->cycle-net_service_started;net_service_live=0;
#if CHAT_FLOW
        if(read8(S_UI_MENU)){
            menu_services++;
            if(cu_spir_get_state()->ram[JNB_NET_STORE+JNB_NET_PADS_OFFSET])fail("menu buttons leaked into online movement");
        }
#endif
    }
    if(pc==PC_NET_PUMP && net_initialized){
        if(net_pump_live)fail("nested idle pump");
        memcpy(net_pump_tiles,cpu->sram+S_RAMBASE,2304);
        net_pump_gate=read8(S_LOADING);net_pump_live=1;net_pumps++;
    }
    if(pc==PC_NET_PUMP_RETURN && net_pump_live){
        if(memcmp(net_pump_tiles,cpu->sram+S_RAMBASE,2304) || read8(S_LOADING)!=net_pump_gate)
            fail("idle pump did not restore complete compositor and gate");
        check_edge_boot_cache();net_pump_live=0;net_pump_checks++;
    }
#endif
    if(read8(S_STAGE)!=3 || !read8(S_READY))return;
#if DEADLINE_BOT_BUDGET
    if(issued>WARMUP){
        unsigned entry[2]={PC_SIM_INPUT,PC_SIM_PHYSICS},leave[2]={PC_SIM_INPUT_RET,PC_SIM_PHYSICS_RET};
        for(unsigned k=0;k<2;k++){
            if(pc==entry[k]){
#if CHAT_FLOW
                if(k==1 && read8(S_UI_MENU))menu_physics++;
#endif
                sim_start[k]=cpu->cycle;sim_live[k]=1;
                unsigned mask=read8(S_BOT_ENABLED)&15,bots=0;while(mask){bots+=mask&1;mask>>=1;}
                if(bots>sim_max_bots)sim_max_bots=bots;
            }
            if(pc==leave[k] && sim_live[k]){
                unsigned elapsed=cpu->cycle-sim_start[k]+4;sim_live[k]=0;sim_count[k]++;
                if(elapsed>sim_peak[k])sim_peak[k]=elapsed;
            }
        }
    }
#endif
    if(pc==PC_BEGIN){
#if HAS_EDGE_CACHE
        if(!issued || DEADLINE_NETWORK)check_edge_boot_cache();
#endif
        if(active)fail("new guard interval before previous deadline");
        if(cpu->iors[24]!=1)fail("guard-begin instruction is not storing one");
        if(read8(S_LOADING))fail("guard was already raised before interval start");
        active=1;issued++;start_cycle=cpu->cycle;ended=has_deadline=blocks=0;
        net_service_cycles=0;
#if DEADLINE_NETWORK
        stats_called=0;
#endif
        geometry(issued-1);
        /* Keep descriptor preparation on its normal four-visible-player path.
         * P0 centers the camera; exact renderer descriptors are set at commit. */
        write8(S_ENABLED,15);write8(S_TEAMS,0);write8(S_ACTIVE,DEADLINE_NETWORK!=0);
        for(unsigned k=0;k<4;k++){
            unsigned p=S_PLAYER+k*14;
            write16(p,(cx+(k?sx[k]:120))*64);write16(p+2,(cy+(k?sy[k]:80))*64);
            write8(p+9,40);write8(p+10,0);write8(p+12,0);write8(p+13,0);
        }
#if DEADLINE_NETWORK
        network_prepare();
#endif
    }else if(pc==PC_COMMIT && active){
#if CHAT_FLOW
        ui_was_busy=read8(S_UI_OWNER)||read8(S_UI_ROW)||read8(S_CHAT_FLAGS)&128;
#endif
#if FOOTER_LOAD
        unsigned char *ram=cu_spir_get_state()->ram;
        const unsigned char pattern[]="CHAT 0123456789, OK? <HELLO>. ";
        for(unsigned k=0;k<28;k++)ram[0xd090+k]=footer_text[k]=pattern[k%(sizeof pattern-1)];
        footer_row=1+(issued-1)%5;
        for(unsigned y=0;y<8;y++)memcpy(footer_before[y],ram+22528+y*88,60);
        write8(S_UI_OWNER,3);write8(S_UI_ROW,footer_row+1);write8(S_CHAT_FLAGS,128+28);write8(S_CHAT_STAMP,read8(S_VSYNC));
#endif
#if HAS_BUTTERFLY
        butterfly_phase=read8(S_GAME_FRAME);
#endif
#if DEADLINE_NETWORK==1
        unsigned char *net_image=cu_spir_get_state()->ram+JNB_NET_STORE;
        if(net_image[JNB_NET_PADS_OFFSET+1]==7 && net_image[JNB_NET_PADS_OFFSET+2]==7 &&
           net_image[JNB_NET_PADS_OFFSET+3]==7)net_host_inputs++;
#endif
        unsigned old_y=read8(S_EDGE_Y)|(read8(S_EDGE_Y+1)<<8);
        if(read8(S_EDGE_X)==(cx>>3) && old_y==cy)fail("camera did not invalidate edge cache");
        write8(S_CAMERA_X,cx);write8(S_CAMERA_Y,cy);
        write8(S_SPRING,(issued-1)%6);
        if(issued>1 && read8(S_SHOWN)==read8(S_SPRING))fail("spring did not change");
        write8(S_EFFECT,2);
        for(unsigned k=0;k<4;k++){
            unsigned p=S_SPRITES+k*16;
            write16(p,sx[k]);write16(p+2,sy[k]);write8(p+4,16);write8(p+5,16);
            write8(p+6,16);write8(p+7,2);
            write16(p+8,(PACKED_SOURCE_ROWS?2:1)*FLASH_PIXELS+images[k]*256);write16(p+10,FLASH_MASKS+images[k]*32);
            write16(p+12,FLASH_PALETTES+k*16);write8(p+14,flips[k]);write8(p+15,k<primary_sprites?1:0);
            unsigned score=(issued+k*23)%100;
#if !FOOTER_LOAD && !DEADLINE_NETWORK
#if CHAT_FLOW
            if(!ui_was_busy)
#endif
            if(read8(S_HUD+k)==score)fail("HUD score did not change");
#endif
            write8(S_PLAYER+k*14+11,score);
        }
    }else if(pc==PC_END && active){
        if(cpu->iors[1])fail("nonzero ABI register at guard clear");
        ended=1;end_cycle=cpu->cycle+2; /* linked STS completes in two clocks */
        used=read8(S_TILES);overflow=read8(S_OVERFLOW);
        if(used!=expected_tiles() || overflow)fail("independent destination footprint differs from allocation");
        check_pixels();
        if(!read8(S_MUSIC))fail("music disabled");
        finish();
    }else if(pc==PC_RASTER && !active && net_initialized && read8(S_LOADING)){
        if(issued>WARMUP)net_pump_blocked++;
    }else if(pc==PC_RASTER && active){
        if(issued>WARMUP)total_deadlines++;
        unsigned gate=read8(S_LOADING)!=0;
        if(gate==ended)fail("loading gate and interval markers disagree");
        blocks+=gate;
        if(!has_deadline){has_deadline=1;deadline_cycle=cpu->cycle;first_blocked=gate;}
        finish();
    }
}
int main(int argc,char **argv){
#if CHAT_FLOW
    const unsigned char text[]="hello, UzeNet. 0123456789 <CHAT> ? ";
    for(unsigned k=0;k<128;k++)chat_data[k]=text[k%(sizeof text-1)];
#endif
    if(argc!=4)return 2;target=atoi(argv[2]);
    cpu=cu_avr_get_state();char name[128];filesys_setpath(argv[1],name,sizeof name);
    FILE *f=fopen(argv[1],"rb");if(!f)return 2;
    memset(cpu->crom,255,sizeof cpu->crom);fseek(f,512,SEEK_SET);fread(cpu->crom,1,61440,f);fclose(f);
#if DEADLINE_NETWORK
    for(unsigned n=0;n<64;n++)for(unsigned x=0;x<8;x++){
        unsigned bits=x<3?n&7:(n>>3)&7,col=x<4?x:x-4;
        unsigned expected=col<3 && (bits&(4>>col))?255:0x49;
        if(cpu->crom[FLASH_STATS_ROWS+n*8+x]!=expected)fail("paired glyph pixels differ from independent oracle");
    }
#endif
    cu_spir_set_size(64);cu_avr_autofuse(FALSE);cu_avr_reset();cu_ctr_setsnes(0,0);
    csv=fopen(argv[3],"w");if(!csv)return 2;
    fprintf(csv,"attempt,layout,camera_x,camera_y,world_align_x,world_align_y,image,ram_tiles,overflow,start_cycle,deadline_cycle,finish_cycle,elapsed_cycles,margin_cycles,on_time,blocked_rasters");
    for(unsigned k=0;k<4;k++)fprintf(csv,",x%u,y%u,image%u,flip%u",k,k,k,k);
    fprintf(csv,",case_index,network_service_cycles\n");
    unsigned frame=0,ready=0;
    while(frame<target*5u+2000u && !jnb_deadline_stop){
        unsigned r=cu_avr_run();
        if(r&CU_GET_FRAME){
            frame++;
            if(!ready && read8(S_LOADED) && read8(S_STAGE)==5)ready=frame;
            if(ready && frame==ready+30)cu_ctr_setsnes(0,8);
            if(ready && frame==ready+40)cu_ctr_setsnes(0,0);
#if CHAT_FLOW
            if(ready && frame==ready+100)cu_ctr_setsnes(0,8);
            if(ready && frame==ready+104)cu_ctr_setsnes(0,0);
            if(ready && frame==ready+120)cu_ctr_setsnes(0,32);
            if(ready && frame==ready+124)cu_ctr_setsnes(0,0);
            if(ready && frame==ready+140)cu_ctr_setsnes(0,16);
            if(ready && frame==ready+144)cu_ctr_setsnes(0,0);
            if(ready && frame==ready+330)cu_ctr_setsnes(0,1);
            if(ready && frame==ready+334)cu_ctr_setsnes(0,0);
#endif
        }
    }
    fclose(csv);
    if(!jnb_deadline_stop || measured!=target)fail("test did not complete");
#if CHAT_FLOW
    if(chat_offset!=128 || chat_acks!=10 || chat_pages!=5)fail("full chat message did not finish paging and acknowledgement");
    if(menu_services<180 || read8(S_UI_MENU))fail("online menu flow did not open, retain chat and resume");
#if DEADLINE_NETWORK==1 && DEADLINE_BOT_BUDGET
    if(menu_physics<180)fail("host physics paused during its online menu");
#endif
#endif
#if DEADLINE_NETWORK
    if(stats_seen!=15)fail("all four stats frames must pass actual AVR UART/parser and reach HUD");
    char hud_path[2048];snprintf(hud_path,sizeof hud_path,"%s.hud.ppm",argv[3]);
    FILE *hf=fopen(hud_path,"wb");if(!hf)return 2;fprintf(hf,"P6\n240 8\n255\n");
    for(unsigned y=0;y<8;y++)for(unsigned x=0;x<240;x++){
        unsigned a=22528+y*88+(x/8)*2;unsigned char *ram=cu_spir_get_state()->ram;
        unsigned ptr=ram[a]|ram[a+1]<<8,c=cpu->crom[(ptr+x%8)&65535];
        fputc((c&7)*255/7,hf);fputc(((c>>3)&7)*255/7,hf);fputc((c>>6)*255/3,hf);
    }
    fclose(hf);
#endif
    char profile_path[2048];snprintf(profile_path,sizeof profile_path,"%s.profile.csv",argv[3]);
    FILE *pf=fopen(profile_path,"w");if(!pf)return 2;
    fprintf(pf,"pc,cycles\n");
    for(unsigned i=0;i<32768;i++)if(pc_cycles[i])fprintf(pf,"%u,%llu\n",i*2,(unsigned long long)pc_cycles[i]);
    fclose(pf);
    printf("{\"attempts\":%u,\"on_time\":%u,\"late\":%u,\"invalid_load_attempts\":%u,\"ram_tiles_per_attempt\":36,\"blocked_raster_entries\":%u,\"raster_deadlines_observed\":%u,\"minimum_margin_cycles\":%d,\"maximum_margin_cycles\":%d,\"maximum_elapsed_cycles\":%u,\"maximum_budget_cycles\":%u,\"worst_attempt\":%u,\"layouts\":[",
        measured,on_time,late,invalid,blocked,total_deadlines,min_margin,max_margin,max_elapsed,max_budget,worst_id);
    for(unsigned k=0;k<4;k++)printf("%s{\"layout\":%u,\"attempts\":%u,\"late\":%u}",k?",":"",k,profile_count[k],profile_late[k]);
    unsigned accepted_updates=net_host_inputs;
#if DEADLINE_NETWORK==2
    for(unsigned k=0;k<4;k++)accepted_updates+=read8(S_RX_UPDATES+k*2)|(read8(S_RX_UPDATES+k*2+1)<<8);
#endif
    /* These counters belong to the measured run. An opt-in delivery audit
     * resumes normal production code without geometry hooks or new offers,
     * and cannot change timing, profile, pixel or stack results above. */
    unsigned timed_rx=net_rx_bytes,timed_tx=net_tx_bytes;
    unsigned drain_updates=accepted_updates,drain_calls=0;
    unsigned queued_at_cutoff=net_queue_head-net_queue_tail;
#if DEADLINE_DRAIN_AUDIT && DEADLINE_NETWORK==2
    net_drain_live=1;jnb_deadline_stop=0;
    while(drain_updates<net_offered_records && drain_calls<20u*262u){
        cu_avr_run();drain_calls++;drain_updates=0;
        for(unsigned k=0;k<4;k++)drain_updates+=read8(S_RX_UPDATES+k*2)|(read8(S_RX_UPDATES+k*2+1)<<8);
    }
    if(drain_updates!=net_offered_records)fail("offered client records did not drain after timing cutoff");
#endif
    printf("],\"pixel_oracle_attempts\":%u,\"profiled_stack_bytes\":%u,\"profiled_stack_headroom\":%u,\"network_pump_calls\":%u,\"network_pump_restore_checks\":%u,\"network_pump_blocked_rasters\":%u,\"network_rx_bytes\":%u,\"network_tx_bytes\":%u,\"network_accepted_state_updates\":%u,\"maximum_network_service_cycles\":%u,\"average_network_service_cycles\":%.3f",measured,min_sp==65535?0:4351-min_sp,min_sp==65535?0:min_sp-STACK_FLOOR,net_pumps,net_pump_checks,net_pump_blocked,timed_rx,timed_tx,accepted_updates,net_service_max,(double)net_service_total/measured);
#if DEADLINE_NETWORK
    printf(",\"stats_uart_hud_seats\":%u",stats_seen);
#endif
#if DEADLINE_BOT_BUDGET
    printf(",\"simulation_budget\":{\"input_calls\":%u,\"physics_calls\":%u,\"maximum_input_cycles\":%u,\"maximum_physics_cycles\":%u,\"maximum_bot_slots\":%u}",sim_count[0],sim_count[1],sim_peak[0],sim_peak[1],sim_max_bots);
#endif
#if DEADLINE_DRAIN_AUDIT && DEADLINE_NETWORK==2
    printf(",\"network_delivery_audit\":{\"offered_records\":%u,\"accepted_at_cutoff\":%u,\"accepted_after_drain\":%u,\"peer_queue_bytes_at_cutoff\":%u,\"peer_queue_bytes_after_drain\":%u,\"drain_core_calls\":%u}",net_offered_records,accepted_updates,drain_updates,queued_at_cutoff,net_queue_head-net_queue_tail,drain_calls);
#endif
#if DEADLINE_INPUT_LATENCY
    char input_path[2048];snprintf(input_path,sizeof input_path,"%s.input.csv",argv[3]);input_report(input_path);
#endif
#if CHAT_FLOW
    printf(",\"chat_bytes_consumed\":%u,\"chat_chunk_acks\":%u,\"chat_pages_displayed\":%u,\"online_menu_neutral_input_checks\":%u,\"host_physics_steps_during_menu\":%u",chat_offset,chat_acks,chat_pages,menu_services,menu_physics);
#endif
    printf(",\"butterfly_drawn_updates\":%u,\"butterfly_unique_positions\":%u}\n",butterfly_drawn_updates,butterfly_unique_positions);
    return min_sp==65535 || min_sp>=STACK_FLOOR?0:2;
}
