#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Exercise the actual parser, wait task and controller reader together. */
#include "../radio_client_protocol.c"
#define _BV(n) (1u << (n))
#define JOYPAD_CLOCK_PIN 0
#define JOYPAD_LATCH_PIN 1
#define JOYPAD_DATA1_PIN 0
#define JOYPAD_DATA2_PIN 1
#define BTN_B 1u
#define BTN_Y 2u
#define BTN_SELECT 4u
#define BTN_START 8u
#define JOYPAD_OUT_PORT output
static uint8_t output, observed_output, controller_bus_busy;
static unsigned elapsed, last_rise, low_start, latch_rise, latch_fall;
static unsigned samples, resets, clock_reads, interrupt_cycles;
static unsigned work_cycles, uart_reads, dispatches;
static uint16_t standard_packet[2], extended_packet[2];
static unsigned audio_calls;
static void service_audio_bank(void){assert(controller_bus_busy);++audio_calls;}
static uint8_t queued[1024];
static uint16_t queued_count,queued_pos;
static ur_room_parser_t room_parser;
static uint8_t bootstrap_owns_uart,controller_audio_decoded;
static unsigned frame_publications;
static void radio_frame_complete(void){++frame_publications;}

static void message(void *opaque, uint8_t tunnel, const uint8_t *payload, uint8_t length)
{
    (void)opaque; (void)tunnel; (void)payload; (void)length;
    assert(!controller_bus_busy || (tunnel==UR_TUNNEL_RADIO && length>=UR_AUDIO_HEADER && (payload[0]==UR_MSG_AUDIO || (length>=UR_AUDIO_SPECTRUM_PREFIX+UR_AUDIO_HEADER && payload[0]==UR_MSG_AUDIO_SPECTRUM && payload[UR_AUDIO_SPECTRUM_PREFIX]==UR_MSG_AUDIO))));
    ++dispatches;
}
static int16_t RadioUartPeek(void)
{
    return queued_pos<queued_count ? queued[queued_pos] : -1;
}
static int16_t RadioUartRead(void)
{
    assert(controller_bus_busy);
    assert(output & _BV(JOYPAD_CLOCK_PIN));
    ++uart_reads;
    elapsed += work_cycles;
    return queued_pos < queued_count ? queued[queued_pos++] : -1;
}
#include "radio_controller_work.h"

static void observe_edges(void)
{
    uint8_t changed = output ^ observed_output;
    if(changed & _BV(JOYPAD_LATCH_PIN)){
        if(output & _BV(JOYPAD_LATCH_PIN)){
            assert(samples == 0u);
            latch_rise = elapsed;
        }else{
            assert(elapsed - latch_rise >= 344u);
            latch_fall = elapsed;
        }
    }
    if(changed & _BV(JOYPAD_CLOCK_PIN)){
        if(output & _BV(JOYPAD_CLOCK_PIN)) last_rise = elapsed;
        else low_start = elapsed;
    }
    observed_output = output;
}
static uint8_t controller_clock(void)
{
    observe_edges();
    elapsed += 8u;
    /* Model timer wraps, plus video/audio interrupts that span several wraps. */
    if(++clock_reads % 17u == 0u) elapsed += interrupt_cycles;
    return (uint8_t)elapsed;
}
#define RADIO_CONTROLLER_CLOCK() controller_clock()
static void WaitUs(unsigned us)
{
    observe_edges();
    assert(us == 1u);
    assert(!(output & (_BV(JOYPAD_CLOCK_PIN) | _BV(JOYPAD_LATCH_PIN))));
    elapsed += 29u;
}
static uint8_t read_data(void)
{
    observe_edges();
    assert(controller_bus_busy);
    assert(!(output & (_BV(JOYPAD_LATCH_PIN) | _BV(JOYPAD_CLOCK_PIN))));
    assert(samples < 32u && elapsed - low_start >= 29u);
    if(!samples) assert(elapsed - latch_fall >= 172u);
    else assert(elapsed - last_rise >= ((samples & 7u) ? 344u : 459u));
    uint8_t pins=0u;
    for(unsigned port=0u;port<2u;++port){
        unsigned bit=samples<16u ? (standard_packet[port]>>samples)&1u
                                 : (extended_packet[port]>>(31u-samples))&1u;
        if(!bit)pins|=(uint8_t)(1u<<port);
    }
    ++samples;
    return pins;
}
#define JOYPAD_IN_PORT read_data()
static void SoftReset(void) { ++resets; }
#include "radio_controller_read.h"

static void prepare(void)
{
    elapsed = last_rise = low_start = latch_rise = latch_fall = 0u;
    samples = resets = clock_reads = uart_reads = dispatches = audio_calls = 0u;
    output = observed_output = queued_pos = 0u;
    controller_bus_busy = 1u;
    controller_audio_decoded=0u;
    queued_count = 80u;
    for(unsigned i = 0; i < queued_count; ++i) queued[i] = (uint8_t)i;
    ur_room_parser_init(&room_parser, message, NULL);
    room_parser.logged_in = 1u;
    room_parser.frame_state = ROOM_WAIT_PAYLOAD;
    room_parser.frame_len = 80u;
}
static void check(uint16_t standard,uint16_t extended,uint16_t standard2,uint16_t extended2)
{
    prepare();
    standard_packet[0]=standard;extended_packet[0]=extended;
    standard_packet[1]=standard2;extended_packet[1]=extended2;
    uint16_t low[2],high[2];
    radio_read_standard(low);
    assert(low[0]==standard && low[1]==standard2 && samples==16u);
    radio_read_mouse_extended(high);
    assert(high[0]==extended && high[1]==extended2);
    assert(samples==32u && output==_BV(JOYPAD_CLOCK_PIN));
    assert(uart_reads==79u && queued_pos==79u && room_parser.frame_pos==79u);
    assert(audio_calls==34u);
    assert(!memcmp(room_parser.frame_payload,queued,79u) && !dispatches);
    if(!work_cycles && !interrupt_cycles)assert(elapsed<14318u);
    assert(resets==(standard==15u || standard2==15u));
    controller_bus_busy=0u;
}
static void check_dispatch_deferred(void)
{
    prepare();output=_BV(JOYPAD_CLOCK_PIN);
    bootstrap_owns_uart=1u;
    radio_controller_idle();
    assert(!uart_reads && !queued_pos);
    bootstrap_owns_uart=0u;
    prepare(); output = _BV(JOYPAD_CLOCK_PIN);
    room_parser.logged_in = 0u;
    radio_controller_idle();
    assert(!uart_reads && !room_parser.login_pos);
    room_parser.logged_in = 1u; room_parser.frame_state = ROOM_WAIT_LEN;
    queued[0] = 0u; /* Empty messages dispatch from their length byte. */
    radio_controller_idle();
    assert(!uart_reads && !queued_pos);
    controller_bus_busy = 0u;
    ur_room_parser_feed(&room_parser, queued[queued_pos++]);
    assert(dispatches == 1u);

    prepare(); output = _BV(JOYPAD_CLOCK_PIN);
    room_parser.frame_len = 2u;
    radio_controller_idle();
    assert(queued_pos == 1u && room_parser.frame_pos == 1u);
    radio_controller_idle();
    assert(queued_pos == 1u && !dispatches);
    controller_bus_busy = 0u;
    ur_room_parser_feed(&room_parser, queued[queued_pos++]);
    assert(dispatches == 1u && room_parser.frame_state == ROOM_WAIT_TAG);
}
int main(void)
{
    const unsigned costs[] = {0u, 80u, 260u, 900u};
    for(unsigned i = 0; i < sizeof(costs) / sizeof(costs[0]); ++i){
        work_cycles = costs[i]; interrupt_cycles = i ? 1027u : 0u;
        check(0x8000u,0u,0u,0u);check(0x8300u,0x81ffu,0x8000u,0x027fu);
        check(0x0100u,0x7f01u,0x0100u,0x7f01u);check(15u,0u,0u,0u);check(0u,0u,15u,0u);
        for(unsigned bit = 0; bit < 16; ++bit)
            check((uint16_t)(1u<<bit),(uint16_t)(1u<<bit),
                  (uint16_t)~(1u<<bit),(uint16_t)~(1u<<bit));
    }
    prepare();standard_packet[0]=0x8000u;standard_packet[1]=0x8300u;
    extended_packet[0]=0x0181u;extended_packet[1]=0x827fu;
    uint16_t lo[2],hi[2];radio_read_controllers(lo,hi);
    assert(samples==32u && lo[1]==0x8300u && hi[1]==0x827fu);
    controller_bus_busy=0u;
    check_dispatch_deferred();
    prepare();output=_BV(JOYPAD_CLOCK_PIN);room_parser.frame_state=ROOM_WAIT_TAG;
    const uint8_t audio_frames[]={0xf1,6,'A',1,1,128,2,1,0xf1,6,'A',1,1,128,2,1};
    memcpy(queued,audio_frames,sizeof(audio_frames));queued_count=sizeof(audio_frames);
    radio_controller_idle();assert(dispatches==1 && controller_audio_decoded);
    radio_controller_idle();assert(dispatches==1 && queued_pos==15);
    controller_bus_busy=0;
    ur_room_parser_feed(&room_parser,queued[queued_pos++]);assert(dispatches==2);

    /* Two PCM spectrum wrappers complete during one mouse transaction.
     * The following settings message must still wait for the main pump. */
    prepare();room_parser.frame_state=ROOM_WAIT_TAG;
    const uint8_t raw_with_spectrum[]={0xf1,15,'X',1,2,3,4,5,6,7,8,'A',1,0x88,0,0,128};
    memcpy(queued,raw_with_spectrum,sizeof(raw_with_spectrum));
    memcpy(queued+sizeof(raw_with_spectrum),raw_with_spectrum,sizeof(raw_with_spectrum));
    queued[sizeof(raw_with_spectrum)*2]=0xf1;queued[sizeof(raw_with_spectrum)*2+1]=2;
    queued[sizeof(raw_with_spectrum)*2+2]='P';queued[sizeof(raw_with_spectrum)*2+3]=0;
    queued_count=sizeof(raw_with_spectrum)*2+4;
    radio_read_controllers(lo,hi);
    assert(samples==32 && dispatches==2 && queued_pos==queued_count-1);
    assert(controller_audio_decoded && room_parser.frame_payload[0]=='P');
    controller_bus_busy=0;ur_room_parser_feed(&room_parser,queued[queued_pos++]);
    assert(dispatches==3);
    /* A completed bounded batch is frame progress even while RX remains.
     * Waiting for a completely empty ring needlessly blanks healthy fields. */
    prepare();output=_BV(JOYPAD_CLOCK_PIN);memset(queued,0,sizeof queued);queued_count=32;
    unsigned before=frame_publications;radio_controller_idle();
    assert(queued_pos==8 && frame_publications==before+1);
    puts("PASS: cooperative Hyperkin waits, byte gaps, UART progress, timer wraps, interrupted waits, bounded audio work and deferred UI dispatch");
    return 0;
}
