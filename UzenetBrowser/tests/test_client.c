/* Host tests for the real protocol state machine. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "protocol.h"
#include "display.h"
static unsigned mutations;
static const uint8_t device[6]={2,3,4,5,6,7};
void BrowserDisplayClear(void){++mutations;}
bool BrowserDisplayRowMode(uint8_t r,uint8_t m){if(r>=28||(m!=5&&m!=7))return false;++mutations;return true;}
bool BrowserDisplayText(uint8_t r,uint8_t c,uint8_t f,uint8_t n,const uint8_t*p){(void)p;if(r>=28||(unsigned)c+n>64||f>1)return false;++mutations;return true;}
bool BrowserDisplayImage(uint8_t y,uint8_t x,uint8_t n,const uint8_t*p){(void)p;if(y>=224||(unsigned)x+n>72)return false;++mutations;return true;}
bool BrowserDisplayPalette(const uint8_t p[8]){(void)p;++mutations;return true;}
static uint8_t feed(const uint8_t*p,unsigned n){uint8_t result=0;for(unsigned i=0;i<n;++i){uint8_t k=BrowserProtocolReceive(p[i]);if(k)result=k;}return result;}
static unsigned frame(uint8_t*p,uint8_t k,uint32_t s,const uint8_t*c,uint8_t n){
 p[0]=0xf0u|BROWSER_TUNNEL;p[1]=8+n;p[2]=BROWSER_VERSION;p[3]=k;p[4]=(uint8_t)browser_protocol.sequence;p[5]=(uint8_t)(browser_protocol.sequence>>8);
 for(unsigned i=0;i<4;i++){p[6+i]=(uint8_t)(s>>(8*i));}
 if(n)memcpy(p+10,c,n);
 return 10+n;
}
int main(void){
 uint8_t p[260],saved[24],bad[]={BROWSER_TEXT,0,0,0,2,'A',0};unsigned n,before;
 const uint8_t busy=3;
 static const char denied[]="S\x01PERMISSION DENIED";
 /* HELLO can receive an ERROR before there is an assigned session. */
 BrowserProtocolInit(device);assert(BrowserProtocolRequest(BROWSER_HELLO,0,0));
 n=frame(p,BROWSER_ERROR,0,&busy,1);p[4]++;assert(!feed(p,n)&&browser_protocol.waiting&&!browser_protocol.error);p[4]--;
 p[6]=1;assert(!feed(p,n)&&browser_protocol.waiting&&!browser_protocol.error);p[6]=0;
 n=frame(p,BROWSER_ERROR,0,NULL,0);assert(!feed(p,n)&&browser_protocol.waiting);
 n=frame(p,BROWSER_ERROR,0,&busy,1);assert(feed(p,n)==BROWSER_ERROR);
 assert(!browser_protocol.waiting&&!browser_protocol.session&&browser_protocol.error==3&&!mutations);
 assert(!feed(p,n)&&browser_protocol.error==3); /* unsolicited duplicate */
 /* A resumed HELLO may echo exactly its requested token, or zero. */
 browser_protocol.session=0x12345678;assert(BrowserProtocolRequest(BROWSER_HELLO,0,0));
 n=frame(p,BROWSER_ERROR,0x12345679,&busy,1);assert(!feed(p,n)&&browser_protocol.waiting);
 n=frame(p,BROWSER_ERROR,0x12345678,&busy,1);assert(feed(p,n)==BROWSER_ERROR&&!browser_protocol.waiting);
 assert(BrowserProtocolRequest(BROWSER_HELLO,0,0));n=frame(p,BROWSER_ERROR,0,&busy,1);
 assert(feed(p,n)==BROWSER_ERROR&&!browser_protocol.waiting);
 /* Room denial is recognized only on this tunnel, exact and complete, and
  * while waiting. No textual substring or malformed legacy reply qualifies. */
 assert(BrowserProtocolRequest(BROWSER_HELLO,0,0));
 p[0]=0xf9;p[1]=sizeof denied-1u;memcpy(p+2,denied,sizeof denied-1u);n=sizeof denied+1u;
 assert(!feed(p,n)&&browser_protocol.waiting);p[0]=0xfb;
 p[2]='X';assert(!feed(p,n)&&browser_protocol.waiting);p[2]='S';
 p[3]=0;assert(!feed(p,n)&&browser_protocol.waiting);p[3]=1;
 p[1]=sizeof denied;memcpy(p+2,denied,sizeof denied);
 assert(!feed(p,sizeof denied+2u)&&browser_protocol.waiting);p[1]=sizeof denied-1u;
 assert(!feed(p,n-1u)&&browser_protocol.waiting&&browser_protocol.error==3);
 assert(feed(p+n-1u,1)==BROWSER_DENIED&&!browser_protocol.waiting&&!browser_protocol.error&&!mutations);
 assert(!feed(p,n)); /* same exact message without an outstanding request */
 BrowserProtocolInit(device);assert(!BrowserProtocolRequest(BROWSER_POLL,0,0));assert(!BrowserProtocolRequest(0x42,0,0));
 assert(BrowserProtocolRequest(BROWSER_HELLO,0,0));assert(browser_protocol.request_len==16);assert(!memcmp(browser_protocol.request+10,device,6));
 assert(browser_protocol.request[0]==0xfb);
 n=frame(p,BROWSER_SESSION,0x12345678,device,6);
 {uint8_t foreign[84];foreign[1]=(uint8_t)n;memcpy(foreign+2,p,n);
  for(unsigned tunnel=0;tunnel<16;tunnel++){if(tunnel==BROWSER_TUNNEL)continue;
   foreign[0]=(uint8_t)(0xf0u|tunnel);assert(!feed(foreign,n+2));
   assert(browser_protocol.waiting&&!browser_protocol.session&&!mutations);
  }}
 assert(feed(p,n)==BROWSER_SESSION);assert(browser_protocol.session==0x12345678&&!browser_protocol.waiting);
 assert(!BrowserProtocolRequest(BROWSER_POLL,BROWSER_CLICK+1,0));assert(BrowserProtocolRequest(BROWSER_POLL,BROWSER_PAGE_DOWN,0xabcd));
 assert(browser_protocol.request_len==13&&browser_protocol.request[10]==BROWSER_PAGE_DOWN&&browser_protocol.request[11]==0xcd&&browser_protocol.request[12]==0xab);
 memcpy(saved,browser_protocol.request,24);assert(!BrowserProtocolRequest(BROWSER_POLL,0,0));browser_protocol.tx_pos=3;BrowserProtocolRetry();assert(browser_protocol.tx_pos==3);
 browser_protocol.tx_pos=browser_protocol.request_len;BrowserProtocolRetry();assert(!browser_protocol.tx_pos&&!memcmp(saved,browser_protocol.request,24));
 n=frame(p,BROWSER_IDLE,1,NULL,0);assert(!feed(p,n)&&browser_protocol.waiting);
 n=frame(p,BROWSER_IDLE,browser_protocol.session,NULL,0);p[4]--;assert(!feed(p,n));p[4]++;p[2]++;assert(!feed(p,n));p[2]--;assert(feed(p,n)==BROWSER_IDLE&&!browser_protocol.waiting);assert(!feed(p,n));
 assert(BrowserProtocolRequest(BROWSER_POLL,0,0));n=frame(p,BROWSER_COMMAND,browser_protocol.session,(uint8_t[]){BROWSER_ROW_MODE,8,5},3);before=mutations;
 assert(!feed(p,n-1)&&mutations==before&&browser_protocol.waiting);assert(feed(p+n-1,1)==BROWSER_COMMAND&&mutations==before+1&&browser_protocol.applied==1);assert(!feed(p,n)&&mutations==before+1);
 assert(BrowserProtocolRequest(BROWSER_POLL,0,0));n=frame(p,BROWSER_COMMAND,browser_protocol.session,bad,sizeof bad);before=mutations;assert(!feed(p,n)&&mutations==before&&browser_protocol.rejected==1&&browser_protocol.waiting);
 const uint8_t invalids[][9]={{0},{BROWSER_CLEAR,0},{BROWSER_ROW_MODE,28,7},{BROWSER_ROW_MODE,0,6},{BROWSER_TEXT,0,63,0,2,'A','B'},{BROWSER_TEXT,0,0,2,1,'A'},{BROWSER_IMAGE,224,0,1,1},{BROWSER_IMAGE,0,72,1,1},{BROWSER_PALETTE,0}};
 const uint8_t lengths[]={1,2,3,3,7,6,5,5,2};for(unsigned i=0;i<sizeof lengths;i++)assert(!BrowserApplyCommand(invalids[i],lengths[i]));assert(mutations==before);
 memset(p,0,sizeof p);p[0]=0xf0u|BROWSER_TUNNEL;p[1]=255;assert(!feed(p,257)&&browser_protocol.waiting&&mutations==before);
 n=frame(p,BROWSER_COMMAND,browser_protocol.session,(uint8_t[]){BROWSER_CLEAR},1);assert(feed(p,n)==BROWSER_COMMAND&&mutations==before+1&&browser_protocol.applied==2);
 BrowserProtocolInit(device);assert(!browser_protocol.session&&!browser_protocol.applied&&!browser_protocol.rejected);
 puts("PASS: handshake, retry, split framing, stale/session/duplicate rejection and atomic commands");return 0;
}
