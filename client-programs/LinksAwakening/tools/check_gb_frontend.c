/* Host harness compiles the actual portable register/stream frontend.
 * Oscillator setters are probes; sample synthesis is checked on linked AVR. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include "../audio.h"
#include "../registers.h"
#include "../stream.h"
static uint8_t amps[4],wave_level,noise_mode,wave_gain;
static uint16_t frequencies[3];
volatile uint8_t GbLastSample;
void GbAudioReset(void){memset(amps,0,sizeof amps);}
void GbPulse(uint8_t ch,uint16_t freq,uint8_t duty,uint8_t vol){
    assert(ch<2&&freq<2048&&duty<4&&vol<16);amps[ch]=vol;frequencies[ch]=freq;
}
void GbWave(uint16_t freq,uint8_t level,const uint8_t data[16]){
    (void)data;assert(freq<2048&&level<4);frequencies[2]=freq;wave_level=level;
}
void GbWaveGain(uint16_t freq,uint8_t level,const uint8_t data[16],uint8_t gain){
    assert(gain<=16);wave_gain=gain;GbWave(freq,level,data);
}
void GbWaveTrigger(void){}
void GbNoiseUpdate(uint8_t polynomial,uint8_t volume,uint8_t trigger){
    (void)trigger;assert(volume<16);amps[3]=volume;noise_mode=polynomial;
}
void GbNoise(uint8_t polynomial,uint8_t volume){GbNoiseUpdate(polynomial,volume,1);}
static void power(void){GbRegistersReset();GbRegisterWrite(0x26,128);GbRegisterWrite(0x24,0x77);GbRegisterWrite(0x25,255);}
static void tests(void){
    power();GbRegisterWrite(0x12,0x20);GbRegisterWrite(0x14,128);GbRegistersCommit();
    GbAudioOverrideMask=1;GbPulse(0,1000,2,9);
    GbRegisterWrite(0x12,0xF0);GbRegisterWrite(0x14,128);
    GbRegistersTick512();GbRegistersCommit();assert(amps[0]==9);
    GbAudioOverrideMask=0;GbRegistersRefresh(1);GbRegistersCommit();assert(amps[0]==15);
    power();GbRegisterWrite(0x12,0x21);GbRegisterWrite(0x14,128);GbRegistersCommit();assert(amps[0]==2);
    for(int i=0;i<8;i++)GbRegistersTick512();
    GbRegistersCommit();assert(amps[0]==1);
    for(int i=0;i<8;i++)GbRegistersTick512();
    GbRegistersCommit();assert(amps[0]==0);
    power();GbRegisterWrite(0x11,63);GbRegisterWrite(0x12,0xF0);GbRegisterWrite(0x14,192);
    GbRegistersCommit();assert(amps[0]==15);GbRegistersTick512();GbRegistersCommit();assert(amps[0]==0);
    power();GbRegisterWrite(0x21,0x90);GbRegisterWrite(0x22,0x4B);GbRegisterWrite(0x23,128);
    GbRegistersCommit();assert(amps[3]==9&&noise_mode==0x4B);
    GbRegisterWrite(0x25,0);GbRegistersCommit();assert(amps[3]==0);
    power();GbRegisterWrite(0x1A,128);GbRegisterWrite(0x1C,0x60);GbRegisterWrite(0x1E,128);
    GbRegistersCommit();assert(wave_level==3);
    GbRegisterWrite(0x25,0);GbRegistersCommit();assert(wave_gain==0);
    power();GbRegisterWrite(0x10,0x11);GbRegisterWrite(0x12,0xF0);GbRegisterWrite(0x13,0xDC);GbRegisterWrite(0x14,0x85);
    GbRegistersCommit();assert(amps[0]==0); /* 1500 + 750 overflow on trigger */
    GbRegisterWrite(0x30,0xAB);GbRegisterWrite(0x26,0);GbRegistersCommit();
    assert(amps[0]==0&&amps[1]==0&&amps[3]==0&&GbRegisters[32]==0xAB);
}
static FILE *stream;
static uint8_t readfile(uint32_t at,void *dst,uint16_t bytes){return !fseek(stream,at,SEEK_SET)&&fread(dst,1,bytes,stream)==bytes;}
int main(int argc,char **argv){
    tests();
    if(argc!=3)return 1;
    stream=fopen(argv[1],"rb");if(!stream)return 2;
    assert(GbStreamStart(readfile));
    for(unsigned n=0,end=strtoul(argv[2],0,0);n<end;n++){
        assert(GbStreamFrame());
        for(int k=0;k<8;k++)GbRegistersTick512();
        GbRegistersCommit();
    }
    printf("%lu %lu %u %lu\n",(unsigned long)GbStreamFrameIndex,(unsigned long)GbStreamWrites,
           GbStreamWriteHash,(unsigned long)GbStreamLoops);
    fclose(stream);return 0;
}
