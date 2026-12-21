/* Experimental BL6 transport. Included after un_net.inc. RX then TX locks
 * serialize this state with AT reads/writes. Stock UART owns its bounded
 * software queues; TCP callbacks never send across a grant boundary.
 */
#ifdef CONFIG_UN_BOOT_STREAM
#include <stdlib.h>
#include "un_boot_stream.h"
enum { UNB_OFF, UNB_BROWSER, UNB_DRAIN, UNB_GREETING, UNB_SWITCH, UNB_ACTIVE, UNB_RESTORE, UNB_COMPLETE, UNB_FAILED };
#define UNB_CACHE_SLOTS 32
/* Boot-only storage must not reduce the heap available for normal AT/TLS
 * startup and gameplay. The RX lock protects allocation and every access;
 * release also waits for any suspended AT writer to finish its callback. */
typedef struct {
    UnBootStream stream;
    struct {
        uint8_t crc[4],tag,used,valid,pending,tiles[5];
        uint32_t checked,asked;
    } cache[UNB_CACHE_SLOTS];
    struct {uint8_t crc[4],used,reply,want;uint32_t seen;} rows[16];
} UnBootScratch;
static UnBootScratch *un_boot_scratch;
#define un_boot_stream (un_boot_scratch->stream)
#define un_boot_cache (un_boot_scratch->cache)
#define un_boot_rows (un_boot_scratch->rows)
static bool un_boot_acquire(void)
{
    if(!un_boot_scratch)un_boot_scratch=calloc(1,sizeof(*un_boot_scratch));
    return un_boot_scratch!=NULL;
}
static uint8_t un_boot_mode,un_boot_match,un_boot_greeting[8],un_boot_greeting_n;
static uint8_t un_boot_decoded[4],un_boot_decoded_n,un_boot_skip;
static uint8_t un_boot_query[5];
static uint32_t un_boot_query_at;
static uint8_t un_boot_up[1024];
static uint16_t un_boot_up_head,un_boot_up_count;
static uint32_t un_boot_at;
static bool un_boot_restored;
static bool un_boot_released;
/* Offline Update & Play is completed by a local, read-only X exchange. */
static bool un_boot_returning;
static volatile bool un_boot_writer;
static void un_boot_return(void);

static bool un_boot_owned(void) {return un_boot_mode!=UNB_OFF;}
static int un_boot_forward(void *unused,const uint8_t *p,size_t n)
{
    (void)unused;
    if(un_boot_returning)return (int)n;
    size_t used=0;
    while(used<n && un_boot_up_count<sizeof(un_boot_up)){
        un_boot_up[(un_boot_up_head+un_boot_up_count)%sizeof(un_boot_up)]=p[used++];
        ++un_boot_up_count;
    }
    return (int)used;
}
/* Local AVR bytes are raw. Only the upstream server/stock AT path needs
 * quoting. Callers reserve sixteen queue bytes before consuming RX. */
static void un_boot_quote_byte(uint8_t b)
{
    un_boot_forward(NULL,&b,1);
    if(b=='+'){uint8_t zero=0;un_boot_forward(NULL,&zero,1);}
}
static bool un_boot_eligible(void)
{
    uint32_t baud=0;
    return !un_capture && !un_session.active &&
        uart_get_baudrate(esp_at_uart_port,&baud)==ESP_OK && baud==9600;
}
static bool un_boot_filtered(void)
{
    return un_boot_owned() || un_boot_up_count || un_boot_eligible();
}
#include "un_boot_browser.inc"
/* Reserved local commands at 9600: 1e enters/probes (server L), 1f enters
 * and sends a five-byte raw status body (server ?), 1d releases to game/AT.
 * Query data is counted before interpreting commands, including +++ or 1d.
 * Repeating entry on each query also handles ESP reset/late attachment. */
static void un_boot_browser_byte(uint8_t b)
{
    un_boot_query_at=un_now();
    if(un_boot_skip){
        un_boot_query[5-un_boot_skip]=b;
        if(!--un_boot_skip){
            if(un_boot_mode==UNB_BROWSER)un_boot_status_request(un_boot_query);
        }
        return;
    }
    if(b==0x1d){
        un_boot_release();return;
    }
    if(b==0x1e || b==0x1f){
        un_boot_skip=b==0x1f?5:0;
        if(un_boot_mode==UNB_OFF){
            /* An unavailable browser does not expose its command or query
             * body to AT. A later probe may retry after memory is freed. */
            if(!un_boot_acquire())return;
            un_boot_browser_reset();un_boot_mode=UNB_BROWSER;
            un_boot_probe_want=true;un_boot_probe_request_at=un_now();
        }
        if(un_boot_skip)return; /* Publish only complete queries to the server. */
        if(un_boot_mode==UNB_BROWSER){
            un_boot_discovery=true;un_boot_action=false;
            un_boot_probe_want=true;un_boot_probe_request_at=un_now();
        }
        return;
    }
    if(un_boot_mode==UNB_OFF)un_boot_forward(NULL,&b,1);
}
/* Also run from AT read/available under the RX lock: AT must never consume
 * an unfiltered entry or query before the worker gets its notification. */
static void un_boot_idle(void)
{
    un_boot_browser_epoch();
    /* Before auto-connect, or after a browser disconnect, consume local
     * probes/queries without feeding them to the AT command interpreter.
     * A later probe/query uses the new tunnel; nothing old is replayed. */
    if(un_boot_mode==UNB_BROWSER && !un_transparent)un_boot_up_count=0;
    if((un_boot_mode!=UNB_OFF && un_boot_mode!=UNB_BROWSER) || !un_boot_eligible())return;
#ifdef CONFIG_UN_BOOT6_HOST
    /* When Bootloader 6 host is active or eligible at 9600 baud, it owns raw
     * UART reads and forwards non-BL6 bytes into un_boot_browser_byte(). */
    if(un_boot6_owned() || un_boot_mode==UNB_OFF)return;
#endif
    /* A console reset can truncate a query. Do not consume its next probe
     * or game release as stale CRC bytes. No partial query reached TCP. */
    if(un_now()-un_boot_query_at>=100)un_boot_skip=0;
    unsigned budget=512;
    while(budget-- && un_boot_up_count<sizeof(un_boot_up)-16 && at_port_get_data_length()>0){
        uint8_t b;if(at_port_read_data(&b,1)!=1)break;
        un_boot_browser_byte(b);
        if(un_boot_mode!=UNB_OFF && un_boot_mode!=UNB_BROWSER)break;
    }
}
static int32_t un_boot_read(uint8_t *p,int32_t n)
{
    if(n<0 || n>un_boot_up_count)n=un_boot_up_count;
    for(int32_t i=0;i<n;++i){
        if(p)p[i]=un_boot_up[un_boot_up_head];
        un_boot_up_head=(un_boot_up_head+1)%sizeof(un_boot_up);
    }
    un_boot_up_count-=(uint16_t)n;
    if(un_boot_mode==UNB_DRAIN && n && !un_boot_up_count)un_boot_fence_sent=true;
    return n;
}
static int un_boot_uart(void *unused,const uint8_t *p,size_t n)
{
    (void)unused;
    return at_port_write_data((uint8_t *)p,(int32_t)n);
}
static void un_boot_fail(void)
{
    if(un_boot_mode!=UNB_FAILED){
        uint8_t nak=0x15;
        /* A locally detected fault also wakes the server. Repeating a NAK
         * is unnecessary when the AVR already emitted one. */
        if(!un_boot_up_count)un_boot_forward(NULL,&nak,1);
        if(un_boot_scratch)un_boot_stream_abort(&un_boot_stream);
        un_boot_local_n=un_boot_local_pos=0;
        un_boot_mode=UNB_FAILED;un_boot_restored=false;
    }
}
static bool un_boot_baud(uint32_t baud)
{
    /* The pinned driver waits for its software queue, FIFO and shifter.
     * Its final character delay truncates to us; cover the fractional us. */
    if(!at_port_wait_write_complete(250))return false;
    ets_delay_us(2);
    return uart_set_baudrate(esp_at_uart_port,baud)==ESP_OK;
}
static uint16_t un_boot_crc(uint8_t b)
{
    uint16_t crc=(uint16_t)b<<8;
    for(unsigned i=0;i<8;++i)crc=(uint16_t)((crc<<1)^((crc&0x8000)?0x1021:0));
    return crc;
}
static void un_boot_return(void)
{
    /* Reuse the normal greeting, grants, BL5 CRC and both baud handoffs.
     * No flash/SD command is issued and nothing is sent to the AT core. */
    un_boot_returning=true;un_boot_up_count=0;
    un_boot_marker=un_boot_status_n=0;
    static const uint8_t entry[]={'U','N','F','S',0x1b};
    for(unsigned i=0;i<sizeof(entry);++i)un_boot_browser_server(entry[i]);
    uint16_t crc=un_boot_crc('X'); /* Leading zero length bytes leave CRC zero. */
    uint8_t frame[]={0,0,'X',(uint8_t)crc,(uint8_t)(crc>>8)};
    (void)un_boot_stream_feed(&un_boot_stream,frame,sizeof(frame));
}
/* Observe raw server bytes only at 9600, outside PA7 gameplay and ticket
 * capture. UNFS ESC is the reserved explicit boot entry, not a heuristic
 * applied to active game traffic. Every prefix byte is still sent to AVR. */
static void un_boot_observe(uint8_t b)
{
    static const uint8_t marker[]={'U','N','F','S',0x1b};
    if(b==marker[un_boot_match])++un_boot_match;
    else un_boot_match=b=='U'?1:0;
    if(un_boot_match!=sizeof(marker))return;
    if(!un_boot_acquire()){un_boot_match=0;un_boot_fail();return;}
    un_boot_match=0;un_boot_mode=UNB_GREETING;un_boot_at=un_now();
    un_boot_greeting_n=un_boot_decoded_n=0;
    /* Retain a partially sent browser query and queued upstream bytes. */
    un_boot_restored=false;
    un_boot_stream_init(&un_boot_stream);
}
static void un_boot_receive(uint8_t b)
{
    if(un_boot_mode==UNB_ACTIVE){
        /* Unlike a forwarded exchange, this local endpoint owns validation
         * of the completion checksum. It accepts only the X frame's CRC. */
        if(un_boot_returning && un_boot_stream.state==UB_REPLY_BODY){
            uint16_t crc=un_boot_crc('X');
            uint8_t expected=un_boot_stream.reply_left==2?(uint8_t)crc:(uint8_t)(crc>>8);
            if(b!=expected){un_boot_fail();return;}
        }
        if(un_boot_stream_avr(&un_boot_stream,b,un_boot_forward,NULL)<0){un_boot_fail();return;}
        /* The portable frame gate consumes the existing quoted server wire.
         * Supply the quote here so no escaping remains in the AVR sender. */
        if(b=='+' && un_boot_stream_avr(&un_boot_stream,0,un_boot_forward,NULL)<0){un_boot_fail();return;}
        if(un_boot_stream.state==UB_DONE){un_boot_mode=UNB_RESTORE;un_boot_at=un_now();}
        return;
    }
    if(un_boot_mode!=UNB_GREETING){un_boot_fail();return;}
    if(!un_boot_decoded_n){
        if(b==0x1d){un_boot_release();return;}
        /* A foreground status request already in flight may finish first. */
        if(un_boot_skip || b==0x1f || b==0x1e){
            un_boot_browser_byte(b);
            return;
        }
        if(b!=6){un_boot_fail();return;}
    }
    if(un_boot_decoded_n==sizeof(un_boot_decoded)){un_boot_fail();return;}
    un_boot_decoded[un_boot_decoded_n++]=b;
    un_boot_greeting[un_boot_greeting_n++]=b;
    if(b=='+')un_boot_greeting[un_boot_greeting_n++]=0;
    if(un_boot_decoded_n==4){
        if(un_boot_crc(un_boot_decoded[1])!=
            ((uint16_t)un_boot_decoded[2]|(uint16_t)un_boot_decoded[3]<<8)){un_boot_fail();return;}
        un_boot_mode=UNB_SWITCH;un_boot_at=un_now();
    }
}
static void un_boot_pump(void)
{
    if(un_boot_mode==UNB_ACTIVE && un_boot_stream_pump(&un_boot_stream,un_boot_uart,NULL)<0)
        un_boot_fail();
}
static void un_boot_poll(void)
{
    if(!un_transparent)un_boot_match=0;
    un_boot_idle();
    un_boot_local_flush();
    /* Local dispatch can start a drain or offline return on a later RTOS
     * tick. Compare its new deadline against a fresh clock, not the one
     * from before dispatch (which would wrap unsigned elapsed time). */
    uint32_t now=un_now();
    if(!un_boot_owned())return;
    if(un_boot_mode==UNB_BROWSER){
        un_boot_browser_service();un_boot_local_flush();return;
    }
    if(un_boot_mode==UNB_DRAIN){
        if(now-un_boot_at>=20000)un_boot_fail();
        else (void)un_boot_hold_game();
        return;
    }
    if(!un_transparent && !un_boot_returning)un_boot_fail();
    if(un_boot_mode==UNB_FAILED){
        if(!un_boot_restored)un_boot_restored=un_boot_baud(9600);
        uint8_t discard[64];
        while(at_port_get_data_length()>0){if(at_port_read_data(discard,sizeof(discard))<=0)break;}
        /* Quarantine until the old transparent session has ended. Never scan
         * a failed ROM's remaining payload for another boot prefix. */
        if((!un_transparent || un_boot_returning) && !un_boot_writer && un_boot_restored){
            un_boot_mode=UNB_OFF;un_boot_match=0;un_boot_skip=0;un_boot_up_count=0;un_boot_released=true;
            un_boot_returning=false;
        }
        return;
    }
    if(now-un_boot_at>=20000){un_boot_fail();return;}
    if((un_boot_mode==UNB_SWITCH || un_boot_mode==UNB_RESTORE) && now-un_boot_at>=3){
        bool starting=un_boot_mode==UNB_SWITCH;
        uint8_t go=UN_BOOT_GO;
        if(!un_boot_baud(starting?3579545:9600) || un_boot_uart(NULL,&go,1)!=1){un_boot_fail();return;}
        if(starting){
            un_boot_forward(NULL,un_boot_greeting,un_boot_greeting_n);
            un_boot_mode=UNB_ACTIVE;
        }else un_boot_mode=UNB_COMPLETE;
        un_boot_at=now;
    }
    if(un_boot_mode==UNB_COMPLETE){
        if(now-un_boot_at>=3 && !un_boot_up_count && at_port_wait_write_complete(250)){
            un_boot_mode=UNB_OFF;un_boot_match=0;un_boot_released=true;
            un_boot_returning=false;
        }
        return;
    }
    if(un_boot_mode==UNB_GREETING || un_boot_mode==UNB_ACTIVE){
        unsigned budget=512;
        while(budget-- && un_boot_up_count<sizeof(un_boot_up)-16 && at_port_get_data_length()>0){
            uint8_t b;
            if(at_port_read_data(&b,1)!=1)break;
            un_boot_at=now;un_boot_receive(b);
            if(un_boot_mode!=UNB_GREETING && un_boot_mode!=UNB_ACTIVE)break;
        }
    }
    un_boot_pump();
}
static void un_boot_service(void)
{
    un_boot_poll();
    /* The upstream queue is independent: held game bytes remain readable
     * after the release fence even when this scratch block is reclaimed. */
    if(un_boot_scratch && !un_boot_owned() && !un_boot_writer && !un_boot_local_n){
        free(un_boot_scratch);un_boot_scratch=NULL;
    }
}
#endif
