#include "protocol.h"
#include "uart.h"
#include "desktop.h"
#include "stream.h"
#if UOS_GUI
#include "radio.h"
#endif
UosRemoteProtocol uos_remote;
static uint8_t parse_tunnel;
static uint32_t get32(const uint8_t *p){
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
void UosRemoteResetParser(void){
    uos_remote.parse_state=uos_remote.parse_len=uos_remote.parse_pos=0;
}
uint8_t UosRemoteRequest(uint8_t kind,uint8_t key,uint8_t banks){
    uint8_t *p=uos_remote.request,i;
    if(uos_remote.waiting) return 0;
    ++uos_remote.sequence;
    p[0]=(uint8_t)(0xf0u|UOS_REMOTE_TUNNEL);
    p[1]=(uint8_t)((kind==UOS_REQ_HELLO || kind==UOS_REQ_GUI_HELLO || kind==UOS_REQ_STREAM_HELLO || kind==UOS_REQ_GEOS128_HELLO || kind==UOS_REQ_NATIVE_HELLO || kind==UOS_REQ_LYNX_HELLO)?17u:
        (kind==UOS_REQ_GUI_POLL?16u:(kind==UOS_REQ_STREAM_POLL?20u:(kind==UOS_REQ_WINDOW_POLL?22u:9u))));
    p[2]=UOS_REMOTE_VERSION;p[3]=kind;
    p[4]=(uint8_t)uos_remote.sequence;p[5]=(uint8_t)(uos_remote.sequence>>8);
    for(i=0;i<4;i++) p[6+i]=(uint8_t)(uos_remote.session>>(8u*i));
    p[10]=key;
    if(kind==UOS_REQ_HELLO || kind==UOS_REQ_GUI_HELLO || kind==UOS_REQ_STREAM_HELLO || kind==UOS_REQ_GEOS128_HELLO || kind==UOS_REQ_NATIVE_HELLO || kind==UOS_REQ_LYNX_HELLO){
        p[10]=kind!=UOS_REQ_HELLO?31:UOS_REMOTE_COLS;
        p[11]=kind!=UOS_REQ_HELLO?20:UOS_REMOTE_ROWS;p[12]=banks;
        for(i=0;i<6;i++)p[13+i]=uos_remote.device[i];
    }
#if UOS_GUI
    if(kind==UOS_REQ_GUI_POLL)UosDesktopPoll(p+10);
    if(kind==UOS_REQ_STREAM_POLL || kind==UOS_REQ_WINDOW_POLL){UosDesktopStreamPoll(p+10);UosStreamPoll(p+18);}
    if(kind==UOS_REQ_WINDOW_POLL)UosDesktopWindowPoll(p+22);
#endif
    uos_remote.request_len=(uint8_t)(p[1]+2u);
    uos_remote.tx_pos=0;uos_remote.waiting=1;return 1;
}
void UosRemoteRetry(void){
    if(uos_remote.waiting && uos_remote.tx_pos==uos_remote.request_len) uos_remote.tx_pos=0;
}
void UosRemoteTransmit(void){
    while(uos_remote.tx_pos<uos_remote.request_len){
        if(!UosUartWrite(uos_remote.request[uos_remote.tx_pos])) return;
        ++uos_remote.tx_pos;
    }
}
uint8_t UosRemoteReceive(uint8_t v){
    if(!uos_remote.parse_state){
        if(v==(0xf0u|UOS_REMOTE_TUNNEL)
#if UOS_GUI
           || v==0xf1
#endif
        ){uos_remote.parse_state=1;parse_tunnel=v;}
        return 0;
    }
    if(uos_remote.parse_state==1){
        uos_remote.parse_len=v;uos_remote.parse_pos=0;
        if(!v){UosRemoteResetParser();return 0;}
        uos_remote.parse_state=2;return 0;
    }
    if(uos_remote.parse_pos<UOS_REMOTE_MAX_PACKET)
        uos_remote.reply[uos_remote.parse_pos]=v;
    if(++uos_remote.parse_pos!=uos_remote.parse_len) return 0;
    uos_remote.parse_state=0;
#if UOS_GUI
    if(parse_tunnel==0xf1){if(uos_remote.parse_len<=80)UosRadioReceive(uos_remote.reply,uos_remote.parse_len);return 0;}
#endif
    return UosRemoteReply();
}
uint8_t UosRemoteReply(void){
    uint8_t *p=uos_remote.reply,n=uos_remote.parse_len,kind;
    uint32_t session;
    if(n<8 || n>UOS_REMOTE_MAX_PACKET || p[0]!=UOS_REMOTE_VERSION)return 0;
    session=get32(p+4);kind=p[1];
#if UOS_GUI
    if(kind==UOS_REPLY_STREAM && session==uos_remote.session && session)
        return kind; /* Independent stream sequence; RPC remains outstanding. */
#endif
    if(!uos_remote.waiting ||
       p[2]!=(uint8_t)uos_remote.sequence || p[3]!=(uint8_t)(uos_remote.sequence>>8)) return 0;
    if(kind==UOS_REPLY_ERROR && n==9 && session==uos_remote.session){uos_remote.waiting=0;return kind;}
    if(uos_remote.request[3]==UOS_REQ_HELLO || uos_remote.request[3]==UOS_REQ_GUI_HELLO || uos_remote.request[3]==UOS_REQ_STREAM_HELLO || uos_remote.request[3]==UOS_REQ_GEOS128_HELLO || uos_remote.request[3]==UOS_REQ_NATIVE_HELLO || uos_remote.request[3]==UOS_REQ_LYNX_HELLO){
        uint8_t i;
        if(kind!=UOS_REPLY_SESSION || n!=14 || !session) return 0;
        for(i=0;i<6;i++)if(p[8+i]!=uos_remote.device[i])return 0;
        uos_remote.session=session;
    }else{
        if(session!=uos_remote.session) return 0;
        if(kind==UOS_REPLY_TILES && uos_remote.request[3]==UOS_REQ_GUI_POLL){
            uint8_t pos=9,count,i;uint16_t tile;
            if(n<12 || !(count=p[8]))return 0;
            for(i=0;i<count;i++){
                if((uint16_t)pos+3u>n)return 0;
                tile=(uint16_t)p[pos]|((uint16_t)(p[pos+1]&0x7fu)<<8);
                if(tile>=620)return 0;
                if(p[pos+1]&0x80u){if(p[pos+2]>3)return 0;pos+=3;}
                else {if((uint16_t)pos+18u>n)return 0;pos+=18;}
            }
            if(pos!=n)return 0;
        }else if(kind==UOS_REPLY_ROW || kind==UOS_REPLY_HISTORY){
            uint8_t i;
            if(n!=69 || p[8]>=UOS_REMOTE_ROWS) return 0;
            for(i=9;i<69;i++) if(p[i]<32 || p[i]>126) return 0;
        }else if(uos_remote.request[3]==UOS_REQ_WINDOW_POLL){
            if(kind!=UOS_REPLY_IDLE || n!=10 || p[8]!=uos_remote.request[22] || p[9]!=uos_remote.request[23])return 0;
        }else if(kind!=UOS_REPLY_IDLE || n!=8) return 0;
    }
    uos_remote.waiting=0;return kind;
}

