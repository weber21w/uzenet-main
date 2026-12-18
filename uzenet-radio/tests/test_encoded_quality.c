#ifndef RADIO_SERVER_SOURCE
#define RADIO_SERVER_SOURCE "../uzenet-radio-server.c"
#endif
#define main radio_daemon_main
#include RADIO_SERVER_SOURCE
#undef main
#include <assert.h>
static radio_session_t *session(void){
    radio_session_t *s=find_session_locked(7,1);
    s->client_features=UZENET_RADIO_FEATURE_ALL;s->high_depth_link=7;
    s->quality_auto=1;s->quality_bits=1;s->quality_policy=UZENET_RADIO_POLICY_BALANCED;
    s->quality_good_reports=s->quality_cooldown=s->feedback_valid=0;
    s->client_underruns=s->client_drops=0;s->audio_sent_total=s->audio_received_total=0;
    return s;
}
static void feedback(uint32_t level,uint32_t capacity,uint16_t underruns){
    uint8_t p[16]={'B'};
    for(unsigned i=0;i<3;i++){p[1+i]=(uint8_t)(level>>(8*i));p[4+i]=(uint8_t)(capacity>>(8*i));}
    p[7]=(uint8_t)underruns;p[8]=(uint8_t)(underruns>>8);p[11]=1;
    handle_buffer_report(7,p,sizeof p);
}
int main(void){
    radio_session_t *s=session();
    /* The captured player had150k samples resident out of230k capacity.
     * Repeated reports do not make that depleted reserve nearly full. */
    for(unsigned n=0;n<300;n++)feedback(150000,230016,0);
    assert(s->quality_bits==1);
    /* Low-depth compression can retain much more audio in the same128KiB.
     * Four seconds buffered is still not a full seventeen-second ring. */
    s=session();for(unsigned n=0;n<300;n++)feedback(200000,800000,0);
    assert(s->quality_bits==1);
    /* Sustained actual near-full reserve still promotes all the way to4. */
    s=session();for(unsigned n=0;n<240;n++)feedback(215000,230016,0);
    assert(s->quality_bits==4);
    /* Over 2s of audio left (160000 = 3.4s) is not a reason to step down. */
    s->quality_cooldown=0;
    for(unsigned n=0;n<200;n++)feedback(160000,230016,0);
    assert(s->quality_bits==4);
    /* Below 2s (90000 = 1.9s) steps down one depth, then waits 45 reports
     * (3s at15Hz) to see whether the lower depth catches up. */
    feedback(90000,230016,0);assert(s->quality_bits==3 && s->quality_cooldown==45);
    for(unsigned n=0;n<45;n++){feedback(90000,230016,0);assert(s->quality_bits==3);}
    feedback(90000,230016,0);assert(s->quality_bits==2);
    /* Under 1s left (40000 = 0.85s) still drops to 1-bit at once, even
     * during the wait. */
    feedback(40000,230016,0);assert(s->quality_bits==1);
    /* Healthy reports during the wait still count toward promotion. */
    s=session();s->quality_bits=2;s->quality_cooldown=45;
    for(unsigned n=0;n<46;n++)feedback(215000,230016,0);
    assert(s->quality_bits==3);
    /* Per-report jitter in a healthy-but-not-full reserve does not demote. */
    s=session();s->quality_bits=4;
    for(unsigned n=0;n<300;n++)feedback(n&1?180000:150000,230016,0);
    assert(s->quality_bits==4);
    /* Real starvation still overrides a large reported capacity. */
    s=session();s->quality_bits=4;feedback(500000,800000,0);feedback(500000,800000,1);
    assert(s->quality_bits==1);
    /* Legacy raw-PCM clients keep their established capped thresholds. */
    s=session();s->high_depth_link=0;
    for(unsigned n=0;n<100;n++)feedback(48000,800000,0);
    assert(s->quality_bits==4);
    puts("PASS: actual Native47 feedback uses encoded capacity, preserves slow promotion, demotes by seconds left with a 3s settle; legacy PCM thresholds unchanged");
}
