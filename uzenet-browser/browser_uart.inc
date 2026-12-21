/* Browser UART adapter: native builds and all other peripherals stay unchanged. */
#include <emscripten.h>
#include "cu_avr.h"
#include <string.h>
static unsigned web_phase,web_low,web_reset_low;
static auint web_edge;
static void web_gpio_tick(auint cycle);
static unsigned web_rx_head,web_rx_tail;
static uint8 web_rx[4096];
static auint web_rx_at,web_tx_at;
static unsigned web_rx_wait,web_connected;
static auint web_service_cycle;
static char web_at_line[160];
static unsigned web_at_size,web_at_overflow;
static unsigned web_radio,web_passthrough,web_pluses;
static auint web_last_raw;
/* UzeNet AT+UNMUX + AT+COPROC=1 (UCP_CMD_UMX_IO 0x60) browser bridge state.
 * Active only when enabled or when a cartridge sends AT+UNMUX=1,...; all
 * existing uart-v4, packets-v1, and radio-v1 cartridges stay completely untouched. */
static unsigned web_unmux_mode,web_coproc;
#define WEB_UMX_EVQ_CAP 16
#define WEB_UMX_MAX_DATA 248
typedef struct {
    uint8_t stream_id;
    uint8_t ev_type;
    uint8_t flags;
    uint16_t len;
    uint8_t data[WEB_UMX_MAX_DATA];
} web_umx_ev_t;
static web_umx_ev_t web_umx_evq[WEB_UMX_EVQ_CAP];
static unsigned web_umx_qh,web_umx_qt;
static uint8_t web_umx_rx_staging[256];
static unsigned web_ucp_state,web_ucp_long,web_ucp_op,web_ucp_len,web_ucp_pos;
static uint8_t web_ucp_hdr[6];
static uint8_t web_ucp_buf[260];

EM_JS(void, web_unmux_open_js, (const char *line), {
    if(Module.uzenetUnmuxOpen) Module.uzenetUnmuxOpen(UTF8ToString(line));
});
EM_JS(void, web_unmux_close_js, (void), {
    if(Module.uzenetUnmuxClose) Module.uzenetUnmuxClose();
});
EM_JS(void, web_umx_tx_js, (const uint8_t *ptr, unsigned len), {
    if(Module.uzenetUmxTx) Module.uzenetUmxTx(HEAPU8.slice(ptr, ptr + len));
});
static unsigned web_umx_evq_count(void){
    return (web_umx_qh - web_umx_qt) & (WEB_UMX_EVQ_CAP - 1);
}
EMSCRIPTEN_KEEPALIVE void web_uart_unmux(unsigned enabled){
    web_unmux_mode = enabled ? 1U : 0U;
    web_coproc = 0; web_ucp_state = 0; web_umx_qh = web_umx_qt = 0;
    web_at_size = web_at_overflow = 0;
}
EMSCRIPTEN_KEEPALIVE uint8_t *web_umx_rx_buf(void){ return web_umx_rx_staging; }
EMSCRIPTEN_KEEPALIVE int web_umx_rx_push(unsigned stream_id, unsigned ev_type, unsigned flags, unsigned len){
    unsigned next = (web_umx_qh + 1U) & (WEB_UMX_EVQ_CAP - 1U);
    if(next == web_umx_qt) return 0;
    if(len > WEB_UMX_MAX_DATA) len = WEB_UMX_MAX_DATA;
    web_umx_ev_t *ev = &web_umx_evq[web_umx_qh];
    ev->stream_id = (uint8_t)stream_id;
    ev->ev_type = (uint8_t)ev_type;
    ev->flags = (uint8_t)flags;
    ev->len = (uint16_t)len;
    if(len) memcpy(ev->data, web_umx_rx_staging, len);
    web_umx_qh = next;
    return 1;
}
EMSCRIPTEN_KEEPALIVE void web_uart_radio(unsigned enabled){web_radio=enabled;}
static auint web_uart_byte_cycles(void){
    const uint8 *io=cu_avr_get_state()->iors;
    unsigned divider=io[0xc4]|((io[0xc5]&15U)<<8);
    return (divider+1U)*((io[0xc0]&2U)?8U:16U)*10U;
}
EMSCRIPTEN_KEEPALIVE unsigned web_uart_baud(void){
    return 286363600UL/web_uart_byte_cycles();
}
extern void web_endpoint_connect(unsigned);
extern void web_endpoint_byte(uint8_t);
extern void web_net_tick(void);
EM_JS(void, web_send_byte, (unsigned value), {
    if(Module.uzenetByte) Module.uzenetByte(value);
});
EM_JS(void, web_reset_connection, (), {
    if(Module.uzenetReset) Module.uzenetReset();
});
EMSCRIPTEN_KEEPALIVE void web_uart_connect(unsigned enabled){
    web_connected=enabled;web_phase=web_low=0;web_rx_head=web_rx_tail=web_rx_wait=0;
    web_at_size=web_at_overflow=0;
    web_coproc=0;web_ucp_state=0;web_umx_qh=web_umx_qt=0;
    web_passthrough=1;web_pluses=0;web_last_raw=0;
    web_service_cycle=cu_avr_get_state()->cycle;
    web_tx_at=web_service_cycle; /* A cartridge restart also resets the AVR clock. */
    web_endpoint_connect(enabled && !web_radio);
}
EMSCRIPTEN_KEEPALIVE int web_uart_push(unsigned value){
    unsigned next=(web_rx_head+1)&4095;
    if(next==web_rx_tail)return 0;
    web_rx[web_rx_head]=(uint8)value;web_rx_head=next;return 1;
}
int web_uart_output_idle(void){return web_rx_head==web_rx_tail;}
unsigned web_uart_queued(void){return (web_rx_head-web_rx_tail)&4095;}
unsigned web_uart_is_paused(void){return web_phase==3 && !web_low;}
extern void web_endpoint_uart_delivered(void);
static void web_at_reply(const char *text){
    while(*text)web_uart_push((uint8)*text++);
}
static void web_ucp_reply_short(uint8_t op, const uint8_t *pl, uint8_t len){
    web_uart_push(0xA6);
    web_uart_push(op);
    web_uart_push(len);
    for(unsigned i=0;i<len;i++) web_uart_push(pl[i]);
}
static void web_ucp_dispatch(uint8_t op, const uint8_t *pl, unsigned len){
    if(op == 0x14){ /* UCP_CMD_SET_BAUD */
        uint8_t ok = 0;
        web_ucp_reply_short(0x82, &ok, 1);
    }else if(op == 0xFF){ /* UCP_CMD_EXIT */
        uint8_t ok = 0;
        web_coproc = 0; web_ucp_state = 0;
        web_ucp_reply_short(0x82, &ok, 1);
    }else if(op == 0x60 && len >= 1){ /* UCP_CMD_UMX_IO */
        uint8_t sub = pl[0];
        if(sub == 0){ /* OP_POLL */
            if(web_umx_qh != web_umx_qt){
                web_umx_ev_t *ev = &web_umx_evq[web_umx_qt];
                web_umx_qt = (web_umx_qt + 1U) & (WEB_UMX_EVQ_CAP - 1U);
                unsigned rem = web_umx_evq_count();
                unsigned dlen = ev->len;
                if(dlen > 248U) dlen = 248U;
                web_uart_push(0xA6);
                web_uart_push(0xE0);
                web_uart_push((uint8_t)(6U + dlen));
                web_uart_push(0); /* status OK */
                web_uart_push(ev->ev_type);
                web_uart_push(ev->stream_id);
                web_uart_push(ev->flags);
                web_uart_push(0); /* ext */
                web_uart_push((uint8_t)(rem > 255U ? 255U : rem));
                for(unsigned i=0;i<dlen;i++) web_uart_push(ev->data[i]);
            }else{
                uint8_t empty[6] = {0,0,0,0,0,0};
                web_ucp_reply_short(0xE0, empty, 6);
            }
        }else if(sub == 4 && len >= 4){ /* OP_SEND: [4, stream, flags, reserved, data...] */
            uint8_t msg[260];
            unsigned dlen = len - 4U;
            if(dlen > 256U) dlen = 256U;
            msg[0] = 4; msg[1] = pl[1]; msg[2] = pl[2];
            if(dlen) memcpy(&msg[3], &pl[4], dlen);
            web_umx_tx_js(msg, 3U + dlen);
            uint8_t rsp[6] = {0,0,pl[1],0,0,(uint8_t)web_umx_evq_count()};
            web_ucp_reply_short(0xE0, rsp, 6);
        }else{ /* OP_OPEN=1, OP_CLOSE=2, OP_RESET=3 */
            uint8_t msg[2] = {sub, len >= 2 ? pl[1] : 0};
            web_umx_tx_js(msg, 2);
            if(sub == 3) web_umx_qh = web_umx_qt = 0;
            uint8_t rsp[6] = {0,0,msg[1],0,0,(uint8_t)web_umx_evq_count()};
            web_ucp_reply_short(0xE0, rsp, 6);
        }
    }else{
        uint8_t err = 1;
        web_ucp_reply_short(0x82, &err, 1);
    }
}
static void web_ucp_byte(uint8_t v){
    if(web_ucp_state == 0){
        if(v == 0xA6){ web_ucp_long = 0; web_ucp_state = 1; web_ucp_pos = 0; }
        else if(v == 0xA5){ web_ucp_long = 1; web_ucp_state = 1; web_ucp_pos = 0; }
    }else if(web_ucp_state == 1){
        web_ucp_hdr[web_ucp_pos++] = v;
        if(!web_ucp_long && web_ucp_pos == 2){
            web_ucp_op = web_ucp_hdr[0];
            web_ucp_len = web_ucp_hdr[1];
            web_ucp_pos = 0;
            if(web_ucp_len == 0){ web_ucp_state = 0; web_ucp_dispatch((uint8_t)web_ucp_op, web_ucp_buf, 0); }
            else web_ucp_state = 2;
        }else if(web_ucp_long && web_ucp_pos == 5){
            web_ucp_op = web_ucp_hdr[0];
            web_ucp_len = (unsigned)web_ucp_hdr[3] | ((unsigned)web_ucp_hdr[4] << 8);
            web_ucp_pos = 0;
            web_ucp_state = (web_ucp_len == 0) ? 3 : 2;
        }
    }else if(web_ucp_state == 2){
        if(web_ucp_pos < sizeof(web_ucp_buf)) web_ucp_buf[web_ucp_pos] = v;
        web_ucp_pos++;
        if(web_ucp_pos >= web_ucp_len){
            if(web_ucp_long) web_ucp_state = 3;
            else{
                web_ucp_state = 0;
                web_ucp_dispatch((uint8_t)web_ucp_op, web_ucp_buf, web_ucp_len > sizeof(web_ucp_buf) ? sizeof(web_ucp_buf) : web_ucp_len);
            }
        }
    }else if(web_ucp_state == 3){ /* consume CRC byte on 0xA5 long frame */
        web_ucp_state = 0;
        web_ucp_dispatch((uint8_t)web_ucp_op, web_ucp_buf, web_ucp_len > sizeof(web_ucp_buf) ? sizeof(web_ucp_buf) : web_ucp_len);
    }
}
/* Provisioned browser connections expose only the UART bootstrap commands.
 * Wi-Fi configuration and flashing remain native-emulator features. */
static void web_at_byte(uint8 value){
    if(value=='\n'){
        web_at_line[web_at_size]=0;
        if(!web_at_overflow && !strncmp(web_at_line,"AT+UNMUX=1,",11)){
            web_unmux_mode=1;web_coproc=0;web_ucp_state=0;web_umx_qh=web_umx_qt=0;
            web_unmux_open_js(web_at_line);
            web_at_reply("\r\nOK\r\n");
        }else if(!web_connected && !web_unmux_mode){
            /* Stay completely silent for offline non-UNMUX cartridges. */
        }else if(!web_at_overflow && !strncmp(web_at_line,"AT+UNMUX=2,",11)){
            web_at_reply("\r\nOK\r\n");
        }else if(!web_at_overflow && !strcmp(web_at_line,"AT+UNMUX=0")){
            web_unmux_close_js();
            web_at_reply("\r\nOK\r\n");
        }else if(!web_at_overflow && !strcmp(web_at_line,"AT+COPROC=1")){
            web_unmux_mode=1;web_coproc=1;web_ucp_state=0;
            web_at_reply("\r\nOK\r\n");
        }else if(!web_at_overflow && (!strcmp(web_at_line,"AT") || !strcmp(web_at_line,"ATE0") ||
           !strcmp(web_at_line,"AT+UART_CUR=57600,8,1,0,0") ||
           !strcmp(web_at_line,"AT+UART_CUR=115200,8,1,0,0") ||
           !strcmp(web_at_line,"AT+UART_CUR=223460,8,1,0,0") ||
           !strcmp(web_at_line,"AT+UART_CUR=223722,8,1,0,0") ||
           !strcmp(web_at_line,"AT+UART_CUR=298295,8,1,0,0") ||
           !strcmp(web_at_line,"AT+UART_CUR=447443,8,1,0,0") ||
           !strcmp(web_at_line,"AT+UART_CUR=894886,8,1,0,0") ||
           !strcmp(web_at_line,"AT+UART_CUR=1193182,8,1,0,0") ||
           !strcmp(web_at_line,"AT+UART_CUR=1789772,8,1,0,0") ||
           !strcmp(web_at_line,"AT+UART_CUR=9600,8,1,0,0") ||
           (web_radio && !strcmp(web_at_line,"AT+F=3FFE"))))web_at_reply("\r\nOK\r\n");
        else if(!web_at_overflow && !strcmp(web_at_line,"AT+CIPSTAMAC?"))
            web_at_reply("\r\n+CIPSTAMAC:\"02:55:4e:4f:53:01\"\r\nOK\r\n");
        else if(!web_at_overflow && !strcmp(web_at_line,"AT+CIPSEND")){
            web_at_reply("\r\nOK\r\n>");web_passthrough=1;
        }
        else web_at_reply("\r\nERROR\r\n");
        web_at_size=web_at_overflow=0;
    }else if(value!='\r'){
        if(web_at_size<sizeof(web_at_line)-1)web_at_line[web_at_size++]=(char)value;
        else web_at_overflow=1;
        if(web_at_size==3 && !memcmp(web_at_line,"+++",3) && (web_connected || web_unmux_mode)){
            web_at_size=0;web_at_reply("\r\nOK\r\n");
        }
    }
}
void cu_esp_uzebox_write(uint8 val,auint cycle){
    web_tx_at=WRAP32(cycle+web_uart_byte_cycles());
    if(web_coproc){web_ucp_byte(val);return;}
    if(web_unmux_mode && !web_radio){web_at_byte(val);return;}
    if(web_connected && web_radio){
        if(!web_passthrough){web_at_byte(val);return;}
        if(val=='+' && (web_pluses || (uint32)(cycle-web_last_raw)>=28636360U)){
            if(++web_pluses==3){web_pluses=0;web_passthrough=0;web_at_reply("\r\nOK\r\n");}
        }else{
            while(web_pluses){web_send_byte('+');--web_pluses;}
            web_send_byte(val);
        }
        web_last_raw=cycle;return;
    }
    if(web_connected){
        /* Connect online already authenticated the browser transport. Reply to
         * the ordinary Room link probe before PA7 game entry, and keep this
         * binary byte out of the AT line buffer. Game frames and Radio retain
         * their existing byte paths. */
        if(web_phase<3 && !web_at_size && val==0x37){web_uart_push(0x38);return;}
        web_send_byte(val);
        if(web_phase==3)web_endpoint_byte(val);else web_at_byte(val);
    }else if(!web_radio){
        /* Allow AT+UNMUX / AT+COPROC cartridges to bootstrap directly on boot. */
        if(val=='\n' || val=='\r' || (val>=0x20 && val<=0x7E)) web_at_byte(val);
    }
}
auint cu_esp_uzebox_status(auint cycle){
    web_gpio_tick(cycle);
    auint flags=0;
    if((sint32)(cycle-web_tx_at)>=0)flags=(1u<<UDRE0)|(1u<<TXC0);
    if(web_rx_head!=web_rx_tail && (web_radio || web_unmux_mode || web_phase<2 || (web_phase==3 && web_low))){
        if(!web_rx_wait){web_rx_at=WRAP32(cycle+web_uart_byte_cycles());web_rx_wait=1;}
        if((sint32)(cycle-web_rx_at)>=0)flags|=(1u<<RXC0);
    }
    return flags;
}
auint cu_esp_uzebox_read(auint cycle){
    if(!(cu_esp_uzebox_status(cycle)&(1u<<RXC0)))return 255;
    auint value=web_rx[web_rx_tail];web_rx_tail=(web_rx_tail+1)&4095;
    if(web_connected && !web_radio && !web_unmux_mode)web_endpoint_uart_delivered();
    /* Serial reception continues while the AVR handles the previous byte.
     * Starting a whole new character here charged ISR/decoder time twice and
     * reduced 115200-baud Radio to roughly 5.7 KB/s. Keep the wire clock, with
     * at most one already-arrived character after a long CPU service delay. */
    if(web_rx_head!=web_rx_tail){
        web_rx_at=WRAP32(web_rx_at+web_uart_byte_cycles());
        if((sint32)(cycle-web_rx_at)>=(sint32)web_uart_byte_cycles())web_rx_at=cycle;
        web_rx_wait=1;
    }else web_rx_wait=0;
    return value;
}
void cu_esp_uzebox_modify(auint port,auint val,auint cycle){(void)port;(void)val;(void)cycle;}
auint cu_esp_uzebox_read_ready(auint cycle){return cu_esp_uzebox_status(cycle)&(1u<<RXC0);}
auint cu_esp_uzebox_write_ready(auint cycle){return cu_esp_uzebox_status(cycle)&((1u<<UDRE0)|(1u<<TXC0));}
void cu_esp_reset_uart(void){web_rx_head=web_rx_tail=web_rx_wait=0;web_tx_at=0;web_unmux_mode=0;web_coproc=0;web_ucp_state=0;web_umx_qh=web_umx_qt=0;web_at_size=web_at_overflow=0;}

/* GPIO0/PA7 open-drain entry and flow control, in emulated time. */
static void web_gpio_tick(auint cycle){
    if(!web_connected || web_radio)return;
    if((uint32)(cycle-web_service_cycle)>=28636U){
        web_service_cycle=cycle;web_net_tick();
    }
    if(web_phase==2 && (uint32)(cycle-web_edge)>=1145454U){
        uint8 body[]={0x80,85,78,4,2,255,1,0,0,0,40};
        /* Match the physical module's session batch at the selected baud.
         * A fixed 13-byte tail makes bounded 57600/38400 clients reject entry. */
        unsigned period=web_uart_byte_cycles();
        unsigned baud=(286363600U+period/2U)/period;
        unsigned batch=(baud+9999U)/10000U;
        if(batch<1U)batch=1U;
        if(batch>54U)batch=54U;
        body[8]=(uint8)(batch+1U);body[9]=(uint8)batch;
        uint8 crc=0;unsigned i,j;
        web_phase=3;
        web_uart_push(126);
        for(i=0;i<=sizeof(body);i++){
            uint8 b=i<sizeof(body)?body[i]:crc;
            if(i<sizeof(body)){crc^=b;for(j=0;j<8;j++)crc=(uint8)((crc<<1)^((crc&128)?7:0));}
            if(b==125 || b==126){web_uart_push(125);b^=32;}
            web_uart_push(b);
        }
        web_uart_push(126);
    }
}
void web_uart_gpio(auint ddra,auint porta,auint cycle){
    unsigned low=(ddra&128) && !(porta&128);
    web_gpio_tick(cycle);
    if(web_connected && low!=web_low){
        if(web_phase==0 && low){web_phase=1;web_edge=cycle;}
        else if(web_phase==1 && !low){
            auint duration=WRAP32(cycle-web_edge);
            web_phase=(duration>=859090U && duration<=2577273U)?2:0;
            web_edge=cycle;
        }
    }
    web_low=low;
}
auint web_uart_pina(auint value,auint cycle){
    web_gpio_tick(cycle);
    if(!web_connected)return value;
    return (value&127)|((web_low || web_phase==2)?0:128);
}
void web_uart_reset_gpio(auint ddrd,auint portd){
    unsigned low=(ddrd&8) && !(portd&8);
    if(low && !web_reset_low && web_connected && !web_unmux_mode){
        web_uart_connect(0);
        web_reset_connection();
    }
    web_reset_low=low;
}

/* Read-only local diagnostics for repeatable browser cartridge tests. */
#include "cu_ctr.h"
EMSCRIPTEN_KEEPALIVE unsigned web_uart_diagnostic(void){
    auint buttons=0;cu_ctr_getsnes_state(0,&buttons);
    return web_phase|(web_low<<4)|(buttons<<8);
}
EMSCRIPTEN_KEEPALIVE unsigned web_read_sram(unsigned address){
    return cu_avr_get_state()->sram[address&4095];
}
#include "cu_spir.h"
EMSCRIPTEN_KEEPALIVE unsigned web_read_spiram(unsigned address){
    cu_state_spir_t *state=cu_spir_get_state();
    return address<state->size?state->ram[address]:255;
}
