#define JNB_HOST_TEST 1
#define JNB_LINK_CABLE 1
#ifndef JNB_LINK_ROLE
#define JNB_LINK_ROLE 0
#endif
#include "../JnbLink.c"
#include <stdio.h>

static int fail(int n, const char *s){ fprintf(stderr,"FAIL %d: %s\n",n,s); return n; }
static u8 wire(u16 tick,u8 in){ return (u8)(0x80u | ((tick & 7u) << 3) | (in & 7u)); }

int main(void)
{
    u8 p0=0,p1=0;
    int n;
    if(compact_input(BTN_B)!=JNB_LINK_IN_JUMP) return fail(40,"BTN_B uses existing jump wire bit");

    JnbLink_Init();
    if(JnbLink_Field(BTN_LEFT,&p0,&p1)) return fail(1,"tick 0 advanced without peer");
    if(JnbLink_HostTxCount()!=1u) return fail(2,"one byte per initial field");
    if((JnbLink_HostTxAt(0)&0xc0u)!=0x80u) return fail(3,"wire marker");
    if((JnbLink_HostTxAt(0)&7u)!=JNB_LINK_IN_LEFT) return fail(4,"wire input compression");

    JnbLink_HostInject(wire(0u,JNB_LINK_IN_RIGHT));
    if(!JnbLink_Field(BTN_UP,&p0,&p1)) return fail(5,"tick 0 did not release");
#if JNB_LINK_ROLE == 0
    if(p0!=BTN_LEFT || p1!=BTN_RIGHT) return fail(6,"P1 role mapping");
#else
    if(p0!=BTN_RIGHT || p1!=BTN_LEFT) return fail(6,"P2 role mapping");
#endif
    if(JnbLink_HostSimFrame()!=1u || JnbLink_LagFields()!=0u) return fail(7,"normal one-field lead");

    /* Delay remote tick 1 by two extra fields. Local sampling must continue,
       automatically building two fields of additional cushion. */
    (void)JnbLink_Field(BTN_UP,&p0,&p1);
    (void)JnbLink_Field(BTN_UP,&p0,&p1);
    JnbLink_HostInject(wire(1u,JNB_LINK_IN_JUMP));
    if(!JnbLink_Field(BTN_UP,&p0,&p1)) return fail(8,"delayed tick 1 did not release");
    if(JnbLink_LagFields()!=2u) return fail(9,"adaptive lag did not grow by two fields");

    /* Early-arriving stable traffic should gradually pay the cushion back by
       holding capture, never by executing two physics ticks in one field. */
    for(n=0;n<20;n++){
        u16 tick=JnbLink_HostSimFrame();
        JnbLink_HostInject(wire(tick,JNB_LINK_IN_RIGHT));
        if(!JnbLink_Field(BTN_LEFT,&p0,&p1)) return fail(10,"stable recovery tick blocked");
    }
    if(JnbLink_LagFields()!=0u) return fail(11,"stable link did not claw lag back to baseline");

    /* Fill to the four-frame lead cap with a missing current peer tick. Once
       full, the only byte sent is an ordinary duplicate of the blocked tick. */
    JnbLink_Init();
    JnbLink_HostResetTx();
    (void)JnbLink_Field(BTN_LEFT,&p0,&p1); /* cap 1 */
    (void)JnbLink_Field(BTN_RIGHT,&p0,&p1); /* cap 2 */
    (void)JnbLink_Field(BTN_UP,&p0,&p1); /* cap 3 */
    (void)JnbLink_Field(BTN_LEFT|BTN_UP,&p0,&p1); /* cap 4 */
    JnbLink_HostResetTx();
    (void)JnbLink_Field(0u,&p0,&p1); /* full: repair current tick 0 */
    if(JnbLink_HostTxCount()!=1u || ((JnbLink_HostTxAt(0)>>3)&7u)!=0u)
        return fail(12,"blocked tick repair is one ordinary byte");

    /* A stale duplicate is an implicit NACK. Answer with our stored byte for
       that tick, with no ACK/NACK packet format at all. */
    JnbLink_Init();
    JnbLink_HostInject(wire(0u,JNB_LINK_IN_RIGHT));
    if(!JnbLink_Field(BTN_LEFT,&p0,&p1)) return fail(13,"setup tick 0");
    JnbLink_HostResetTx();
    JnbLink_HostInject(wire(0u,JNB_LINK_IN_RIGHT)); /* stale after sim->1 */
    (void)JnbLink_Field(BTN_UP,&p0,&p1);
    if(JnbLink_HostTxCount()!=1u || ((JnbLink_HostTxAt(0)>>3)&7u)!=0u ||
       (JnbLink_HostTxAt(0)&7u)!=JNB_LINK_IN_LEFT)
        return fail(14,"implicit stale-word repair");

    /* Non-gameplay bytes are ignored by the fixed 10xxxxxx marker. */
    JnbLink_Init();
    JnbLink_HostInject(0x7fu);
    if(JnbLink_Field(BTN_LEFT,&p0,&p1)) return fail(15,"invalid byte released simulation");

    /* The kernel TX ring can be temporarily full (especially once UzeNet shares
       the UART). Back-pressure must not consume a capture tick or lose input. */
    JnbLink_Init();
    JnbLink_HostInject(wire(0u,JNB_LINK_IN_RIGHT));
    JnbLink_HostSetTxBlocked(1u);
    if(JnbLink_Field(BTN_LEFT,&p0,&p1)) return fail(16,"TX-full field advanced without queued local input");
    if(JnbLink_HostCaptureFrame()!=0u || JnbLink_HostTxCount()!=0u)
        return fail(17,"TX-full field consumed capture tick");
    JnbLink_HostSetTxBlocked(0u);
    if(!JnbLink_Field(BTN_LEFT,&p0,&p1)) return fail(18,"TX recovery did not release buffered peer tick");
    if(JnbLink_HostCaptureFrame()!=1u || JnbLink_HostTxCount()!=1u)
        return fail(19,"TX recovery failed to queue exactly one input byte");

    /* Pass 04 stores absolute capture/simulation clocks in u8 rather than u16.
       Exercise a full wrap to prove the modulo-8 wire/history logic is unchanged. */
    JnbLink_Init();
    for(n=0;n<300;n++){
        JnbLink_HostInject(wire((u16)n,JNB_LINK_IN_RIGHT));
        if(!JnbLink_Field(BTN_LEFT,&p0,&p1)) return fail(20,"u8 frame wrap blocked");
    }
    if(JnbLink_HostSimFrame() != (u16)(300u & 0xffu) ||
       JnbLink_HostCaptureFrame() != (u16)(300u & 0xffu))
        return fail(21,"u8 frame wrap counters");

    printf("JumpnBump tiny adaptive link role %d: PASS\n",JNB_LINK_ROLE);
    return 0;
}
