#include <assert.h>
#include <stdio.h>
#include "../Sound.c"
static void decode_all(void){
    static const int sizes[16]={1,2,3,4,5,6,8,10,12,16,20,26,33,42,52,64};
    static const int adjust[8]={-1,-1,-1,-1,2,4,6,8};
    for(unsigned id=0;id<SFX_COUNT;id++){
        Sound_Reset();Sound_Emit(id);assert(qp_audio_head==0 && !qp_audio_expected);
        Sound_Field();unsigned n=pgm_read_word(sfx_lengths+id)*2;int sample=0,index=0;
        for(unsigned i=0;i<n;i++){
            if(i%262==0)Sound_Field();
            unsigned b=sfx_samples[id][i/2],c=i&1?b>>4:b&15;
            int d=(2*(int)(c&7)+1)*sizes[index]/8;
            sample+=(c&8)?-d:d;if(sample>127)sample=127;if(sample< -128)sample=-128;
            index+=adjust[c&7];if(index<0)index=0;if(index>15)index=15;
            assert(Sound_TestSample()==sample+128);
        }
        assert(!left && !half && qp_audio_head==qp_audio_tail && !qp_audio_expected);
        for(unsigned i=0;i<600;i++)assert(Sound_TestSample()==128);
        assert(!qp_audio_underruns && sample>=-1 && sample<=1);
    }
}
static void priorities(void){
    Sound_Reset();Sound_Emit(SFX_WINNER);Sound_Field();
    uint16_t head=qp_audio_head,remaining=left;
    Sound_Emit(SFX_WALL);assert(left==remaining && qp_audio_head==head);
    uint8_t seq=sound_event_serial,id=sound_event_id;
    Sound_Remote(SFX_WINNER);assert(sound_event_serial==seq && sound_event_id==id);
    assert(qp_audio_head==0 && priming && left==2048-16);
    Sound_Remote(255);assert(sound_event_serial==seq);
    Sound_Reset();assert(!qp_audio_head && !qp_audio_expected && sound_event_id==255);
}
int main(void){decode_all();priorities();puts("PASS ADPCM: all six effects match scalar decoding sample-for-sample, ring wraps/refills, neutral tails, priority preemption and remote no-echo");}
