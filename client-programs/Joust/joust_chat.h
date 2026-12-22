#ifndef JOUST_CHAT_H
#define JOUST_CHAT_H
#include "joust7800_types.h"
#if WITH_UZENET
/* Seven groups of four six-bit glyphs, plus five local-only control bytes.
 * Footer state is excluded from game snapshots and hashes. */
typedef struct {u8 data[21],flags,step,stamp,first,pad;} JoustChatState;
extern JoustChatState joust_chat;
void JoustChat_Frame(void);
u8 JoustChat_Op(void);
void JoustChat_Receive(u8 status,u8 n,const u8 *reply);
#else
#define JoustChat_Frame() ((void)0)
#endif
#endif
