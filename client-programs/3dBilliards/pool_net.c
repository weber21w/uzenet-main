#include "pool_net.h"
#if POOL_UZENET
#include <string.h>
#include "network/vendor/un_minimal.h"
#ifndef POOL_COPROC_3D
#include "pool_net_compat.h"
#endif

#define CF_RX_PEND   0x01u
#define CF_RX_NEXT   0x02u
#define CF_TX_PEND   0x04u
#define CF_TX_WRITE  0x08u
#define CF_RX_READY  0x10u
#define CF_RX_SEAT1  0x20u
#define CF_NO_STATUS 0x40u

char gChatTx[POOL_CHAT_MAX+1], gChatRx[POOL_CHAT_MAX+1];

static UnMinimal link;
static uint8_t body[25];
static struct {
    uint8_t phase, seat, error, op, reusable, cancelled;
    uint8_t uart_on, entry_tries, baud_step, net_race, start_retry;
    uint8_t chat_flags, chat_tx_len, chat_rx_len;
    uint16_t activity, poll_at, saved_ubrr, now;
    char *status_buf;
} pn;

static uint8_t Idle(void){return !(link.pending || link.length);}
static void UartCfg(uint16_t ubrr, uint8_t on){PoolNet_UartConfig(ubrr,on);pn.uart_on=on;}
static void FinishFail(void){
    pn.phase=PN_FAILED;
#ifdef POOL_COPROC_3D
    /* Keep active 1.79 Mbaud PA7/coproc link alive so 3D UI & Y RETRY stay instant. */
    um_abort(&link);
    pn.reusable=(pn.saved_ubrr!=0);
#else
    pn.reusable=0;pn.saved_ubrr=0;
    um_abort(&link);UartCfg(POOL_UBRR_9600,0);PoolNet_Reset();
#endif
}
static void Fail(uint8_t reason){
    pn.error=reason;pn.reusable=0;
    if(link.phase==UM_READY && !(pn.chat_flags&CF_NO_STATUS) &&
       pn.status_buf && !PoolNet_IoError() && pn.phase!=PN_FAIL_STATUS){
        link.pending=0;pn.phase=PN_FAIL_STATUS;pn.poll_at=pn.now;return;
    }
    FinishFail();
}
static uint8_t Req(uint8_t cmd, uint8_t sz){
    body[2]=cmd;
    if(!um_request(&link,body,sz))return 0;
    pn.op=cmd;link.since=pn.now;return 1;
}
static uint8_t ReqStatus(void){
    body[3]=18;body[4]=1;body[5]=UM_TXT_WAIT_OPPONENT|UM_TXT_PREFER_NAME;body[6]=0;
    return Req(UM_STATUS_TEXT,4);
}
static uint8_t AppendUpper(char *dst, uint8_t pos, const uint8_t *src, uint8_t n, uint8_t cap){
    for(uint8_t i=0;i<n && pos<cap;i++){
        uint8_t ch=src[i];
        if(ch>='a' && ch<='z')ch-=32;
        else if(ch<32 || ch>126)ch=' ';
        dst[pos++]=(char)ch;
    }
    dst[pos]=0;return pos;
}
static void TrimEnd(char *dst, uint8_t n){while(n && dst[n-1]==' ')n--;dst[n]=0;}
static uint8_t SendStart(void){
    memset(body,0,sizeof body);
#ifdef POOL_COPROC_3D
    memcpy(body+3,"3DBILLRD",8);
    uint32_t compat=0x3DB11106UL ^ ((uint32_t)pn.net_race*0x9e3779b9UL);
#else
    memcpy(body+3,"UZE8BALL",8);
    uint32_t compat=POOL_NET_COMPAT ^ ((uint32_t)pn.net_race*0x9e3779b9UL);
#endif
    memcpy(body+11,&compat,4);
    body[19]=1;body[20]=2;body[21]=0x44;
    return Req(UM_START,21);
}
static void BeginCold(uint16_t now){
    UartCfg(POOL_UBRR_9600,0);um_start(&link,now,13,2);pn.phase=PN_ENTER;
}

void PoolNet_Init(void){
    char *sb=pn.status_buf;memset(&pn,0,sizeof pn);pn.status_buf=sb;
    UartCfg(POOL_UBRR_9600,0);um_abort(&link);
}
void PoolNet_AttachActivePa7(uint16_t ubrr){
    pn.reusable=(ubrr!=0);
    pn.saved_ubrr=ubrr;
}
void PoolNet_SetStatusBuf(char *buf){pn.status_buf=buf;}
void PoolNet_Start(uint16_t now, uint8_t race){
    uint8_t reuse=(uint8_t)(pn.reusable && pn.saved_ubrr);
    uint16_t ubrr=pn.saved_ubrr;char *sb=pn.status_buf;
    memset(&pn,0,sizeof pn);
    pn.status_buf=sb;pn.net_race=race;pn.seat=255;
    pn.activity=pn.poll_at=pn.now=now;
    if(sb)sb[0]=0;
    if(reuse){
        pn.saved_ubrr=ubrr;UartCfg(ubrr,1);
        um_start(&link,now,13,2);link.phase=UM_READY;pn.phase=PN_START;
    }else BeginCold(now);
}
void PoolNet_Close(uint16_t now){
    pn.chat_flags=pn.chat_tx_len=pn.chat_rx_len=0;
    if(pn.phase==PN_OFF || pn.phase==PN_CLOSING)return;
    if(link.phase!=UM_READY || pn.phase==PN_FAILED || pn.phase==PN_FAIL_STATUS || !pn.saved_ubrr){
        um_abort(&link);UartCfg(POOL_UBRR_9600,0);
        if(pn.phase!=PN_FAILED)PoolNet_Reset();
        pn.phase=PN_OFF;pn.reusable=0;pn.saved_ubrr=0;return;
    }
    pn.phase=PN_CLOSING;pn.poll_at=now;pn.cancelled=0;link.pending=0;
}
uint8_t PoolNet_Phase(void){return pn.phase;}
uint8_t PoolNet_Seat(void){return pn.seat;}
uint8_t PoolNet_Error(void){return pn.error;}
uint8_t PoolNet_ChatSend(uint8_t len){
    if(!len || len>POOL_CHAT_MAX || (pn.chat_flags&(CF_TX_PEND|CF_TX_WRITE)))return 0;
    pn.chat_tx_len=len;pn.chat_flags|=CF_TX_PEND;return 1;
}
uint8_t PoolNet_ChatBusy(void){return (pn.chat_flags&(CF_TX_PEND|CF_TX_WRITE))!=0;}
uint8_t PoolNet_ChatTake(uint8_t *sender_out){
    if(!(pn.chat_flags&CF_RX_READY))return 0;
    pn.chat_flags&=(uint8_t)~CF_RX_READY;
    if(sender_out)*sender_out=(pn.chat_flags&CF_RX_SEAT1)?1:0;
    return 1;
}

static void Accept(uint8_t n){
    const uint8_t *p=link.rx.data;
    uint8_t ph=pn.phase, p0=p[0];
    if(ph==PN_CLOSING){
        if(n==2 && p0==UN_CANCEL_REPLY && p[1]){pn.cancelled=1;pn.reusable=p[1]==1;}
        return;
    }
    if(ph==PN_BAUD){
        if(n==6 && p0==UN_SET_BAUD_REPLY){
            pn.saved_ubrr=pn.baud_step?POOL_UBRR_115200:POOL_UBRR_149148;
            um_flow(&link,0);pn.poll_at=pn.activity=pn.now;pn.phase=PN_BAUD_WAIT;
        }else if(n==3 && p0==UN_ERROR && p[1]==UN_SET_BAUD){
            if(!pn.baud_step){pn.baud_step=1;link.pending=link.length=0;pn.poll_at=pn.now;}
            else Fail(10);
        }
        return;
    }
    if(n==11 && p0==0x80)return;
    if(n<3 || p0!=UM_REPLY){if(ph==PN_FAIL_STATUS)FinishFail();else Fail(1);return;}
    uint8_t raw=p[2], status=raw & (uint8_t)~UM_OOB, op=pn.op;
    if(raw&UM_OOB)pn.chat_flags|=CF_RX_PEND;
    if(op==UM_STATUS_TEXT){
        if((status&UM_OK) && n>7 && pn.status_buf){
            TrimEnd(pn.status_buf,AppendUpper(pn.status_buf,0,p+7,(uint8_t)(n-7),20));
        }else if(status==UM_ERROR)pn.chat_flags|=CF_NO_STATUS;
        if(ph==PN_FAIL_STATUS)FinishFail();else pn.poll_at=pn.now;
        return;
    }
    if(status==UM_ERROR){
        uint8_t code=n==4?p[3]:1;
        if((op==UM_START || op==UM_POLL) && code==3 && (uint16_t)(pn.now-pn.activity)<15000){
            pn.start_retry=1;pn.phase=PN_START;pn.poll_at=pn.now;return;
        }
        if(op>=UM_CHAT_BEGIN && op<=UM_CHAT_NEXT){
            pn.chat_flags&=(uint8_t)~(CF_TX_PEND|CF_TX_WRITE|CF_RX_PEND|CF_RX_NEXT);
            pn.phase=PN_READY;return;
        }
        Fail(code);return;
    }
    if(status!=0 && status!=UM_OK){Fail(2);return;}
    if(!status){
        if(n!=3){Fail(3);return;}
        if(op==UM_START || op==UM_POLL){pn.phase=PN_MATCH;pn.start_retry=0;}
        else if(op==UM_BARRIER)pn.phase=PN_BARRIER;
        else if(op!=UM_CHECK){
            if(op==UM_CHAT_READ || op==UM_CHAT_NEXT)pn.chat_flags&=(uint8_t)~(CF_RX_PEND|CF_RX_NEXT);
            pn.phase=PN_READY;
        }
        pn.poll_at=pn.now;return;
    }
    pn.activity=pn.now;
    uint8_t next=PN_READY;
    if(op==UM_START || op==UM_POLL){
        if(n!=10 || (p[3]!=1 && p[3]!=2) || p[4]!=3 || p[5]!=4){Fail(5);return;}
        pn.seat=p[3]-1;pn.poll_at=(uint16_t)(pn.now-100u);
    }else if(op==UM_EXCHANGE){
        if(n!=11){Fail(6);return;}
        next=PN_RUN;
    }else if(op==UM_CHECK || op==UM_BARRIER){
        if(n!=3){Fail(op==UM_CHECK?7:14);return;}
    }else if(op==UM_DISPLAY_NAME){
        if(n<5 || p[3]!=body[3] || p[4]>20 || n!=5+p[4]){Fail(13);return;}
        for(uint8_t i=5;i<n;i++)if(p[i]<32 || p[i]>126){Fail(13);return;}
        next=PN_NAME;
    }else if(op==UM_CHAT_BEGIN || op==UM_CHAT_WRITE){
        pn.chat_flags&=(uint8_t)~(op==UM_CHAT_BEGIN?CF_TX_PEND:CF_TX_WRITE);
        if(op==UM_CHAT_BEGIN)pn.chat_flags|=CF_TX_WRITE;
    }else if(op==UM_CHAT_READ || op==UM_CHAT_NEXT){
        if(n==3){
            pn.chat_flags&=(uint8_t)~CF_RX_NEXT;
            if(!(raw&UM_OOB))pn.chat_flags&=(uint8_t)~CF_RX_PEND;
        }else if(n>8){
            uint8_t chunk=(uint8_t)(n-8);
            if(!p[7]){
                pn.chat_rx_len=0;
                if(p[3]&2)pn.chat_flags|=CF_RX_SEAT1;else pn.chat_flags&=(uint8_t)~CF_RX_SEAT1;
            }
            pn.chat_rx_len=AppendUpper(gChatRx,pn.chat_rx_len,p+8,chunk,POOL_CHAT_MAX);
            pn.chat_flags|=CF_RX_NEXT;
            if((uint16_t)p[7]+chunk>=p[6]){
                TrimEnd(gChatRx,pn.chat_rx_len);
                if(gChatRx[0])pn.chat_flags|=CF_RX_READY;
            }
        }else pn.chat_flags&=(uint8_t)~(CF_RX_PEND|CF_RX_NEXT);
    }else{Fail(8);return;}
    pn.phase=next;
}

void PoolNet_Pump(uint16_t now){
    pn.now=now;
    uint8_t ph=pn.phase;
    if(ph==PN_OFF || ph==PN_FAILED)return;
    if(PoolNet_IoError()){
        if(ph==PN_ENTER && ++pn.entry_tries<5){PoolNet_Reset();BeginCold(now);return;}
        Fail(9);return;
    }
    uint16_t elapsed=(uint16_t)(now-pn.poll_at);
    if(ph==PN_BAUD_WAIT){
        um_flow(&link,0);
        if(elapsed>=34){UartCfg(pn.saved_ubrr,1);pn.phase=PN_START;pn.poll_at=pn.activity=now;}
        return;
    }
    um_poll(&link,now,32);
    if(ph==PN_ENTER && !pn.uart_on && link.phase>=UM_LOW_ACK && link.phase<=UM_READY)
        UartCfg((pn.entry_tries&1)?POOL_UBRR_115200:POOL_UBRR_9600,1);
    if(ph!=PN_RUN && ph!=PN_NAME){
        for(uint8_t b=32;b--;){
            int16_t c=PoolNet_Read();if(c<0)break;
            uint8_t n=um_byte(&link,(uint8_t)c);
            if(n)Accept(n);
            ph=pn.phase;
            if(ph==PN_RUN || ph==PN_NAME || ph==PN_FAILED || ph==PN_BAUD_WAIT)break;
        }
    }
    ph=pn.phase;
    if(ph==PN_FAILED || ph==PN_BAUD_WAIT)return;
    if(link.phase==UM_FAULT){
        if(ph==PN_ENTER && ++pn.entry_tries<5){BeginCold(now);return;}
        if(ph==PN_FAIL_STATUS)FinishFail();else Fail(10);
        return;
    }
    um_flow(&link,(ph==PN_RUN || ph==PN_NAME)?0:PoolNet_Free());
    elapsed=(uint16_t)(now-pn.poll_at);
    if(ph==PN_CLOSING){
        if((pn.cancelled && !link.length) || elapsed>=2000){
            if(pn.reusable && pn.saved_ubrr){um_flow(&link,0);UartCfg(pn.saved_ubrr,0);}
            else{um_abort(&link);UartCfg(POOL_UBRR_9600,0);PoolNet_Reset();pn.saved_ubrr=pn.reusable=0;}
            pn.phase=PN_OFF;return;
        }
    }
    if(ph==PN_FAIL_STATUS && elapsed>=600){FinishFail();return;}
    if(ph==PN_BAUD && link.pending){
        if(!pn.baud_step && elapsed>=750){pn.baud_step=1;link.pending=link.length=0;pn.poll_at=now;}
        else if(elapsed>=2000){Fail(10);return;}
    }
    if(ph!=PN_MATCH && ph!=PN_FAIL_STATUS && ph!=PN_CLOSING && (uint16_t)(now-pn.activity)>=15000){Fail(11);return;}
    if(link.pending){
        if((uint16_t)(now-link.since)>=250 && um_retry(&link))link.since=now;
        return;
    }
    if(!Idle() || link.phase!=UM_READY)return;
    if(ph==PN_CLOSING){if(!pn.cancelled && um_cancel(&link,body))link.since=now;}
    else if(ph==PN_FAIL_STATUS){if(!ReqStatus())FinishFail();}
    else if(ph==PN_ENTER || ph==PN_BAUD){
        if(ph==PN_ENTER){pn.phase=PN_BAUD;pn.baud_step=0;pn.activity=now;}
        if(um_set_baud_cap(&link,body,pn.baud_step?115200UL:149148UL,pn.baud_step?0:12))
            link.since=pn.poll_at=now;
    }else if(ph==PN_START){
        if(pn.start_retry==1 && !(pn.chat_flags&CF_NO_STATUS) && pn.status_buf){
            if(ReqStatus())pn.start_retry=2;
        }else if(!pn.start_retry || elapsed>=350){
            pn.start_retry=0;
            if(SendStart()){pn.phase=PN_MATCH;pn.poll_at=now;}
        }
    }else if(ph==PN_MATCH && elapsed>=100){
        if(pn.op==UM_POLL && !(pn.chat_flags&CF_NO_STATUS) && pn.status_buf && !pn.status_buf[0])
            ReqStatus();
        else Req(UM_POLL,0);
        pn.poll_at=now;
    }else if((ph==PN_BARRIER || ph==PN_CHECK) && elapsed>=17){
        Req(ph==PN_BARRIER?UM_BARRIER:UM_CHECK,ph==PN_BARRIER?1:4);
        if(ph==PN_BARRIER)pn.poll_at=now;
    }
    um_poll(&link,now,32);
}

uint8_t PoolNet_ChatPump(uint16_t now){
    pn.now=now;
    if(pn.phase!=PN_READY || !Idle() || pn.seat>1)return 0;
    uint8_t cf=pn.chat_flags, cmd=0, sz=0;
    if(cf&CF_RX_NEXT)cmd=UM_CHAT_NEXT;
    else if(cf&CF_TX_WRITE){cmd=UM_CHAT_WRITE;sz=pn.chat_tx_len;memcpy(body+3,gChatTx,sz);}
    else if(cf&CF_TX_PEND){cmd=UM_CHAT_BEGIN;sz=3;body[3]=(uint8_t)(1u<<(pn.seat^1u));body[4]=0;body[5]=pn.chat_tx_len;}
    else if(cf&CF_RX_PEND)cmd=UM_CHAT_READ;
    else return 0;
    if(Req(cmd,sz)){pn.phase=PN_WAIT;um_poll(&link,now,32);return 1;}
    return 0;
}

uint8_t PoolNet_Input(uint16_t now, uint32_t local, uint32_t pads[2]){
    pn.now=now;
    if(pn.phase==PN_RUN && Idle()){memcpy(pads,link.rx.data+3,8);pn.phase=PN_READY;return 1;}
    if(pn.phase==PN_READY && Idle()){
        memcpy(body+3,&local,4);
        if(Req(UM_EXCHANGE,4)){pn.phase=PN_WAIT;um_poll(&link,now,32);}
    }
    return 0;
}
uint8_t PoolNet_Name(uint16_t now, uint8_t player, char name[21]){
    pn.now=now;
    if(pn.phase==PN_NAME && Idle()){
        AppendUpper(name,0,link.rx.data+5,link.rx.data[4],20);pn.phase=PN_READY;return 1;
    }
    if(pn.phase==PN_READY && Idle() && (uint16_t)(now-pn.poll_at)>=100){
        body[3]=player;body[4]=20;
        if(Req(UM_DISPLAY_NAME,2))pn.phase=PN_WAIT;
    }
    return 0;
}
uint8_t PoolNet_Begin(uint16_t now){
    pn.now=now;
    if(pn.phase==PN_READY && Idle()){
        if(pn.op==UM_BARRIER)return 1;
        body[3]=0x38;
        if(Req(UM_BARRIER,1)){pn.phase=PN_BARRIER;pn.poll_at=now;}
    }
    return 0;
}
void PoolNet_Check(uint16_t now, uint32_t hash){
    pn.now=now;
    if(pn.phase!=PN_READY || !Idle()){Fail(12);return;}
    memcpy(body+3,&hash,4);pn.phase=PN_CHECK;pn.poll_at=now;
    Req(UM_CHECK,4);um_poll(&link,now,32);
}
#endif
