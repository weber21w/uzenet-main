#include "uzenet_coproc.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern unsigned long long ccc_encoder_calls;
static size_t live,peak;static unsigned op;static uint8_t response[2048];
static void *allocate(void*u,size_t n){(void)u;size_t*p=malloc(n+sizeof(*p));if(!p)return NULL;*p=n;live+=n;if(live>peak)peak=live;return p+1;}
static void release(void*u,void*v){(void)u;if(v){size_t*p=(size_t*)v-1;live-=*p;free(p);}}
static void send(void*u,uint8_t o,uint8_t s,const void*p,uint16_t n){(void)u;(void)s;op=o;if(n)memcpy(response,p,n);}
static void command(coproc_ctx_t*c,uint8_t o,const void*p,unsigned n){coproc_hdr_t h={0xa5,o,1,0,n};coproc_handle_packet(c,&h,p,send);if(op==COPROC_RSP_ERROR)exit(2);}
int main(void){coproc_ctx_t c;uint8_t arena[1024];coproc_platform_t pl={0};pl.alloc_fn=allocate;pl.free_fn=release;coproc_ctx_init(&c,&pl,arena,sizeof(arena));coproc_cmd_fb_config_t fc={0};fc.width=128;fc.height=80;fc.out_fmt=COPROC_FMT_8BPP;fc.flags=0;fc.reserved=0xea;command(&c,COPROC_CMD_FB_CONFIG,&fc,sizeof(fc));
 for(unsigned frame=0;frame<100;frame++){
  memset(c.fb_pixels,(frame/2)&1?0x11:0x52,10240);unsigned y=0;
  while(y<80){coproc_cmd_fb_read_lines_t q={y,80-y,COPROC_FB_PACK_CCC_RUNS,COPROC_FB_READ_DELTA|COPROC_FB_READ_CAP256(1)};command(&c,COPROC_CMD_FB_READ_LINES,&q,sizeof(q));if(op!=COPROC_RSP_FB_LINES||!response[2])return 3;y+=response[2]|response[3]<<8;}
 }
 printf("{\"frames\":100,\"encoder_calls\":%llu,\"live_dynamic_bytes\":%zu,\"peak_dynamic_bytes\":%zu}\n",ccc_encoder_calls,live,peak);coproc_ctx_free(&c);return live?4:0;
}
