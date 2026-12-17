/* Structured port of bank 3 A300/A5AC. Keep original state offsets and native
   byte arithmetic so the independent 6502 oracle can compare every channel.
   Native conformance and linked AVR timing are checked separately. */
#include "audio_driver.h"
#include "spi_layout.h"
#include "audio_assets.h"
#include <string.h>

extern void Write2A03(uint16_t address,uint8_t value) __attribute__((leaf));
#if defined(MM_GAME_CAMPAIGN) || defined(MM_AUDIO_SPI)
extern uint8_t MmAudioDataRead(uint16_t address) __attribute__((leaf));
#if defined(__AVR__) && (defined(MM_GAME_CAMPAIGN) || defined(MM_AUDIO_STAGED))
extern uint16_t MmAudioDataReadWord(uint16_t address) __attribute__((leaf));
#endif
#endif
enum {
    FLAGS=0,DURATION=1,POINTER=2,VOLUME=32,SWEEP=33,PERIOD=34,
    RETURN=64,LOOP_COUNT=66,LOOP_MARK=67,HOLD=96,LEVEL=97,
    ENVELOPE_LENGTH=98,PENDING=99,VIBRATO=128,VIBRATO_HALF=129,
    VIBRATO_RATE=130,VIBRATO_WAIT=131,VIBRATO_DELTA=144,
    SLIDE_RATE=145,ENVELOPE_WAIT=146,SLIDE_COUNT=147,SLIDE_STEPS=160,
    SLIDE_WAIT=161,SLIDE_DELTA=162,SLIDE_HALF=163,ENVELOPE_DELTA=176,
    ENVELOPE_HALF=177,ENVELOPE_MODE=178,ENVELOPE_RATE=179
};
#if defined(MM_AUDIO_STAGED) || (defined(__AVR__) && defined(MM_WORLD_SHARED_WORK) && !defined(MM_AUDIO_NATIVE_AUDIT))
/* The highest channel byte is ENVELOPE_RATE+28=207. Audit builds retain
   native padding for their212-byte comparisons; production never uses it. */
#define AUDIO_STATE_BYTES 208
#else
#define AUDIO_STATE_BYTES 212
#endif
typedef char audio_state_channels_fit[ENVELOPE_RATE+28<AUDIO_STATE_BYTES?1:-1];
static uint8_t state[AUDIO_STATE_BYTES],queue[4],clock_byte;
static uint8_t tag,beat,tempo,fraction,seed;
uint8_t driver_fault;
static uint8_t table_byte(uint16_t offset){
#if defined(MM_GAME_CAMPAIGN) || defined(MM_AUDIO_SPI)
    return MmAudioDataRead(MM_AUDIO_TABLE_BASE+offset);
#else
    return pgm_read_byte(audio_data_a87d+offset);
#endif
}
static uint16_t table_word(uint16_t offset){
#if defined(__AVR__) && (defined(MM_GAME_CAMPAIGN) || defined(MM_AUDIO_STAGED))
    return MmAudioDataReadWord(MM_AUDIO_TABLE_BASE+offset);
#else
    return table_byte(offset)|(uint16_t)table_byte(offset+1)<<8;
#endif
}
static uint8_t read_byte(uint16_t address){
    if(address>=0x8048 && address<0x8ca9){
#if defined(MM_GAME_CAMPAIGN) || defined(MM_AUDIO_SPI)
        return MmAudioDataRead((uint16_t)(address+0x37b8U));
#else
        return pgm_read_byte(audio_data_8048+address-0x8048);
#endif
    }
    if(address>=0xa2f5 && address<0xa300)return pgm_read_byte(audio_data_a2f5+address-0xa2f5);
    if(address>=0xa6b1 && address<0xa6d7)return pgm_read_byte(audio_data_a6b1+address-0xa6b1);
    if(address>=0xa719 && address<0xa729)return pgm_read_byte(audio_data_a719+address-0xa719);
    if(address>=0xa87d && address<0xaa81)return table_byte(address-0xa87d);
    driver_fault=1;return 0;
}
static uint16_t word(const uint8_t *p){return p[0]|(uint16_t)p[1]<<8;}
static void put_word(uint8_t *p,uint16_t value){p[0]=value;p[1]=value>>8;}
static void StartEffect(uint8_t x,uint8_t effect){
    uint8_t *s=state+x;uint8_t index=effect&254;
    s[FLAGS]=effect;
    uint16_t pointer=table_word(162+index);
    s[DURATION]=read_byte(pointer)&15;s[VOLUME]=read_byte(pointer)&240;
    s[SWEEP]=read_byte(pointer+1);
    if(x>=16)Write2A03(0x3ff1U+x,s[SWEEP]);
    s[PERIOD+1]=read_byte(pointer+2);put_word(s+POINTER,pointer+3);s[HOLD]=255;
}
static void Modulate(uint8_t x){
    uint8_t *s=state+x,old_high=s[PERIOD+1];
    if(!(s[VIBRATO]|s[SLIDE_RATE]|s[ENVELOPE_MODE]))return;
    if(s[SLIDE_RATE]){
        if(s[SLIDE_WAIT])--s[SLIDE_WAIT];
        else if(!(--s[SLIDE_COUNT])){
            s[SLIDE_COUNT]=s[SLIDE_RATE];
            if(s[SLIDE_STEPS]){
                --s[SLIDE_STEPS];uint8_t delta=s[SLIDE_DELTA];
                if(s[SLIDE_HALF]){--s[SLIDE_HALF];delta=(uint8_t)(0-delta);}
                put_word(s+PERIOD,word(s+PERIOD)+(int8_t)delta);
            }
        }
    }
    if(s[VIBRATO] && !(--s[VIBRATO_WAIT])){
        s[VIBRATO_WAIT]=s[VIBRATO_RATE];
        if((s[PERIOD+1]&7)|s[PERIOD]){
            put_word(s+PERIOD,word(s+PERIOD)+(int8_t)s[VIBRATO_DELTA]);
            if(!(--s[VIBRATO_HALF])){
                s[VIBRATO_HALF]=s[VIBRATO];s[VIBRATO_DELTA]=(uint8_t)(0-s[VIBRATO_DELTA]);
            }
        }
    }
    uint8_t mode=s[ENVELOPE_MODE];
    if(mode && (mode==2 || s[ENVELOPE_LENGTH]==1 || !(--s[ENVELOPE_LENGTH])) && !(--s[ENVELOPE_WAIT])){
        s[ENVELOPE_WAIT]=s[ENVELOPE_RATE];
        if(mode==1){
            if(s[LEVEL]<s[ENVELOPE_DELTA])++s[LEVEL];else --s[LEVEL];
            if(!((s[LEVEL]^s[ENVELOPE_DELTA])&15))s[ENVELOPE_MODE]=0;
        }else{
            uint8_t level=s[LEVEL]+s[ENVELOPE_DELTA];
            if(level&16)s[LEVEL]=level;
            if(!(--s[ENVELOPE_HALF])){
                s[ENVELOPE_HALF]=s[ENVELOPE_LENGTH];s[ENVELOPE_DELTA]=(uint8_t)(0-s[ENVELOPE_DELTA]);
            }
        }
    }
    if(!state[16+x]){
        Write2A03(0x4002U+x,s[PERIOD]);Write2A03(0x4000U+x,(s[VOLUME]&224)|s[LEVEL]);
        if(s[PERIOD+1]!=old_high)Write2A03(0x4003U+x,s[PERIOD+1]);
    }
}
static void Advance(uint8_t x,uint8_t sound){
    uint8_t *s=state+x,y=sound?s[LOOP_MARK]:0,value;
    uint16_t pointer=word(s+POINTER);
    if(sound)goto sound_value;
music_value:
    value=read_byte(pointer+y);
    if(value&128){
        uint8_t note=value<<1;
        uint16_t frequency=table_word(note);
        if(state[16+x]){
            s[PERIOD]=frequency;s[PERIOD+1]=(s[PERIOD+1]&248)|(frequency>>8);
        }else{
            s[VIBRATO_HALF]=s[VIBRATO]>>1;if(!s[VIBRATO_HALF])s[VIBRATO_HALF]=1;
            Write2A03(0x4000U+x,(s[VOLUME]&224)|s[LEVEL]);Write2A03(0x4001U+x,s[SWEEP]);
            s[PERIOD]=frequency;Write2A03(0x4002U+x,s[PERIOD]);
            s[PERIOD+1]=(s[PERIOD+1]&248)|(frequency>>8);Write2A03(0x4003U+x,s[PERIOD+1]);
        }
note_duration:
        s[DURATION]=s[HOLD];if(s[HOLD]&128){++y;s[DURATION]=read_byte(pointer+y);}
        ++y;goto commit;
    }
command:
    switch(value){
    case 0:s[FLAGS]=0;Write2A03(0x4000U+x,16);return;
    case 1:{
        uint8_t low=read_byte(pointer+(uint8_t)(y+1));y+=2;
        pointer=low|(uint16_t)read_byte(pointer+y)<<8;y=0;goto music_value;
    }
    case 2:s[FLAGS]&=254;++y;goto sound_value;
    case 3:++y;goto commit;
    case 4:
        ++y;s[VOLUME]=read_byte(pointer+y);s[LEVEL]=s[VOLUME]&31;
        ++y;s[SWEEP]=read_byte(pointer+y);++y;s[PERIOD+1]=read_byte(pointer+y);++y;goto music_value;
    case 5:{
        ++y;s[LOOP_COUNT]=read_byte(pointer+y);++y;
        /* A771..A77C adds the carry from Y+2 a second time into pointer-low. */
        uint16_t sum=(uint16_t)y+2;
        sum=(uint8_t)sum+(uint8_t)pointer+(sum>>8);
        s[RETURN]=sum;s[RETURN+1]=(pointer>>8)+(sum>>8);
        uint8_t low=read_byte(pointer+y);++y;
        pointer=low|(uint16_t)read_byte(pointer+y)<<8;s[LOOP_MARK]=low;y=0;goto music_value;
    }
    case 6:{
        /* A796 restores the loop address using byte carry/borrow, rather
           than an ordinary signed pointer subtraction. */
        uint8_t delta=s[LOOP_MARK]-(uint8_t)pointer;
        uint16_t sum=(uint16_t)delta+(uint8_t)pointer;
        pointer=(uint8_t)sum|((uint16_t)(uint8_t)((pointer>>8)-(sum<=255))<<8);y=0;
        if(!(--s[LOOP_COUNT]))pointer=word(s+RETURN);
        goto music_value;
    }
    case 7:++y;s[HOLD]=read_byte(pointer+y);++y;goto music_value;
    case 8:s[HOLD]=255;++y;goto music_value;
    case 9:{
        ++y;uint8_t instrument=read_byte(pointer+y);
        for(uint8_t i=0;i<4;++i){s[VOLUME+i]=pgm_read_byte(audio_data_a719+instrument+i);Write2A03(0x4000U+x+i,s[VOLUME+i]);}
        goto note_duration;
    }
    case 10:
        ++y;s[VIBRATO]=read_byte(pointer+y);s[VIBRATO_HALF]=s[VIBRATO]>>1;
        ++y;s[VIBRATO_RATE]=read_byte(pointer+y)+1;s[VIBRATO_WAIT]=s[VIBRATO_RATE];
        ++y;s[VIBRATO_DELTA]=(uint8_t)(0-read_byte(pointer+y));++y;goto music_value;
    case 11:s[VIBRATO]=0;++y;goto music_value;
    case 12:case 13:
        s[SLIDE_WAIT]=0;s[SLIDE_RATE]=s[SLIDE_COUNT]=1;s[SLIDE_STEPS]=2;
        (void)read_byte(pointer+y);s[SLIDE_DELTA]=value==12?253:247;s[SLIDE_HALF]=2;++y;goto music_value;
    case 14:
        s[ENVELOPE_MODE]=0;++y;s[LEVEL]=read_byte(pointer+y)|16;++y;goto music_value;
    case 15:
        s[ENVELOPE_MODE]=1;++y;s[ENVELOPE_LENGTH]=read_byte(pointer+y)+1;
        ++y;s[ENVELOPE_RATE]=read_byte(pointer+y)+1;s[ENVELOPE_WAIT]=s[ENVELOPE_RATE];
        ++y;s[ENVELOPE_DELTA]=read_byte(pointer+y)|16;s[LEVEL]|=16;++y;goto music_value;
    case 16:
        s[ENVELOPE_MODE]=2;++y;s[ENVELOPE_LENGTH]=read_byte(pointer+y);s[ENVELOPE_HALF]=s[ENVELOPE_LENGTH]>>1;
        ++y;s[ENVELOPE_RATE]=read_byte(pointer+y)+1;s[ENVELOPE_WAIT]=s[ENVELOPE_RATE];
        ++y;s[ENVELOPE_DELTA]=read_byte(pointer+y);s[LEVEL]|=16;++y;goto music_value;
    case 17:s[ENVELOPE_MODE]=0;++y;goto music_value;
    case 18:seed=seed>245?102:seed+10;++y;goto music_value;
    default:driver_fault=1;return;
    }
sound_value:
    value=read_byte(pointer+y);
    if(!value){s[FLAGS]=0;if(x>=16)Write2A03(0x3ff0U+x,16);return;}
    if(value<16)goto command;
    s[VOLUME]=(s[VOLUME]&240)|(value>>4);
    if(x>=16)Write2A03(0x3ff0U+x,s[VOLUME]);
    value=read_byte(pointer+y)&7;
    if((s[PERIOD+1]&7)!=value){
        s[PERIOD+1]=(s[PERIOD+1]&248)|value;
        Write2A03((uint16_t)(0x4003U+(uint8_t)(x-16)),s[PERIOD+1]);
    }
    ++y;s[PERIOD]=read_byte(pointer+y);if(x>=16)Write2A03(0x3ff2U+x,s[PERIOD]);++y;
commit:
    put_word(s+POINTER,pointer+y);
}
void AudioDriverStart(uint8_t song){
    memset(state,0,sizeof state);memset(queue,0,sizeof queue);
    clock_byte=tag=beat=tempo=fraction=driver_fault=0;seed=102;
    if(song>10 || song==8){driver_fault=1;return;}
    tempo=pgm_read_byte(audio_data_a2f5+song);tag=song*8;
    for(uint8_t x=0;x<16;x+=4){
        uint8_t *s=state+x;s[FLAGS]=144;s[DURATION]=1;
        uint16_t pointer=table_word(380+tag);
        s[VOLUME]=read_byte(pointer);s[LEVEL]=s[VOLUME]&31;
        s[SWEEP]=read_byte(pointer+1);Write2A03(0x4001U+x,s[SWEEP]);
        s[PERIOD+1]=read_byte(pointer+2);put_word(s+POINTER,pointer+3);s[HOLD]=255;tag+=2;
    }
}
void AudioDriverSound(uint8_t channel,uint8_t effect){if(channel<4 && effect>=1 && effect<=10)queue[channel]=effect*2;}
void AudioDriverMuteMusic(void){
    for(uint8_t i=0;i<32;i+=4)state[i]=0;
    memset(queue,0,sizeof queue);Write2A03(0x4015,0);Write2A03(0x4015,15);
}
void AudioDriverTick(void){
    ++clock_byte;if(driver_fault)return;
    uint8_t channel=clock_byte&3,effect=queue[channel];
    if(effect){queue[channel]=0;uint8_t x=16+channel*4;if(effect!=state[x])state[PENDING+x]=effect;}
    if(tag==40){uint16_t sum=(uint16_t)seed+fraction;fraction=sum;beat=(sum>>8)^1;}
    else{++beat;if(beat>=tempo)beat=0;}
    for(uint8_t x=0;x<32;x+=4){
        uint8_t *s=state+x;
        if(s[PENDING]){StartEffect(x,s[PENDING]);s[PENDING]=0;}
        if(s[FLAGS]&128){if(beat)Modulate(x);else if(!(--s[DURATION]))Advance(x,0);}
        else if(s[FLAGS]){
            uint8_t old=s[DURATION];s[DURATION]-=16;
            if(old<16){s[DURATION]=(s[DURATION]&15)*17;Advance(x,1);}
        }
    }
}
#ifdef MM_AUDIO_NATIVE_AUDIT
const uint8_t *AudioNativeState(void){return state;}
const uint8_t *AudioNativeQueue(void){return queue;}
void AudioNativeTiming(uint8_t out[6]){out[0]=tag;out[1]=beat;out[2]=tempo;out[3]=fraction;out[4]=seed;out[5]=clock_byte;}
#endif

uint8_t AudioDriverEffectsBusy(void){return state[24] || queue[2];}
