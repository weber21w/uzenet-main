#include "JnbLink.h"

#if JNB_LINK_CABLE

#define JNB_LINK_BAUD 9600UL
#define JNB_LINK_UBRR ((F_CPU / (16UL * JNB_LINK_BAUD)) - 1UL)

static u8 local_history[JNB_LINK_HISTORY];
static u8 remote_history[JNB_LINK_HISTORY];
static u8 local_valid;
static u8 remote_valid;
static u16 sim_frame;
static u16 capture_frame;
static u8 stable_fields;
static u8 repair_pending;
static u8 repair_word;

#ifdef JNB_HOST_TEST
#define JNB_HOST_RX_SIZE 64u
#define JNB_HOST_TX_SIZE 256u
static u8 host_rx[JNB_HOST_RX_SIZE];
static u8 host_rx_r, host_rx_w;
static u8 host_tx[JNB_HOST_TX_SIZE];
static u16 host_tx_count;

static u8 link_rx(u8 *value)
{
    if(host_rx_r == host_rx_w) return 0u;
    *value = host_rx[host_rx_r++ & (JNB_HOST_RX_SIZE - 1u)];
    return 1u;
}

static void link_tx(u8 value)
{
    if(host_tx_count < JNB_HOST_TX_SIZE)
        host_tx[host_tx_count] = value;
    ++host_tx_count;
}

void JnbLink_HostInject(u8 value)
{
    host_rx[host_rx_w++ & (JNB_HOST_RX_SIZE - 1u)] = value;
}

void JnbLink_HostResetTx(void) { host_tx_count = 0u; }
u16 JnbLink_HostTxCount(void) { return host_tx_count; }
u8 JnbLink_HostTxAt(u16 index) { return index < host_tx_count && index < JNB_HOST_TX_SIZE ? host_tx[index] : 0u; }
u16 JnbLink_HostSimFrame(void) { return sim_frame; }
u16 JnbLink_HostCaptureFrame(void) { return capture_frame; }
#else
static u8 link_rx(u8 *value)
{
    if(!(UCSR0A & _BV(RXC0))) return 0u;
    *value = UDR0;
    return 1u;
}

static void link_tx(u8 value)
{
    if(UCSR0A & _BV(UDRE0)) UDR0 = value;
}
#endif

static u8 compact_input(u16 pad)
{
    u8 v = 0u;
    if(pad & BTN_LEFT)  v |= JNB_LINK_IN_LEFT;
    if(pad & BTN_RIGHT) v |= JNB_LINK_IN_RIGHT;
    if(pad & BTN_UP)    v |= JNB_LINK_IN_JUMP;
    return v;
}

static u16 expand_input(u8 v)
{
    u16 pad = 0u;
    if(v & JNB_LINK_IN_LEFT)  pad |= BTN_LEFT;
    if(v & JNB_LINK_IN_RIGHT) pad |= BTN_RIGHT;
    if(v & JNB_LINK_IN_JUMP)  pad |= BTN_UP;
    return pad;
}

static u8 make_word(u16 frame, u8 input)
{
    return (u8)(JNB_LINK_WIRE_MARKER | ((u8)(frame & 7u) << 3) | (input & 7u));
}

static s8 frame_delta(u8 tag)
{
    u8 d = (u8)((tag - (u8)sim_frame) & 7u);
    return (d >= 4u) ? (s8)(d - 8u) : (s8)d;
}

static void poll_rx(void)
{
    u8 value;
    while(link_rx(&value)){
        u8 tag, bit;
        s8 delta;
        if((value & JNB_LINK_WIRE_MASK) != JNB_LINK_WIRE_MARKER)
            continue;
        tag = (u8)((value >> 3) & 7u);
        bit = (u8)(1u << tag);
        delta = frame_delta(tag);
        if(delta >= 0){
            remote_history[tag] = (u8)(value & 7u);
            remote_valid |= bit;
        }else if(local_valid & bit){
            /* An old duplicate is an implicit NACK for the same tick. */
            repair_word = local_history[tag];
            repair_pending = 1u;
        }
    }
}

void JnbLink_Init(void)
{
    u8 i;
    for(i = 0u; i < JNB_LINK_HISTORY; ++i){
        local_history[i] = 0u;
        remote_history[i] = 0u;
    }
    local_valid = remote_valid = 0u;
    sim_frame = capture_frame = 0u;
    stable_fields = repair_pending = repair_word = 0u;
#ifdef JNB_HOST_TEST
    host_rx_r = host_rx_w = 0u;
    host_tx_count = 0u;
#else
    /* UzeLink owns the UART. Keep an attached ESP8266 off the bus. */
    PORTD &= (u8)~_BV(PD3);
    DDRD |= _BV(PD3);
    UBRR0H = (u8)((u16)JNB_LINK_UBRR >> 8);
    UBRR0L = (u8)JNB_LINK_UBRR;
    UCSR0A = 0u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    while(UCSR0A & _BV(RXC0)) (void)UDR0;
#endif
}

u8 JnbLink_Field(u16 rawPad, u16 *p0Pad, u16 *p1Pad)
{
    u8 slot, bit, lead, remote_ready, skip_capture = 0u;
    u8 local_input, remote_input;

    poll_rx();
    slot = (u8)sim_frame & 7u;
    bit = (u8)(1u << slot);
    lead = (u8)(capture_frame - sim_frame);
    remote_ready = (remote_valid & bit) != 0u;

    /* If the peer has been arriving early for several ticks, hold one local
     * sample. Physics still advances once, so one accumulated lag field is
     * paid back without ever running two physics updates in one video frame. */
    if(remote_ready && lead > 1u){
        if(++stable_fields >= JNB_LINK_STABLE_TICKS){
            stable_fields = 0u;
            skip_capture = 1u;
        }
    }else{
        stable_fields = 0u;
    }

    /* Exactly one UART byte is emitted per video field. A requested repair has
     * priority. If the adaptive history is full while blocked, resend the
     * current tick; otherwise capture and send one fresh future input. */
    if(repair_pending){
        link_tx(repair_word);
        repair_pending = 0u;
        skip_capture = 1u;
    }else if(!remote_ready && lead >= JNB_LINK_MAX_LEAD){
        if(local_valid & bit) link_tx(local_history[slot]);
        skip_capture = 1u;
    }else if(!skip_capture && lead < JNB_LINK_MAX_LEAD){
        u8 tag = (u8)capture_frame & 7u;
        u8 word = make_word(capture_frame, compact_input(rawPad));
        local_history[tag] = word;
        local_valid |= (u8)(1u << tag);
        ++capture_frame;
        link_tx(word);
    }

    if(!(local_valid & bit) || !(remote_valid & bit))
        return 0u;

    local_input = (u8)(local_history[slot] & 7u);
    remote_input = remote_history[slot];
    remote_valid &= (u8)~bit;
    ++sim_frame;

#if JNB_LINK_ROLE == 0
    *p0Pad = expand_input(local_input);
    *p1Pad = expand_input(remote_input);
#else
    *p0Pad = expand_input(remote_input);
    *p1Pad = expand_input(local_input);
#endif
    return 1u;
}

u8 JnbLink_LagFields(void)
{
    u8 lead = (u8)(capture_frame - sim_frame);
    return lead > 0u ? (u8)(lead - 1u) : 0u;
}

#else

void JnbLink_Init(void) {}
u8 JnbLink_Field(u16 rawPad, u16 *p0Pad, u16 *p1Pad)
{
    (void)rawPad; (void)p0Pad; (void)p1Pad;
    return 0u;
}
u8 JnbLink_LagFields(void) { return 0u; }

#endif
