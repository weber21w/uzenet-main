#ifndef LINK_CHAT_H
#define LINK_CHAT_H

#include "Defines.h"

#define LINK_CHAT_BYTE_NONE 0x00
#define LINK_CHAT_BYTE_END  0x0a

#if WITH_LINK_CHAT
void LinkChat_Init(void);
void LinkChat_Reset(void);
bool LinkChat_IsAvailable(void);
void LinkChat_Tick(void);
void LinkChat_DrawOverlay(void);
uint8_t LinkChat_TakeOutgoingByte(void);
void LinkChat_ReceiveByte(uint8_t value);
#elif !defined(LINK_CHAT_IMPLEMENTATION)
#ifndef LinkChat_Init
#define LinkChat_Init() do{}while(0)
#endif
#ifndef LinkChat_Reset
#define LinkChat_Reset() do{}while(0)
#endif
#ifndef LinkChat_IsAvailable
#define LinkChat_IsAvailable() false
#endif
#ifndef LinkChat_Tick
#define LinkChat_Tick() do{}while(0)
#endif
#ifndef LinkChat_DrawOverlay
#define LinkChat_DrawOverlay() do{}while(0)
#endif
#ifndef LinkChat_TakeOutgoingByte
#define LinkChat_TakeOutgoingByte() LINK_CHAT_BYTE_NONE
#endif
#ifndef LinkChat_ReceiveByte
#define LinkChat_ReceiveByte(value) do{ (void)(value); }while(0)
#endif
#endif

#endif
