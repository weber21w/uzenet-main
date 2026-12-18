#pragma once
#include <stdint.h>
#define RCP_UI_TITLE 0u
#define RCP_UI_SETUP 1u
#define RCP_UI_PREVIEW 2u
#define RCP_UI_WAIT 3u
#define RCP_UI_ERROR 4u
#define RCP_UI_RACE 5u
#define RCP_UI_ANALYSIS 6u
#define RCP_UI_CAR 7u
#define RCP_UI_PAUSE 8u
#define RCP_UI_POSTMENU 9u
#define RCP_MODE_SOLO 0u
#define RCP_MODE_HOST 1u
#define RCP_MODE_JOIN 2u
#define RCP_MODE_NET 3u
#define RCP_UI_DIRTY_FULL 1u
#define RCP_UI_DIRTY_CURSOR 2u
#define RCP_UI_DIRTY_DATA 4u
typedef struct { uint8_t screen,cursor,mode; uint8_t difficulty:2,camera:2; uint8_t dirty,track; } RcpFrontend;
void RcpFrontendDraw(const RcpFrontend *ui);
void RcpFrontendUpdate(const RcpFrontend *ui);
/* Called during slow menu construction to keep the UART serviced. */
void RcpFrontendPump(void);
void RcpUiNumber(uint8_t *out,uint16_t value,uint8_t digits,uint8_t base);
