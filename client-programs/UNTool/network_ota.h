#ifndef UNTOOL_NETWORK_OTA_H
#define UNTOOL_NETWORK_OTA_H
#include "uzebox.h"
#include <avr/pgmspace.h>
enum {NETOTA_OK,NETOTA_PREFLIGHT,NETOTA_SERVER,NETOTA_PROMPT,NETOTA_REJECTED,NETOTA_UNKNOWN,NETOTA_BUILD,NETOTA_SAVED_LINK};
u8 EspNetworkOta(PGM_P host,u16 port,PGM_P url,u32 expected_build);
#endif
