/* GB register frontend for frame-timed raw writes. Hardware frame-sequencer
 * functions are implemented; sub-frame writes, analog DAC/filter quirks and
 * envelope 'zombie' writes are outside this first backend's accuracy scope. */
#include "registers.h"
#include "audio.h"
#include <string.h>
uint8_t GbRegisters[48];
uint8_t GbAudioOverrideMask;
static uint16_t length[4],sweep_shadow;
static uint8_t active,volume[4],envelope[4],env_running,sequencer,sweep_timer,sweep_enabled;
static uint8_t dirty,noise_trigger,wave_trigger;
#define R(n) GbRegisters[(n)-0x10]
static uint8_t base(uint8_t ch){ return ch==3?0x1F:0x10+ch*5; }
static uint8_t dac(uint8_t ch){return ch==2 ? R(0x1A)&128 : R(base(ch)+2)&0xF8;}
static uint16_t frequency(uint8_t ch){uint8_t b=base(ch);return R(b+3)|((uint16_t)(R(b+4)&7)<<8);}
static void sweep(void){
    uint8_t shift=R(0x10)&7;
    uint16_t delta=sweep_shadow>>shift;
    uint16_t next=(R(0x10)&8)?sweep_shadow-delta:sweep_shadow+delta;
    if(next>2047){active&=~1;dirty|=1;return;}
    if(shift){
        sweep_shadow=next;R(0x13)=next;R(0x14)=(R(0x14)&0xF8)|(next>>8);dirty|=1;
        delta=next>>shift;
        if(!(R(0x10)&8) && next+delta>2047)active&=~1;
    }
}
void GbRegistersReset(void){
    GbAudioOverrideMask=0;
    memset(GbRegisters,0,sizeof GbRegisters);memset(length,0,sizeof length);
    memset(volume,0,sizeof volume);memset(envelope,0,sizeof envelope);
    active=env_running=sequencer=sweep_timer=sweep_enabled=0;
    dirty=15;noise_trigger=wave_trigger=0;GbAudioReset();
}
void GbRegisterWrite(uint8_t reg,uint8_t value){
    if(reg<0x10 || reg>0x3F)return;
    if(reg==0x26){
        if(!(value&128)){
            uint8_t wave[16];memcpy(wave,GbRegisters+32,16);
            GbRegistersReset();memcpy(GbRegisters+32,wave,16);
        }
        R(0x26)=value&128;return;
    }
    if(reg>=0x30){R(reg)=value;dirty|=4;return;}
    if(!(R(0x26)&128) || reg>0x25 || reg==0x15 || reg==0x1F)return;
    R(reg)=value;
    if(reg>=0x24){dirty=15;return;}
    uint8_t ch=reg>=0x20?3:reg>=0x1A?2:reg>=0x16?1:0;
    uint8_t b=base(ch);dirty|=1<<ch;
    if(reg==b+1)length[ch]=ch==2 ? 256-value : 64-(value&63);
    if(!dac(ch))active&=~(1<<ch);
    if(reg==b+4 && (value&128)){
        if(dac(ch))active|=1<<ch;
        if(!length[ch])length[ch]=ch==2?256:64;
        if(ch!=2){
            volume[ch]=R(b+2)>>4;envelope[ch]=R(b+2)&7;
            env_running|=1<<ch;
        }
        if(ch==0){
            sweep_shadow=frequency(0);sweep_timer=(R(0x10)>>4)&7;
            if(!sweep_timer)sweep_timer=8;
            sweep_enabled=(R(0x10)&0x77)!=0;
            if((R(0x10)&7) && !(R(0x10)&8) && sweep_shadow+(sweep_shadow>>(R(0x10)&7))>2047)active&=~1;
        }
        if(ch==2)wave_trigger=1;
        if(ch==3)noise_trigger=1;
    }
}
void GbRegistersTick512(void){
    if(!(R(0x26)&128))return;
    if(!(sequencer&1))for(uint8_t ch=0;ch<4;ch++)
        if((R(base(ch)+4)&64) && length[ch] && !--length[ch]){active&=~(1<<ch);dirty|=1<<ch;}
    if((sequencer==2 || sequencer==6) && sweep_timer && !--sweep_timer){
        sweep_timer=(R(0x10)>>4)&7;if(!sweep_timer)sweep_timer=8;
        if(sweep_enabled && (R(0x10)&0x70))sweep();
    }
    if(sequencer==7)for(uint8_t ch=0;ch<4;ch++){
        if(ch==2 || !(env_running&(1<<ch)) || !(R(base(ch)+2)&7))continue;
        if(envelope[ch] && --envelope[ch])continue;
        envelope[ch]=R(base(ch)+2)&7;
        uint8_t increase=R(base(ch)+2)&8;
        if((increase && volume[ch]<15)||(!increase && volume[ch])){
            volume[ch]+=increase?1:-1;dirty|=1<<ch;
        }else env_running&=~(1<<ch);
    }
    sequencer=(sequencer+1)&7;
}
void GbRegistersRefresh(uint8_t channels){dirty|=channels;}
void GbRegistersCommit(void){
    for(uint8_t ch=0;ch<4;ch++)if((dirty&(1<<ch)) && !(GbAudioOverrideMask&(1<<ch))){
        uint8_t gain=0;
        if(R(0x25)&(1<<ch))gain+=(R(0x24)&7)+1;
        if(R(0x25)&(16<<ch))gain+=((R(0x24)>>4)&7)+1;
        if(!(active&(1<<ch)))gain=0;
        uint8_t v=(volume[ch]*gain)>>4;
        if(ch<2)GbPulse(ch,frequency(ch),R(base(ch)+1)>>6,v);
        else if(ch==3)GbNoiseUpdate(R(0x22),v,noise_trigger);
        else{
            GbWaveGain(frequency(2),(R(0x1C)>>5)&3,GbRegisters+32,gain);
            if(wave_trigger)GbWaveTrigger();
        }
    }
    dirty&=GbAudioOverrideMask;noise_trigger=wave_trigger=0;
}
