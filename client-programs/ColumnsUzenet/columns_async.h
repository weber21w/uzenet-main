#include "columns_netplay.h"
static u8 network_lost, network_done, network_over;
static u16 NetworkPack(u16 joy) {
    return ((joy&BTN_LEFT)?1u:0u)|((joy&BTN_RIGHT)?2u:0u)|
           ((joy&BTN_DOWN)?4u:0u)|((joy&BTN_Y)?8u:0u)|
           ((joy&(BTN_B|BTN_SL|BTN_SR))?16u:0u);
}
static void NetworkApply(u8 p,u16 record) {
    oldpadstate[p]=padstate[p];
    padstate[p]=((record&1u)?BTN_LEFT:0u)|((record&2u)?BTN_RIGHT:0u)|
                ((record&4u)?BTN_DOWN:0u)|((record&8u)?BTN_Y:0u)|((record&16u)?BTN_B:0u);
    if(record&CN_FINAL) {
        network_done|=1u<<p;
        if(record&CN_LOST) network_lost|=1u<<p;
        return;
    }
    u8 g=(record>>6)&15u,c=(record>>10)&7u;
    /* A well can only rise thirteen rows; saturate pending lethal garbage. */
    if(g) { u16 total=crashcomingup[p]+g;crashcomingup[p]=total>13?13:total; }
    if(c) { cursetype[p]|=1u<<(c-1u);cursetime[p]=12*30; }
}
static void NetworkGarbage(u8 target,u8 amount) {
    if(ColumnsNetworkPhase()==CN_PLAY) ColumnsNetworkOffer(target^1u,amount,0);
    else crashcomingup[target]+=amount;
}
