/* NES $98fd/$9999 control flow, separated from actor behavior and drawing.
 * The adapter provides ScanRead(offset), ScanWrite(offset,value), and
 * ScanCall(entry,slot). No TAS inputs or actor-slot exceptions belong here.
 * Used by MonstersTick; runtime adapters implement the dispatched handlers.
 */
#ifndef GAUNTLET_ACTOR_SCAN_H
#define GAUNTLET_ACTOR_SCAN_H
#include <stdint.h>

#if defined(__AVR__) && !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
extern void NesActorScan(void);
#else
static void NesActorScan(void){
    uint8_t potion=ScanRead(4)&64,slot;
    if(potion)ScanWrite(1,ScanRead(1)|32);
    if(ScanRead(0x86))slot=ScanRead(0x75);
    else {
        ScanWrite(0x85,(uint8_t)(ScanRead(0x5f)+12)>>3);
        ScanWrite(0x86,15);
        if(!potion)ScanCall(0x98cb,0);
        slot=ScanRead(0x100+ScanRead(0x85));
    }
    for(;;){
        if(slot<128){
            ScanWrite(0x75,slot);ScanWrite(0x73,slot);
            if(slot>=2){
                uint8_t y=ScanRead(0x500+slot),camera=ScanRead(0x61);
                uint8_t relative=y-camera;
                if(potion&&y<camera)relative+=240;
                if(relative>=(potion?8:2)&&relative<(potion?105:112)){
                    if(((ScanRead(0x6e)-ScanRead(0x6f))&15)>=3)break;
                    if(potion){
                        /* Deletion rewrites NEXT as the free-list link.
                         * The potion dispatcher saves NEXT before calling. */
                        ScanWrite(0x75,ScanRead(0x380+slot));
                        ScanCall(0x9a15,slot);
                        slot=ScanRead(0x75);
                        continue;
                    }
                    if(!ScanRead(0x600+slot)){
                        uint8_t kind=ScanRead(0x400+slot);
                        if(kind==0x4b){ScanWrite(0x81,0);ScanCall(0xa7bd,slot);}
                        else if(kind==0x48)ScanCall(0x9038,slot);
                        else if(kind==3||(kind>=0x12&&kind<0x1c))ScanCall(0x8fc0,slot);
                        else if(kind>=0x1c&&kind<0x2e&&ScanRead(0x65)<128)ScanCall(0x9aab,slot);
                        slot=ScanRead(0x75);
                    }
                }
            }
            /* Ordinary movement unlinks and reinserts the actor. Follow
             * the resulting link, not the link from before its action. */
            slot=ScanRead(0x380+slot);
            if(slot<128)continue;
        }
        ScanWrite(0x85,(ScanRead(0x85)+1)&31);
        uint8_t left=ScanRead(0x86)-1;
        ScanWrite(0x86,left);
        if(!left){
            if(potion){ScanWrite(1,ScanRead(1)&223);ScanWrite(4,ScanRead(4)&176);}
            break;
        }
        slot=ScanRead(0x100+ScanRead(0x85));
    }
    if(potion)ScanWrite(0xdc,0);
}
#endif

/* Bank-zero $804a..$80df: called once per NMI after processing its drawings.
 * The health reset suppresses the entire drain, even for a nonempty queue. */
static uint8_t NesQueueDrainCount(uint8_t pending,uint8_t health_clock){
    return health_clock==60?0:pending<5?pending:5;
}
#endif
