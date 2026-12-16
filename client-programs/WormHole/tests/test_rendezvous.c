#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../uw_rendezvous.h"
static int fail(const char*s){fprintf(stderr,"FAIL: %s\n",s);return 1;}
static int has(const uint8_t*p,size_t n,const char*s){size_t m=strlen(s),i;for(i=0;i+m<=n;i++)if(!memcmp(p+i,s,m))return 1;return 0;}
int main(void){
    const uint8_t id[2]={0xab,0xcd}; uint8_t json[UW_RV_JSON_MAX],body[UW_RV_MAX_BODY_BYTES]; size_t n; uw_rv_event ev;
    static const uint8_t msg[]={0x00,0x11,0xaa,0xff};
    if(!uw_rv_build_bind(id,"lothar.com/wormhole/text-or-file-xfer","0123456789",json,sizeof(json),&n)) return fail("bind");
    if(!has(json,n,"\"id\":\"abcd\"")||!has(json,n,"\"type\":\"bind\"")) return fail("bind shape");
    if(!uw_rv_build_add(id,"0",msg,sizeof(msg),json,sizeof(json),&n)) return fail("add");
    if(!has(json,n,"\"body\":\"0011aaff\"")) return fail("body hex");
    { const char a[]="{\"type\":\"allocated\",\"nameplate\":\"17\"}"; if(!uw_rv_parse((const uint8_t*)a,strlen(a),&ev,body,sizeof(body))||ev.type!=UW_RV_EVENT_ALLOCATED||strcmp(ev.nameplate,"17")) return fail("allocated parse"); }
    { const char m[]="{\"type\":\"message\",\"side\":\"0123456789\",\"phase\":\"7\",\"body\":\"0011aaff\"}"; if(!uw_rv_parse((const uint8_t*)m,strlen(m),&ev,body,sizeof(body))||ev.type!=UW_RV_EVENT_MESSAGE||strcmp(ev.phase,"7")||ev.body_len!=4||memcmp(body,msg,4)) return fail("message parse"); }
    /* Exact maximum body proves the parser no longer allocates a 641-byte hex temporary. */
    { size_t i; for(i=0;i<sizeof(body);i++) body[i]=(uint8_t)i; if(!uw_rv_build_add(id,"31",body,sizeof(body),json,sizeof(json),&n)) return fail("max add"); memset(body,0,sizeof(body));
      { uint8_t wrapped[UW_RV_JSON_MAX]; int w=snprintf((char*)wrapped,sizeof(wrapped),"{\"type\":\"message\",\"side\":\"0123456789\",\"phase\":\"31\",\"body\":\""); size_t prefix=(size_t)w; const char *bp=strstr((const char*)json,"\"body\":\""); const char *start=bp+8; const char *end=strchr(start,'\"'); size_t hn=(size_t)(end-start); if(prefix+hn+2>=sizeof(wrapped)) return fail("max wrap cap"); memcpy(wrapped+prefix,start,hn); wrapped[prefix+hn++]='\"'; wrapped[prefix+hn++]='}'; if(!uw_rv_parse(wrapped,prefix+hn,&ev,body,sizeof(body))||ev.body_len!=UW_RV_MAX_BODY_BYTES||body[319]!=(uint8_t)319) return fail("max body parse"); } }
    puts("PASS: Magic-Wormhole rendezvous JSON builders/parser including 320-byte streaming hex decode"); return 0;
}
