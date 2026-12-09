#ifndef UZENET_RADIO_SPECTRUM_H
#define UZENET_RADIO_SPECTRUM_H
#include <stdint.h>
#include <math.h>
#include <string.h>
#define UR_SPECTRUM_N 1024u
typedef struct { float samples[UR_SPECTRUM_N]; unsigned pos, count, elapsed; } ur_spectrum_t;
static inline unsigned ur_spectrum_rate(unsigned requested, unsigned bits)
{
    unsigned cap = bits >= 4 ? 60 : bits == 3 ? 30 : bits == 2 ? 15 : 5;
    return requested < cap ? requested : cap;
}
static inline void ur_spectrum_feed(ur_spectrum_t *s, const uint8_t *pcm, unsigned count)
{
    for(unsigned i=0;i<count;i++){
        s->samples[s->pos]=(pcm[i]-128)/128.0f;
        s->pos=(s->pos+1)&1023;
        if(s->count<1024)++s->count;
    }
    s->elapsed+=count;
}
/* 16-band clients retain their 512-sample window and original boundaries.
 * 32-band clients use a 1024-sample FFT for real additional frequency detail. */
static inline void ur_spectrum_levels_bands(const ur_spectrum_t *s, uint8_t *packed, unsigned wide)
{
    static const unsigned edge16[17]={1,2,3,4,6,8,11,16,23,32,45,64,90,128,181,224,256};
    static const unsigned edge32[33]={1,2,3,4,5,6,7,8,9,10,12,15,18,22,27,33,40,
        49,60,73,89,109,133,162,198,241,294,358,397,432,464,489,512};
    unsigned n=wide?1024u:512u,bands=wide?32u:16u;
    const unsigned *edge=wide?edge32:edge16;
    float re[1024],im[1024]={0};
    for(unsigned i=0;i<n;i++)re[i]=s->samples[(s->pos+1024u-n+i)&1023u]*(0.5f-0.5f*cosf(6.28318530718f*i/(n-1u)));
    for(unsigned i=1,j=0;i<n;i++){
        unsigned bit=n/2u;for(;j&bit;bit>>=1)j^=bit;j^=bit;
        if(i<j){float t=re[i];re[i]=re[j];re[j]=t;}
    }
    for(unsigned len=2;len<=n;len<<=1){
        float ar=cosf(-6.28318530718f/len),ai=sinf(-6.28318530718f/len);
        for(unsigned i=0;i<n;i+=len){float wr=1,wi=0;
            for(unsigned j=0;j<len/2;j++){
                unsigned u=i+j,v=u+len/2;
                float vr=re[v]*wr-im[v]*wi,vi=re[v]*wi+im[v]*wr;
                re[v]=re[u]-vr;im[v]=im[u]-vi;re[u]+=vr;im[u]+=vi;
                float t=wr*ar-wi*ai;wi=wr*ai+wi*ar;wr=t;
            }
        }
    }
    memset(packed,0,bands/2u);
    for(unsigned b=0;b<bands;b++){
        float power=0;for(unsigned k=edge[b];k<edge[b+1];k++)power+=re[k]*re[k]+im[k]*im[k];
        int q=(int)((10*log10f(power/((float)n*n)+1e-12f)+66)/4);
        if(q<0)q=0;
        if(q>15)q=15;
        packed[b/2]|=(uint8_t)(q<<((b&1)*4));
    }
}
static inline void ur_spectrum_levels(const ur_spectrum_t *s, uint8_t packed[8])
{ ur_spectrum_levels_bands(s,packed,0u); }
#endif
