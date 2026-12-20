/* GPL-3.0-or-later. Bounded stop-and-wait browser display protocol. */
#include "protocol.h"
#include "display.h"
#include <string.h>

BrowserProtocol browser_protocol;
__attribute__((weak)) void BrowserCommandApplied(const uint8_t *p,uint8_t n) {
    (void)p;(void)n;
}
static uint32_t read32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) |
           ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
void BrowserProtocolInit(const uint8_t device[6]) {
    memset(&browser_protocol,0,sizeof browser_protocol);
    memcpy(browser_protocol.device,device,6);
}
bool BrowserProtocolRequest(uint8_t kind,uint8_t event,uint16_t argument) {
    BrowserProtocol *s=&browser_protocol;
    uint8_t *p=s->request,i;
    if(s->waiting || (kind!=BROWSER_HELLO && kind!=BROWSER_POLL))return false;
    if(kind==BROWSER_POLL && (!s->session || event>BROWSER_CLICK))return false;
    ++s->sequence;
    p[0]=0xf0u|BROWSER_TUNNEL;
    p[1]=kind==BROWSER_HELLO?14:11;
    p[2]=BROWSER_VERSION;p[3]=kind;
    p[4]=(uint8_t)s->sequence;p[5]=(uint8_t)(s->sequence>>8);
    for(i=0;i<4;i++)p[6+i]=(uint8_t)(s->session>>(8u*i));
    if(kind==BROWSER_HELLO)memcpy(p+10,s->device,6);
    else { p[10]=event;p[11]=(uint8_t)argument;p[12]=(uint8_t)(argument>>8); }
    s->request_len=p[1]+2;s->tx_pos=0;s->waiting=1;
    return true;
}
void BrowserProtocolRetry(void) {
    if(browser_protocol.waiting && browser_protocol.tx_pos==browser_protocol.request_len)
        browser_protocol.tx_pos=0;
}
bool BrowserApplyCommand(const uint8_t *p,uint8_t n) {
    uint8_t i;
    if(!n)return false;
    switch(p[0]) {
    case BROWSER_CLEAR:
        if(n!=1)return false;
        BrowserDisplayClear();return true;
    case BROWSER_ROW_MODE:
        return n==3 && BrowserDisplayRowMode(p[1],p[2]);
    case BROWSER_TEXT:
        if(n<6 || !p[4] || p[4]>64 || n!=(uint8_t)(5u+p[4]))return false;
        /* Validate the complete command before touching the display. */
        for(i=5;i<n;i++)if(p[i]<32 || p[i]>126)return false;
        return BrowserDisplayText(p[1],p[2],p[3],p[4],p+5);
    case BROWSER_IMAGE:
        return n>=5 && p[3] && p[3]<=64 && n==(uint8_t)(4u+p[3]) &&
            BrowserDisplayImage(p[1],p[2],p[3],p+4);
    case BROWSER_PALETTE:
        return n==9 && BrowserDisplayPalette(p+1);
    default:return false;
    }
}
static uint8_t reply(void) {
    BrowserProtocol *s=&browser_protocol;
    const uint8_t *p=s->reply;
    static const char denied[]="S\x01PERMISSION DENIED";
    uint8_t n=s->parse_len,kind=p[1];
    uint32_t session;
    /* Room predates this application protocol. Accept its denial only as one
     * complete exact browser-channel payload while a request is outstanding. */
    if(s->waiting && n==sizeof denied-1u && !memcmp(p,denied,sizeof denied-1u)) {
        s->error=0;s->waiting=0;return BROWSER_DENIED;
    }
    if(n<8 || n>BROWSER_MAX_REPLY || p[0]!=BROWSER_VERSION || !s->waiting ||
       p[2]!=(uint8_t)s->sequence || p[3]!=(uint8_t)(s->sequence>>8))return 0;
    session=read32(p+4);
    if(s->request[3]==BROWSER_HELLO) {
        if(kind==BROWSER_ERROR) {
            /* HELLO may fail before a session exists (for example capacity).
             * Accept zero or the token actually supplied by this HELLO. */
            if(n!=9 || (session && session!=read32(s->request+6)))return 0;
            s->error=p[8];
        }else {
            if(kind!=BROWSER_SESSION || n!=14 || !session || memcmp(p+8,s->device,6))return 0;
            s->session=session;
        }
    }else {
        if(!session || session!=s->session)return 0;
        if(kind==BROWSER_COMMAND) {
            if(!BrowserApplyCommand(p+8,n-8)){++s->rejected;return 0;}
            BrowserCommandApplied(p+8,n-8);
            ++s->applied;
        }else if(kind==BROWSER_ERROR) {
            if(n!=9)return 0;
            s->error=p[8];
        }else if(kind!=BROWSER_IDLE || n!=8)return 0;
    }
    s->waiting=0;
    return kind;
}
uint8_t BrowserProtocolReceive(uint8_t v) {
    BrowserProtocol *s=&browser_protocol;
    if(!s->parse_state) {
        if((v&0xf0u)==0xf0u)
            s->parse_state=v==(0xf0u|BROWSER_TUNNEL)?1:3;
        return 0;
    }
    if(s->parse_state==1 || s->parse_state==3) {
        uint8_t next=s->parse_state==1?2:4;
        s->parse_len=v;s->parse_pos=0;s->parse_state=v?next:0;return 0;
    }
    /* Other authenticated services share the link. Skip their entire frame,
     * including payload bytes that look like a browser frame prefix. */
    if(s->parse_state==2 && s->parse_pos<BROWSER_MAX_REPLY)s->reply[s->parse_pos]=v;
    if(++s->parse_pos!=s->parse_len)return 0;
    if(s->parse_state==4){s->parse_state=0;return 0;}
    s->parse_state=0;
    return reply();
}
