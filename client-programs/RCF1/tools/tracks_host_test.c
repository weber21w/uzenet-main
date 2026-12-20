#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rcp_tracks.h"
#include "car_physics.h"
#include "rcp_ai.h"
#include "rcp_contact.h"
static uint8_t spi[RCP_TRACK_SPI+RCP_TRACK_VARIANTS*RCP_TRACK_STRIDE];
void RcpSpiRead(uint32_t addr,uint16_t n,uint8_t *dst){
    assert(addr+n<=sizeof(spi)); memcpy(dst,spi+addr,n);
}
void RcpTrackRead(uint16_t addr,uint8_t n,uint8_t *dst){ RcpSpiRead(rcp_track_base+addr,n,dst); }
void RcpMapRead(uint8_t x,uint8_t y,uint8_t n,uint8_t *dst){
    RcpSpiRead(rcp_track_base+(uint16_t)y*128+x,n,dst);
}
uint8_t RcpMapReadU8(uint8_t x,uint8_t y){ uint8_t v; RcpSpiRead(rcp_track_base+RCP_TRACK_QUAD_OFFSET+((uint32_t)y*128+x)*4,1,&v); return v; }
void RcpMapReadWindow(uint8_t x,uint8_t y,uint8_t *dst){
    RcpSpiRead(rcp_track_base+RCP_TRACK_QUAD_OFFSET+((uint32_t)y*128+x)*4,16,dst);
}
int main(void){
    FILE *f=fopen("assets/track_catalog.bin","rb"); assert(f);
    assert(fread(spi+RCP_TRACK_SPI,1,RCP_TRACK_VARIANTS*RCP_TRACK_STRIDE,f)==RCP_TRACK_VARIANTS*RCP_TRACK_STRIDE); fclose(f);
    for(unsigned track=0;track<RCP_TRACK_VARIANTS;track++) for(unsigned difficulty=0;difficulty<3;difficulty++){
        RcpTrackSelect(track<7?track:(128u+track-7u)); RcpAiSetDifficulty(difficulty); RcpAiSeed(0xACE1);
        RcpCar car[4]; RcpProgress pr[4]; RcpAi ai[4]; RcpCarSetup setup={0};
        unsigned laps[4]={0};
        for(unsigned i=0;i<4;i++){
            RcpGrid grid; RcpTrackGrid(i,&grid);
            RcpCarInit(car+i,grid.x,grid.y,grid.heading); RcpProgressInit(pr+i,car+i); RcpAiInit(ai+i,i?i-1:2);
        }
        for(unsigned frame=0;frame<7200;frame++){
            int16_t player=RcpProgressValue(pr);
            for(unsigned i=0;i<4;i++){
                uint8_t in=RcpAiDrive(ai+i,car,pr,i,4,player);
                RcpCarUpdate(car+i,&setup,in,(uint8_t)frame);
            }
            uint8_t hits; RcpCarsCollide(car,4,&hits);
            for(unsigned i=0;i<4;i++){
                uint8_t lap=pr[i].lap; RcpProgressUpdate(pr+i,car+i);
                if(pr[i].lap>lap) laps[i]++;
            }
        }
        printf("Track index %u difficulty %u: completed laps %u %u %u %u\n",track,difficulty,laps[0],laps[1],laps[2],laps[3]);
        for(unsigned i=0;i<4;i++) assert(laps[i]>=2);
    }
    puts("PASS all SD tracks: four real AI drivers complete two-minute races at every difficulty");
    return 0;
}
