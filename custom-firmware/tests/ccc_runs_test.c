/* Real packet-level adaptive CCC oracle: random/flat/stipple/tile scenes,
 * partial packet capacity, initial history, unchanged rows and raw recovery. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/uzenet_coproc.c"
static uint8_t reply[2048],op;static uint16_t size;
static void send(void*u,uint8_t o,uint8_t seq,const void*p,uint16_t n){(void)u;(void)seq;op=o;size=n;if(n)memcpy(reply,p,n);}
static void read_row(coproc_ctx_t*c,unsigned y,unsigned n,uint8_t mode,unsigned flags){
 coproc_cmd_fb_read_lines_t q={y,n,mode,flags};coproc_hdr_t h={0xa5,COPROC_CMD_FB_READ_LINES,1,0,sizeof(q)};op=0;coproc_handle_packet(c,&h,(uint8_t*)&q,send);
}
static size_t reject_history;
static void *test_alloc(void*u,size_t n){(void)u;return n==reject_history?NULL:malloc(n);}
static void test_free(void*u,void*p){(void)u;free(p);}
static uint32_t seed=1;static unsigned rnd(void){seed=seed*1664525+1013904223;return seed;}
static void put(uint8_t*r,unsigned x,const uint8_t*t,unsigned bw){r[2*x]=t[0];r[2*x+1]=t[1];r[2*bw+x]=t[2];r[3*bw+x]=t[3];}
static unsigned decode(uint8_t*r,const uint8_t*p,unsigned len,unsigned bw){
 unsigned at=0,tag=p[at++];
 if(tag==255){if(at+4*bw>len)exit(4);memcpy(r,p+at,4*bw);return at+4*bw;}
 if(tag==254){unsigned x=0;while(x<bw){if(at>=len)exit(4);unsigned t=p[at++],n=(t&63)+1;if(x+n>bw||t>=192)exit(4);
  if(t>=64){unsigned need=t<128?4:4*n;if(at+need>len)exit(4);for(unsigned j=0;j<n;j++)put(r,x+j,p+at+(t<128?0:4*j),bw);at+=need;}x+=n;}}
 else {if(at+tag*5>len)exit(4);while(tag--){unsigned x=p[at++];if(x>=bw)exit(4);put(r,x,p+at,bw);at+=4;}}
 return at;
}
int main(void){
 unsigned packets=0,rows=0,runrows=0,rawrows=0,sparserows=0;unsigned long bytes=0;
 for(unsigned width=4;width<=256;width+=4){
  coproc_ctx_t c;uint8_t arena[1024];reject_history=getenv("CCC_TEST_NO_HISTORY")?width*5u:0;coproc_platform_t pl={0};pl.alloc_fn=test_alloc;pl.free_fn=test_free;coproc_ctx_init(&c,&pl,arena,sizeof(arena));
  coproc_cmd_fb_config_t fc={0};fc.width=width;fc.height=20;fc.out_fmt=COPROC_FMT_8BPP;
  coproc_hdr_t h={0xa5,COPROC_CMD_FB_CONFIG,1,0,sizeof(fc)};coproc_handle_packet(&c,&h,(uint8_t*)&fc,send);if(!c.fb_pixels)return 2;
  uint8_t display[5][256]={{0}};
  for(unsigned frame=0;frame<100;frame++){
   if(frame%8)for(unsigned y=0;y<20;y++)for(unsigned x=0;x<width;x++){
    unsigned v=rnd();c.fb_pixels[y*width+x]=frame%8==1?v>>24:frame%8==2?0x11:frame%8==3?((x^y)&1?0x11:0x52):frame%8==4?((x/4)%7?0x52:0xff):frame%8==5?(v%32==0?v>>24:c.fb_pixels[y*width+x]):(x<width/2?0xea:0x18);
   }
   unsigned row=0;
   while(row<5){
    read_row(&c,row*4,(5-row)*4,COPROC_FB_PACK_CCC_RUNS,COPROC_FB_READ_DELTA);if(op!=COPROC_RSP_FB_LINES)return 3;
    uint8_t wire[2048];memcpy(wire,reply,size);unsigned length=size,done=(wire[2]|wire[3]<<8)/4;if(!done)return 3;
    unsigned pos=8;
    for(unsigned k=0;k<done;k++){
     unsigned tag=wire[pos];runrows+=tag==254;rawrows+=tag==255;sparserows+=tag<254;
     unsigned n=decode(display[row+k],wire+pos,length-pos,width/4);pos+=n;bytes+=n;rows++;
     read_row(&c,(row+k)*4,4,COPROC_FB_PACK_CCC,0);if(op!=COPROC_RSP_FB_LINES||size!=8+width||memcmp(display[row+k],reply+8,width))return 5;
    }
    if(pos!=length)return 4;row+=done;packets++;
   }
  }
  coproc_ctx_free(&c);
 }
 printf("{\"passed\":true,\"widths\":64,\"frames\":6400,\"rows\":%u,\"packets\":%u,\"run_rows\":%u,\"raw_rows\":%u,\"sparse_rows\":%u,\"data_bytes\":%lu}\n",rows,packets,runrows,rawrows,sparserows,bytes);return 0;
}
