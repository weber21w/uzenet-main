/* Runs the exact shared stream decoder on a stock 48K Atari target. */
#include "../shared/wire.h"
#include "../build/wire_fixture.h"
RDecoder decoder;
unsigned char probeWorld[1024],probeState[176];
volatile unsigned char probeDone,probeFrames,probeErrors,probeStale,probeX,probeY,probeToken;
volatile unsigned int probeMapMask,probeSum,probeTicks,probeBlockTicks;
static unsigned int clock16(void){unsigned char a,b,c;do{a=*(volatile unsigned char*)19;b=*(volatile unsigned char*)20;c=*(volatile unsigned char*)19;}while(a!=c);return ((unsigned int)a<<8)|b;}
static void accept(void){unsigned char i;probeFrames++;
    if(decoder.type==R_MAP && decoder.length==R_MAP_SIZE && rMapValid(decoder.data)){if(decoder.data[3]!=probeX || decoder.data[4]!=probeY || decoder.data[5]!=probeToken){probeStale++;return;}for(i=0;i<64;i++)probeWorld[(unsigned int)decoder.data[0]*64+i]=decoder.data[i+6];probeMapMask|=(unsigned int)1<<decoder.data[0];}
    else if(decoder.type==R_VIEW && decoder.length==3 && rViewValid(decoder.data[0],decoder.data[1])){probeX=decoder.data[0];probeY=decoder.data[1];probeToken=decoder.data[2];probeMapMask=0;}
    else if(decoder.type==R_STATE && decoder.length==176 && rStateValid(decoder.data))memcpy(probeState,decoder.data,176);
    else if(decoder.type!=R_WELCOME)probeErrors++;
}
int main(void){unsigned int i,start,used,offset,total;unsigned char n;int8_t result;rDecoderInit(&decoder);
    offset=0;while(offset<sizeof(wireFixture)){total=sizeof(wireFixture)-offset;if(total>64)total=64;result=rFeedBlock(&decoder,wireFixture+offset,total,&used);offset+=used;if(result==1)accept();else if(result<0){probeErrors++;rDecoderInit(&decoder);}}
    for(i=0;i<1024;i++)probeSum+=probeWorld[i];
    start=clock16();for(n=0;n<32;n++){
        rFeed(&decoder,176);rFeed(&decoder,0);rFeed(&decoder,R_STATE);rFeed(&decoder,0);
        for(i=0;i<176;i++)rFeed(&decoder,stateFixture[i]);
        if(!rStateValid(decoder.data))probeErrors++;memcpy(probeState,decoder.data,176);
    }
    probeTicks=clock16()-start;start=clock16();for(n=0;n<32;n++){
        offset=0;while(offset<sizeof(stateFrameFixture)){total=sizeof(stateFrameFixture)-offset;if(total>64)total=64;rFeedBlock(&decoder,stateFrameFixture+offset,total,&used);offset+=used;}
        if(!rStateValid(decoder.data))probeErrors++;memcpy(probeState,decoder.data,176);
    }
    probeBlockTicks=clock16()-start;probeDone=0xA5;for(;;){}return 0;
}
