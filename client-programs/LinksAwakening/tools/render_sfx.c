/* Offline oscillator commands from the same register frontend as the AVR. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
#include "../audio.h"
#include "../registers.h"
#include "../stream.h"
static uint8_t frame[28];static FILE *input;
volatile uint8_t GbLastSample;
void GbAudioReset(void){memset(frame,0,sizeof frame);}
void GbPulse(uint8_t c,uint16_t f,uint8_t d,uint8_t v){if(c)return;frame[0]=f;frame[1]=f>>8;frame[2]=d;frame[3]=v;}
void GbWaveGain(uint16_t f,uint8_t l,const uint8_t *p,uint8_t g){frame[4]=f;frame[5]=f>>8;frame[6]=l;frame[7]=g;memcpy(frame+8,p,16);}
void GbWave(uint16_t f,uint8_t l,const uint8_t *p){GbWaveGain(f,l,p,16);}
void GbWaveTrigger(void){frame[24]=1;}
void GbNoiseUpdate(uint8_t p,uint8_t v,uint8_t t){frame[25]=p;frame[26]=v;frame[27]|=t;}
void GbNoise(uint8_t p,uint8_t v){GbNoiseUpdate(p,v,1);}
static uint8_t readfile(uint32_t at,void *p,uint16_t n){return !fseek(input,at,SEEK_SET)&&fread(p,1,n,input)==n;}
int main(int argc,char **argv){
    if(argc!=3 || !(input=fopen(argv[1],"rb")))return 1;
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    if(!GbStreamStart(readfile))return 2;
    uint32_t clock=0;
    for(unsigned i=0;i<strtoul(argv[2],0,0);++i){
        frame[24]=frame[27]=0;if(!GbStreamFrame())return 3;
        GbRegistersCommit();fwrite(frame,1,sizeof frame,stdout);
        clock+=512UL*70224UL;
        while(clock>=4194304UL){clock-=4194304UL;GbRegistersTick512();}
    }
    fclose(input);return 0;
}
