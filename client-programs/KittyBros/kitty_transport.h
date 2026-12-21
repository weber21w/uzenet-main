#ifndef KITTY_TRANSPORT_H
#define KITTY_TRANSPORT_H
#include "un_pad.h"
#include "kitty_link.h"
#include "kitty_drop.h"
#include "kitty_roster.h"
typedef struct {
    UnMinimal serial;
    UnPad pad;
    uint8_t request[8];
    uint16_t stage_at,last_reply;
    uint8_t boot,sent,matched,ready,seat,grants,check;
    uint8_t error,preview_prefix,preview_count,preview[5];
} KittyOnline;
typedef union { KittyOnline online; KittyLink cable; KittyDrop drop; } KittyTransport;
extern KittyTransport kittyTransport;
extern uint8_t kittyTransportMode;
enum { KT_OFF,KT_CABLE,KT_ONLINE,KT_DROP,KT_ROSTER };
#ifdef __AVR__
typedef char BoundedTransportWorkspace[sizeof(KittyTransport)<=72?1:-1];
#endif
#endif
