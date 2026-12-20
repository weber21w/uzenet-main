#include "online.h"
#include "net.h"
#include "campaign.h"
#include "sim.h"
#include <uzebox.h>
static uint8_t closing,cancel_held;
uint8_t MmOnlineStart(uint16_t now){
    closing=cancel_held=0;return MmCampaignNetworkInit(now);
}
uint8_t MmOnlineFrame(uint16_t pad,uint16_t now){
    uint8_t menu=net_phase==NET_ENTER || net_phase==NET_MATCH || net_phase==NET_FAILED;
    uint8_t cancel=(pad&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT) || (menu && (pad&BTN_B));
    if(cancel && !cancel_held){NetClose(now);closing=1;}
    cancel_held=cancel;
    if(closing)return net_phase==NET_OFF?MM_ONLINE_MENU:MM_ONLINE_WAIT;
    if(NetLoadTarget()!=255)return MM_ONLINE_LOAD;
    if(net_phase==NET_OFF || net_phase==NET_ENTER || net_phase==NET_MATCH || net_phase==NET_FAILED || net_phase==NET_CLOSING)return MM_ONLINE_WAIT;
    NetFrame(pad,now);
    return NetPresentationState()?MM_ONLINE_PLAY:MM_ONLINE_WAIT;
}
