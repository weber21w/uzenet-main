#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../uw_websocket.h"
static int fail(const char*s){fprintf(stderr,"FAIL: %s\n",s);return 1;}
int main(void){
    static const uint8_t key[16]="the sample nonce";
    static const char response[]=
        "HTTP/1.1 101 Switching Protocols\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n\r\n";
    uint8_t req[320],payload[64]; char key64[25]; size_t rn=0,c=0,en=0; uint8_t op=0; uw_ws_parser p; int r;
    if(!uw_ws_build_upgrade_request("example.com","/chat",key,req,sizeof(req),&rn,key64)) return fail("upgrade request");
    if(strcmp(key64,"dGhlIHNhbXBsZSBub25jZQ==")) return fail("RFC key base64");
    if(!uw_ws_verify_upgrade_response((const uint8_t*)response,strlen(response),key64)) return fail("RFC accept");
    if(rn<20||memcmp(req,"GET /chat HTTP/1.1\r\n",20)) return fail("request line");
    uw_ws_parser_init(&p);
    { static const uint8_t frame[]={0x81,0x05,'h','e','l','l','o'};
      r=uw_ws_parser_feed(&p,frame,sizeof(frame),&c,payload,sizeof(payload),&en,&op);
      if(r!=UW_WS_FEED_EVENT||c!=sizeof(frame)||op!=UW_WS_OP_TEXT||en!=5||memcmp(payload,"hello",5)) return fail("text frame"); }
    uw_ws_parser_init(&p);
    { static const uint8_t f1[]={0x01,0x03,'a','b','c'}; static const uint8_t f2[]={0x80,0x02,'d','e'};
      r=uw_ws_parser_feed(&p,f1,sizeof(f1),&c,payload,sizeof(payload),&en,&op); if(r!=UW_WS_FEED_MORE) return fail("fragment first");
      r=uw_ws_parser_feed(&p,f2,sizeof(f2),&c,payload,sizeof(payload),&en,&op); if(r!=UW_WS_FEED_EVENT||op!=UW_WS_OP_TEXT||en!=5||memcmp(payload,"abcde",5)) return fail("fragment final"); }
    uw_ws_parser_init(&p);
    { static const uint8_t empty[]={0x89,0};
      r=uw_ws_parser_feed(&p,empty,sizeof(empty),&c,payload,sizeof(payload),&en,&op);
      if(r!=UW_WS_FEED_EVENT||en||op!=UW_WS_OP_PING) return fail("empty ping"); }
    uw_ws_parser_init(&p);
    { static const uint8_t first[]={0x01,3,'a','b','c'},ping[]={0x89,1,'!'},last[]={0x80,0};
      if(uw_ws_parser_feed(&p,first,sizeof(first),&c,payload,sizeof(payload),&en,&op)!=UW_WS_FEED_MORE) return fail("fragment before ping");
      if(uw_ws_parser_feed(&p,ping,sizeof(ping),&c,payload,sizeof(payload),&en,&op)!=UW_WS_FEED_EVENT||op!=UW_WS_OP_PING||en!=1||payload[p.event_offset]!='!') return fail("interleaved ping");
      if(uw_ws_parser_feed(&p,last,sizeof(last),&c,payload,sizeof(payload),&en,&op)!=UW_WS_FEED_EVENT||op!=UW_WS_OP_TEXT||en!=3||memcmp(payload,"abc",3)) return fail("empty continuation preserves data"); }
    uw_ws_parser_init(&p);
    { static const uint8_t too_big[]={0x81,127,0,0,0,0,0,1,0,0};
      if(uw_ws_parser_feed(&p,too_big,sizeof(too_big),&c,payload,sizeof(payload),&en,&op)!=UW_WS_FEED_ERROR) return fail("wire length narrowed before bounds check"); }
    puts("PASS: RFC6455 upgrade verification and incremental text-frame parser"); return 0;
}
