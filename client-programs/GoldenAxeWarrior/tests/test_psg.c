#include "audio/sms_psg.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Independent one-divider-tick oracle for the batched sample generator.
 * It verifies phase/count conservation, including multiple edges per sample. */
static void shift(SmsPsg *p) {
    unsigned bit=(p->lfsr & 1) ^ ((p->noise & 4) ? ((p->lfsr >> 3)&1) : 0);
    p->lfsr=(p->lfsr>>1)|(bit<<15);
}
static void tick(SmsPsg *p) {
    unsigned c;
    for(c=0;c<3;++c) {
        if (--p->remaining[c]==0) {
            p->remaining[c]=p->period[c] ? p->period[c] : 1;
            p->level[c]^=1;
            if(c==2 && (p->noise&3)==3 && p->level[c]) shift(p);
        }
    }
    if((p->noise&3)!=3 && --p->noise_remaining==0) {
        p->noise_remaining=32<<(p->noise&3);
        shift(p);
    }
}
int main(void) {
    SmsPsg p,q;
    unsigned mode, period, sample, i, ticks, phase;
    const unsigned periods[]={0,1,2,3,7,8,15,16,254,1023};
    sms_psg_reset(&p);
    for(i=0;i<1000;++i) assert(sms_psg_sample(&p)==128);
    sms_psg_write(&p,0x85); sms_psg_write(&p,0x2a);
    assert(p.period[0]==0x2a5);
    sms_psg_write(&p,0x8f); assert(p.period[0]==0x2af);
    sms_psg_write(&p,0xb3); sms_psg_write(&p,0x0a);
    assert(p.attenuation[1]==10);
    sms_psg_write(&p,0xe7); p.lfsr=0x1234; sms_psg_write(&p,0x07);
    assert(p.lfsr==0x8000 && p.noise==7);
    for(mode=0;mode<8;++mode) for(period=0;period<10;++period) {
        sms_psg_reset(&p); p.noise=mode;
        for(i=0;i<3;++i) p.period[i]=periods[period];
        memset(p.attenuation,0,4);
        q=p; phase=0;
        for(sample=0;sample<4096;++sample) {
            unsigned value=sms_psg_sample(&p);
            assert(value>=4 && value<=252);
            phase+=455; ticks=phase/32; phase%=32;
            while(ticks--) tick(&q);
            assert(p.lfsr==q.lfsr);
            assert(p.noise_remaining==q.noise_remaining);
            for(i=0;i<3;++i) {
                assert(p.remaining[i]==q.remaining[i]);
                assert(p.level[i]==q.level[i]);
            }
        }
    }
    /* Periodic Sega noise rotates a single bit through all sixteen stages. */
    sms_psg_reset(&p);
    for(i=0;i<16;++i) { assert(p.lfsr==(0x8000u>>i)); shift(&p); }
    assert(p.lfsr==0x8000);
    puts("PASS PSG writes, reset, silence, range, and 327680 samples vs tick oracle");
    return 0;
}
