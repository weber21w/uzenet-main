#ifndef RADIO_FIRMWARE_DEBUG_H
#define RADIO_FIRMWARE_DEBUG_H
#include <stdint.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#define RADIO_DEBUG_ROM PROGMEM
#define RADIO_DEBUG_BYTE(p) pgm_read_byte(p)
#else
#define RADIO_DEBUG_ROM
#define RADIO_DEBUG_BYTE(p) (*(p))
#endif
#define RADIO_FW_DEBUG_PAGES 11u
#define RADIO_FW_DEBUG_BYTES 24u
#define RADIO_FW_DEBUG_FRAME_BYTES 29u
/* Six bytes of foreground state; numeric pages live in external scratch RAM.
 * Commit only an exact +UNDIAG:<0..10>,<48 hex digits> CRLF line. */
typedef struct {uint16_t pending;uint8_t state,page,used,value;} radio_fw_debug_t;
typedef void (*radio_fw_debug_store_fn)(uint16_t,uint8_t);
static void radio_fw_debug_feed(radio_fw_debug_t *s,uint8_t b,radio_fw_debug_store_fn store)
{
    static const char prefix[] RADIO_DEBUG_ROM="+UNDIAG:";
    if(s->state<8u){
        s->state=b==(uint8_t)RADIO_DEBUG_BYTE(prefix+s->state)?s->state+1u:(b=='+'?1u:0u);
        return;
    }
    if(s->state==8u){
        if(b<'0' || b>'9')goto invalid;
        s->page=b-'0';s->state=9u;return;
    }
    if(s->state==9u || s->state==14u){
        if(b==','){
            if(s->page>=RADIO_FW_DEBUG_PAGES)goto invalid;
            s->pending&=(uint16_t)~(1u<<s->page);s->used=0u;s->state=10u;return;
        }
        if(s->state==9u && s->page==1u && b=='0'){
            s->page=10u;s->state=14u;return;
        }
        goto invalid;
    }
    if(s->state==10u || s->state==11u){
        uint8_t v=b>='0' && b<='9'?(unsigned)(b-'0'):(b|32u)>='a' && (b|32u)<='f'?(b|32u)-'a'+10u:16u;
        if(v>=16u)goto invalid;
        if(s->state==10u){s->value=v<<4;s->state=11u;return;}
        store((uint16_t)s->page*RADIO_FW_DEBUG_BYTES+s->used,s->value|v);
        s->state=++s->used==RADIO_FW_DEBUG_BYTES?12u:10u;return;
    }
    if(s->state==12u && b=='\r'){s->state=13u;return;}
    if(s->state==13u && b=='\n')s->pending|=1u<<s->page;
invalid:
    s->state=b=='+'?1u:0u;
}
#endif
