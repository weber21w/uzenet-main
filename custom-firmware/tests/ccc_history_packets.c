/* Emit deterministic complete packet traces for old/new firmware comparison. */
#include "uzenet_coproc.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t op,packet[2048];static uint16_t length;
static void reply(void*u,uint8_t o,uint8_t s,const void*p,uint16_t n){(void)u;(void)s;op=o;length=n;if(n)memcpy(packet,p,n);}
static void cmd(coproc_ctx_t*c,uint8_t o,const void*p,unsigned n){coproc_hdr_t h={0xa5,o,1,0,n};coproc_handle_packet(c,&h,p,reply);if(op==COPROC_RSP_ERROR)exit(2);}
static uint32_t seed=19;static unsigned rnd(void){seed=seed*1664525u+1013904223u;return seed;}
int main(int argc,char**argv){
 if(argc!=2)return 2;FILE*out=fopen(argv[1],"wb");if(!out)return 2;uint8_t arena[1024];
 for(unsigned w=1;w<=256;w++)for(unsigned scenario=0;scenario<4;scenario++){
  if(getenv("CCC_LEGACY_ONLY") && scenario!=1)continue;
  coproc_ctx_t c;coproc_ctx_init(&c,NULL,arena,sizeof(arena));coproc_cmd_fb_config_t fc={0};fc.width=w;fc.height=21;fc.out_fmt=COPROC_FMT_8BPP;fc.flags=0;fc.reserved=0xea;cmd(&c,COPROC_CMD_FB_CONFIG,&fc,sizeof(fc));
  for(unsigned frame=0;frame<24;frame++){
   for(unsigned i=0;i<w*21;i++){unsigned v=rnd();if(frame%6==0)c.fb_pixels[i]=v>>24;else if(frame%6==1)c.fb_pixels[i]=(i/w^i)&1?0x11:0x18;else if(frame%6==2)c.fb_pixels[i]=0x52;else if(frame%6==3 && v%19==0)c.fb_pixels[i]=v>>24;else if(frame%6==4)c.fb_pixels[i]=i%w<w/2?0xea:0x18;}
   unsigned y=0;while(y<21){uint8_t mode=scenario==1?COPROC_FB_PACK_CCC:0x0c;unsigned flags=COPROC_FB_READ_CAP256(w>=253?2:1)|COPROC_FB_READ_DELTA;
    if(scenario==2 && (frame%5==3 || y==8)){mode=COPROC_FB_PACK_CCC;flags=COPROC_FB_READ_CAP256(w>=253?2:1);} /* raw resynchronization */
    if(scenario==3 && ((frame+y)&1))mode=COPROC_FB_PACK_CCC; /* interleaved legacy sparse */
    coproc_cmd_fb_read_lines_t q={y,21-y,mode,flags};cmd(&c,COPROC_CMD_FB_READ_LINES,&q,sizeof(q));if(op!=COPROC_RSP_FB_LINES || length<8 || !packet[2])return 3;
    fwrite(&length,1,2,out);fwrite(packet,1,length,out);y+=packet[2]|packet[3]<<8;
   }
  }
  coproc_ctx_free(&c);
 }
 fclose(out);return 0;
}
