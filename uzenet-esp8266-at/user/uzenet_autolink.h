#ifndef UZENET_AUTOLINK_ESP8266_H
#define UZENET_AUTOLINK_ESP8266_H

#include "at_custom.h"
#include "user_interface.h"

#define UZENET_AUTOLINK_FLASH_ADDR 0x000F8000UL
#define UZENET_AUTOLINK_FLASH_SIZE 0x1000UL
#define UZENET_AUTOLINK_PORT       34567u

void UzenetAutoLinkInit(void);
void at_queryCmdUzenet(uint8 id);
void at_setupCmdUzenet(uint8 id,char* pPara);
void at_exeCmdUzenet(uint8 id);

#define UZENET_AT_COMMAND_ENTRY \
    { "+UZENET", 7, NULL, at_queryCmdUzenet, at_setupCmdUzenet, at_exeCmdUzenet }

#ifdef UZENET_AUTOLINK_TEST
void UzenetAutoLinkTestTick(void);
#endif

#endif
