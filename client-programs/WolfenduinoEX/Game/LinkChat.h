#ifndef WOLFENDUINO_LINK_CHAT_STUB_H
#define WOLFENDUINO_LINK_CHAT_STUB_H

#define LINK_CHAT_BYTE_NONE 0x00u
#define WITH_LINK_CHAT 0
#define LinkChat_TakeOutgoingByte() LINK_CHAT_BYTE_NONE
#define LinkChat_ReceiveByte(value) do { (void)(value); } while(0)

#endif
