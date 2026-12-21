#include "stream.h"
#include "registers.h"
#include <string.h>
static GbStreamRead reader;
static uint32_t position,bytes,frames,loop_frame,loop_offset;
uint32_t GbStreamFrameIndex,GbStreamWrites,GbStreamLoops;
uint16_t GbStreamWriteHash;
static uint32_t le32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
uint8_t GbStreamStart(GbStreamRead read){
    uint8_t h[32];reader=0;
    if(!read(0,h,32) || memcmp(h,"GBR1",4))return 0;
    bytes=le32(h+4);frames=le32(h+8);loop_frame=le32(h+12);loop_offset=le32(h+16);
    if(bytes<33 || !frames || loop_frame>=frames || loop_offset<32 || loop_offset>=bytes ||
       le32(h+20)!=4194304UL || le32(h+24)!=70224UL)return 0;
    reader=read;position=32;GbStreamFrameIndex=GbStreamWrites=GbStreamLoops=0;
    GbStreamWriteHash=0;GbRegistersReset();return 1;
}
uint8_t GbStreamFrame(void){
    uint8_t count,pairs[32];
    if(!reader)return 0;
    if(GbStreamFrameIndex==frames){position=loop_offset;GbStreamFrameIndex=loop_frame;GbStreamLoops++;}
    if(position>=bytes || !reader(position++,&count,1) || position+(uint16_t)count*2>bytes)return 0;
    while(count){
        uint8_t n=count>16?16:count;
        if(!reader(position,pairs,n*2))return 0;
        position+=n*2;count-=n;
        for(uint8_t i=0;i<n*2;i+=2){
            if(pairs[i]<0x10 || pairs[i]>0x3F)return 0;
            GbRegisterWrite(pairs[i],pairs[i+1]);GbStreamWrites++;
            GbStreamWriteHash=GbStreamWriteHash*33+pairs[i];
            GbStreamWriteHash=GbStreamWriteHash*33+pairs[i+1];
        }
    }
    GbStreamFrameIndex++;return 1;
}
