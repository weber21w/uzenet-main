#include "un_serial.h"
#include <string.h>
void un_serial_abort(UnSerial *s,uint8_t error){
    s->phase=US_FAULT;s->ready=0;un_serial_drive(0);
    s->error=error;s->tx_phase=s->request=0;
}
void un_serial_start(UnSerial *s,uint16_t now,uint8_t wire_tail,uint8_t hardware_reserve){
    s->phase=US_IDLE;un_serial_drive(0);memset(s,0,sizeof(*s));
    if(!wire_tail || wire_tail>55 || (unsigned)wire_tail+hardware_reserve>253){un_serial_abort(s,US_BAD_FLOW);return;}
    s->wire_tail=wire_tail;s->reserve=wire_tail+hardware_reserve;
    s->started=s->since=now;s->phase=US_HIGH;
}
void un_serial_flow(UnSerial *s,uint8_t free){
    if(s->phase<US_ENTERED || s->phase>US_READY)return;
    /* One-byte hysteresis. No assumed timeout on the admitted tail: producer
     * keeps reserving space until foreground consumes it or resumes READY. */
    if(s->ready){if(free<=s->reserve){s->ready=0;un_serial_drive(0);}}
    else if(free>s->reserve+1){s->ready=1;un_serial_drive(1);}
}
static void rewind_tx(UnSerial *s){s->tx_phase=1;s->tx_pos=s->tx_crc=s->tx_escape=0;}
uint8_t un_serial_request(UnSerial *s,uint8_t type,const uint8_t *p,uint8_t n){
    if(s->phase!=US_READY || s->request || s->tx_phase || !type || type>=128 || n>UN_PAYLOAD_MAX || (n && !p))return 0;
    s->request=s->tx_type=type;s->tx_data=p;s->tx_length=n;rewind_tx(s);return 1;
}
uint8_t un_serial_retry(UnSerial *s){
    if(s->phase!=US_READY || !s->request || s->tx_phase || s->request==UN_PULL || s->request==UN_EXIT)return 0;
    rewind_tx(s);return 1;
}
uint8_t un_serial_complete(UnSerial *s){
    /* A response may arrive while an identical retry is still being queued.
     * Finish that frame before starting another; abandoning it mid-escape
     * would corrupt the next request. The game ignores its duplicate reply. */
    if(s->tx_phase)return 0;
    s->request=0;return 1;
}
static void transmit(UnSerial *s,uint8_t budget){
    while(budget && s->tx_phase && s->phase>=US_FLOW && s->phase<=US_READY){
        uint8_t raw=UN_DELIM,out;
        if(s->tx_phase==2){
            raw=!s->tx_pos?s->tx_type:s->tx_pos<=s->tx_length?s->tx_data[s->tx_pos-1]:s->tx_crc;
            out=s->tx_escape?(raw^0x20):(raw==UN_DELIM || raw==UN_ESCAPE)?UN_ESCAPE:raw;
        }else out=UN_DELIM;
        if(!un_serial_write(out))return;
        budget--;
        if(s->tx_phase==1)s->tx_phase=2;
        else if(s->tx_phase==3)s->tx_phase=0;
        else if(!s->tx_escape && (raw==UN_DELIM || raw==UN_ESCAPE))s->tx_escape=1;
        else{
            s->tx_escape=0;
            if(s->tx_pos<=s->tx_length)s->tx_crc=un_crc8(s->tx_crc,raw);
            else s->tx_phase=3;
            s->tx_pos++;
        }
    }
}
void un_serial_poll(UnSerial *s,uint16_t now,uint8_t budget){
    if(s->phase>US_IDLE && s->phase<US_READY && (uint16_t)(now-s->started)>=2000){un_serial_abort(s,US_TIMEOUT);return;}
    switch(s->phase){
    case US_HIGH:
        if(!un_serial_pin_high())s->since=now;
        else if((uint16_t)(now-s->since)>=100){s->phase=US_PULSE;s->since=now;un_serial_drive(1);}
        break;
    case US_PULSE:
        if((uint16_t)(now-s->since)>90){un_serial_abort(s,US_TIMEOUT);return;}
        if((uint16_t)(now-s->since)>=33){s->phase=US_ACK_LOW;un_serial_drive(0);}break;
    case US_ACK_LOW:if(!un_serial_pin_high())s->phase=US_ACK_HIGH;break;
    case US_ACK_HIGH:if(un_serial_pin_high())s->phase=US_ENTERED;break;
    default:break;
    }
    if(s->phase==US_FLOW || s->phase==US_READY)transmit(s,budget);
}
uint8_t un_serial_byte(UnSerial *s,uint8_t byte){
    if(s->phase<US_ENTERED || s->phase>US_READY)return 0;
    uint8_t n=un_receive(&s->rx,byte);if(!n)return 0;
    const uint8_t *p=s->rx.data;
    if(s->phase==US_ENTERED){
        if(n!=8 || p[0]!=0x80 || p[1]!='U' || p[2]!='N' || p[3]!=UN_PROTOCOL_VERSION || p[4]!=2 || (p[5]&0x25)!=0x25){
            un_serial_abort(s,US_BAD_ENTRY);return 0;
        }
        s->capabilities=p[5];s->phase=US_FLOW;s->request=s->tx_type=4;s->tx_length=0;s->tx_data=0;rewind_tx(s);return 0;
    }
    if(s->phase==US_FLOW){
        if(s->tx_phase || n!=5 || p[0]!=0x84 || p[1]!=2 || !p[3] || p[3]>54 || p[2]!=p[3]+1 || p[2]>s->wire_tail || p[4]<40){
            un_serial_abort(s,US_BAD_FLOW);return 0;
        }
        s->phase=US_READY;s->request=0;return 0;
    }
    if(p[0]==0x80){un_serial_abort(s,US_RESTARTED);return 0;}
    return n;
}
