#ifndef UZESPY_ROOMS_H
#define UZESPY_ROOMS_H
#include <uzebox.h>
#include <avr/pgmspace.h>
#include "../../custom-firmware/include/un_browser.h"
#define US_TUNNEL_ROOMS UB_TUNNEL
#define US_ROOMS_BASE 0x5900u
#define US_ROOMS_MAX UB_MAX_ROOMS
#define US_ROOM_BYTES UB_RECORD_BYTES
typedef struct {
    u8 match[8];
    char rom[8];
    u8 state,players,slots,bots;
    u8 id; /* Local display row only; match[8] is the actual server identity. */
} us_room_t;
void Rooms_Init(void);
u8 Rooms_Tick(u8 active);
void Rooms_Refresh(void);
void Rooms_Select(void);
void Rooms_Move(s8 delta);
void Rooms_OnFrame(u16 src,u8 len);
u8 Rooms_Count(void);
u8 Rooms_Selected(void);
u8 Rooms_Chosen(void);
void Rooms_Read(u8 index,us_room_t *room);
const char *Rooms_Status_P(void);
#endif
