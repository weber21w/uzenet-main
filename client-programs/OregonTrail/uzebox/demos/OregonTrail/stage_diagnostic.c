/* Isolated engineering diagnostic: outer -> embedded image -> outer.
 * Never linked into normal gameplay. EEPROM $07C0-$07C7 holds its trace. */
#include <uzebox.h>
#include <spiram.h>
#include "videoModeApple2/videoMode.h"
#include "embedded_stage.h"
#include "stage_handoff.h"

#ifndef OREGON_STAGE_ID
#define OREGON_STAGE_ID 0
#endif
#define TRACE 0x07c0u
static sdc_struct_t sd;
static uint8_t sector[512];

static void trace(uint8_t status,uint8_t error){
    WriteEeprom(TRACE,'O'); WriteEeprom(TRACE+1,'S');
    WriteEeprom(TRACE+2,'D'); WriteEeprom(TRACE+3,1u);
    WriteEeprom(TRACE+4,OREGON_STAGE_ID);
    WriteEeprom(TRACE+5,status); WriteEeprom(TRACE+6,error);
    *debug_port2=status;
}
static void finish(uint8_t status,uint8_t error){
    trace(status,error);
    uint8_t row[40];
    for(uint8_t x=0;x<40;x++) row[x]=error?0x55u:0x7fu;
    for(uint8_t y=0;y<192;y++) SpiRamWriteFrom(0,(uint16_t)y*40u,row,40u);
    SpiRamWriteU8(0,7680u,0); SpiRamWriteU8(0,7681u,0);
    A2HgrSetFramebuffer(0,0); A2VideoUseHgr();
    A2HgrResumeRendering();
    if(error) SetLedOn(); else SetLedOff();
    for(;;) WaitVsync(1);
}

int main(void){
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0);
    trace(0x01u,0);
    if(SpiRamInitGetSize()<2u){ trace(0xe1u,1); for(;;) WaitVsync(1); }
    sd.flags=0; sd.bufp=sector;
    A2VideoUseBootSafe();
    SetRenderingParameters(A2BOOT_SAFE_FIRST_RENDER_LINE,A2BOOT_SAFE_LINES);
    WaitVsync(1);
    uint8_t error=FS_Init(&sd);
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0); A2VideoUseHgr();
    if(error) finish(0xe2u,error);

    uint8_t data[8], length;
    uint8_t have=OregonHandoffLoad(OREGON_STAGE_ID,data,sizeof(data),&length);
    uint8_t valid=have && length==8u;
    if(valid){
        for(uint8_t i=1;i<8;i++) if(data[i]!=(uint8_t)(0x30u+i*7u)) valid=0;
    }
#if OREGON_STAGE_ID == 0
    if(valid && data[0]==0x20u) finish(0x30u,0); /* validated round trip */
    data[0]=0x10u;
    for(uint8_t i=1;i<8;i++) data[i]=(uint8_t)(0x30u+i*7u);
    if(!OregonHandoffSave(1u,data,sizeof(data))) finish(0xe3u,1);
    error=OregonStagePrepare(&sd,sector,1u);
    if(error) finish(0xe4u,error);
    trace(0x10u,0);
#else
    if(valid && data[0]==0x10u){
        data[0]=0x20u;
        if(!OregonHandoffSave(0u,data,sizeof(data))) finish(0xe3u,2);
        trace(0x20u,0);
    }else{
        /* A cold start in the embedded image recovers through the outer ROM.
         * Keep an existing return record so a reset after saving is safe. */
        trace(0x21u,0);
    }
    error=OregonStagePrepare(&sd,sector,0u);
    if(error) finish(0xe4u,error);
    trace(0x22u,0);
#endif
    error=Bootld_Request(&sd);
    finish(0xe5u,error);
    return 0;
}
