#ifndef IKD_NET_H
#define IKD_NET_H

#include <stdbool.h>
#include <stdint.h>

/* 1-byte canonical online controller bitmask. */
#define IKD_PAD_LEFT   0x01u
#define IKD_PAD_RIGHT  0x02u
#define IKD_PAD_UP     0x04u
#define IKD_PAD_DOWN   0x08u
#define IKD_PAD_A      0x10u
#define IKD_PAD_B      0x20u
#define IKD_PAD_START  0x40u
#define IKD_PAD_HYPER  0x80u

enum {
    IKD_NET_OFF = 0,
    IKD_NET_CONNECTING,
    IKD_NET_READY,
    IKD_NET_ERROR
};

enum {
    IKD_NET_ERR_NONE = 0,
    IKD_NET_ERR_MODULE = 21,
    IKD_NET_ERR_TIMEOUT = 22,
    IKD_NET_ERR_BAUD = 23,
    IKD_NET_ERR_PROTOCOL = 24
};

void IKDNet_Init(void);
void IKDNet_Start(void);
void IKDNet_Stop(void);
void IKDNet_Poll(void);

uint8_t IKDNet_Status(void);
uint8_t IKDNet_LocalSeat(void);
uint8_t IKDNet_Error(void);
uint32_t IKDNet_Seed(void);
const char *IKDNet_StatusText(void);
const char *IKDNet_PlayerName(uint8_t seat);

/* Submit local 1-byte input and consume one confirmed lockstep pair.
 * Returns true at most once per granted simulation tick; never predicts. */
bool IKDNet_Exchange(uint8_t local_pad, uint8_t *p0_pad, uint8_t *p1_pad);

/* Call immediately after completing one simulated step from IKDNet_Exchange().
 * Queues a compact 4-byte UM_CHECK state hash every 64 steps. */
void IKDNet_CompleteStep(uint32_t state_hash);

#endif
