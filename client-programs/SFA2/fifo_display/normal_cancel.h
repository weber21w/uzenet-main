#ifndef SFA2_NORMAL_CANCEL_H
#define SFA2_NORMAL_CANCEL_H
#include "cancel_data.h"
/* E1 starts at the table value when age becomes one; it is not decremented
 * during hitstop. No contact flag or extra recovery window is involved. */
#if SFA2_COMBAT_SUPPORT
extern uint8_t NormalSpecialCancelable(uint8_t move,uint8_t age);
#else
static inline uint8_t NormalSpecialCancelable(uint8_t move,uint8_t age){
    uint8_t window;
    if(move>=12)return 0;
    NormalRead(&window,&normal_special_window[move],1);
    return age&&age<=window;
}
#endif
/* The ordinary contact-chain matrices for Ryu/Ken are zero. Their remaining
 * rapid-chain path requires entry bit 6 (not terminal bit 7) and equal strength;
 * punch/kick and standing/crouching can change. */
#if SFA2_COMBAT_SUPPORT
extern uint8_t NormalChainCancelable(uint8_t fighter,uint8_t move,uint8_t age,uint8_t button);
#else
static inline uint8_t NormalChainCancelable(uint8_t fighter,uint8_t move,uint8_t age,uint8_t button){
    if(move>=12||button>=6||move%3!=button%3)return 0;
    return (NormalFrameAt(fighter,move,age).flags&0xc0)==0x40;
}
#endif
#endif
