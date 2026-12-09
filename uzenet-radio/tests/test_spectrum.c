#include <assert.h>
#include <stdio.h>
#include "../uzenet-radio-spectrum.h"
int main(void)
{
    ur_spectrum_t s={0};uint8_t pcm[512],bands[8];
    assert(ur_spectrum_rate(60,4)==60 && ur_spectrum_rate(60,3)==30);
    assert(ur_spectrum_rate(60,2)==15 && ur_spectrum_rate(60,1)==5);
    assert(ur_spectrum_rate(10,4)==10 && ur_spectrum_rate(0,4)==0);
    memset(pcm,128,sizeof(pcm));ur_spectrum_feed(&s,pcm,512);
    ur_spectrum_levels(&s,bands);
    for(unsigned i=0;i<8;i++)assert(!bands[i]);
    /* Bin 20 is in band 7. A pure tone must peak there, including ring wrap. */
    for(unsigned i=0;i<512;i++)pcm[i]=(uint8_t)(128+100*sin(6.28318530718*20*i/512));
    ur_spectrum_feed(&s,pcm,123);ur_spectrum_feed(&s,pcm+123,389);
    ur_spectrum_levels(&s,bands);
    unsigned peak=0;for(unsigned i=1;i<16;i++)
        if(((bands[i/2]>>((i&1)*4))&15)>((bands[peak/2]>>((peak&1)*4))&15))peak=i;
    assert(peak==7);
    /* Independent sinusoid in every new band: all 32 must be real FFT bins. */
    const unsigned edge[33]={1,2,3,4,5,6,7,8,9,10,12,15,18,22,27,33,40,
        49,60,73,89,109,133,162,198,241,294,358,397,432,464,489,512};
    uint8_t wide[16],wave[1024];
    memset(wave,128,sizeof(wave));memset(&s,0,sizeof(s));
    ur_spectrum_feed(&s,wave,1024);ur_spectrum_levels_bands(&s,wide,1);
    for(unsigned i=0;i<16;i++)assert(!wide[i]);
    for(unsigned band=0;band<32;++band){
        unsigned bin=(edge[band]+edge[band+1]-1)/2;
        for(unsigned i=0;i<1024;++i)wave[i]=(uint8_t)(128+70*sin(6.28318530718*bin*i/1024));
        ur_spectrum_feed(&s,wave,333);ur_spectrum_feed(&s,wave+333,691);
        ur_spectrum_levels_bands(&s,wide,1);
        unsigned peak=0;
        for(unsigned i=1;i<32;++i)if(((wide[i/2]>>((i&1)*4))&15)>((wide[peak/2]>>((peak&1)*4))&15))peak=i;
        assert(peak==band);
    }
    puts("PASS: legacy spectrum plus all 32 real frequency bands, silence and FFT ring wrap");
}
