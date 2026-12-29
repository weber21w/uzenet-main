#ifndef RIG_HARDWARE_H
#define RIG_HARDWARE_H
#include "rig.h"
uint8_t RigStorage(void);
uint8_t RigBoot(void);
void RigScreen(void);
uint8_t RigConnect(void);
uint8_t RigOnline(void);
uint8_t RigUartBaud(uint32_t baud);
uint8_t RigBulkUart(void);
void RigNetwork(void);
void RigStopServer(void);
uint8_t RigReadDiagnostics(void);
uint8_t RigAt(const char *cmd,uint16_t timeout);
/* UzeNet firmware's binary commands, used between AT commands. */
uint8_t RigBinaryOpen(void);
uint8_t RigBinary(uint8_t opcode,const uint8_t *data,uint8_t n,uint8_t *out,uint8_t size);
void RigBinaryClose(void);
void RigRunTest(void);
uint8_t RigFlashFirmware(void);
uint8_t RigStreamStart(void);
uint8_t RigStreamRead(uint8_t *data);
void RigShow(void);
void RigDiscovery(uint8_t enable);
#endif
