#ifndef JNB_UZENET_H
#define JNB_UZENET_H
#include <uzebox.h>
enum {JNB_NET_CONNECT,JNB_NET_WAIT,JNB_NET_SYNC,JNB_NET_PLAY,JNB_NET_ERROR,
      JNB_NET_TITLE_LOCAL,JNB_NET_TITLE_ONLINE};
extern u8 jnb_un_active,jnb_un_seed,jnb_un_network_mask,jnb_un_local_mask,jnb_un_stage;
extern u8 jnb_un_error;
extern u16 jnb_net_tx_frames,jnb_net_rx_updates[4];
void JnbUzeNet_Init(void);
void JnbUzeNet_Title(void);
void JnbUzeNet_Service(u16 pad);
void JnbUzeNet_Pump(u16 pad);
u8 JnbUzeNet_Field(u8 pad,u8 out[4]);
void JnbUzeNet_Leave(void);
u16 JnbNetTime(void);
s16 JnbNetRead(void);
u8 JnbNetFree(void);
void JnbNetBegin(void);
#endif
