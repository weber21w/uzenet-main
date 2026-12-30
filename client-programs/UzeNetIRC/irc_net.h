/*
 * UzeNetIRC — UzeNet Coprocessor (PA7 @ 894,886 bps) + UMX1 Hub + Flash Store
 */
#ifndef IRC_NET_H
#define IRC_NET_H

#include <stdint.h>
#include "irc_config.h"

/* Initialize ESP8266 coprocessor via PA7 binary entry, switch to 894,886 bps,
 * query capabilities, fetch TRNG seed, probe 4 MiB flash store, and start UMX1. */
uint8_t IrcNetBootInit(void);

/* Load/Save persistent config in ESP8266 4 MiB Flash Store (COPROC_CMD_FLASH_*) */
uint8_t IrcNetFlashLoadCfg(irc_cfg_t *cfg);
uint8_t IrcNetFlashSaveCfg(const irc_cfg_t *cfg);

/* Hardware TRNG 32-bit random word from coprocessor (COPROC_CMD_STATE_HASH) */
uint32_t IrcNetTrng(void);

/* (Re)connect UMX1 UDP hub (0.0.0.0 => UNTool saved UzeNet server or 127.0.0.1) */
uint8_t IrcNetStartHub(const uint8_t ip[4], uint16_t port);

/* Open/close raw outbound TCP IRC connection over UMX1 Stream 4 */
void IrcNetTcpOpen(const char *host, uint16_t port);
void IrcNetTcpClose(void);

/* Queue raw ASCII bytes to send to IRC server (stored in 2 KiB SPI RAM TX ring) */
void IrcNetSendRaw(const char *s, uint16_t len);
void IrcNetSendStr(const char *s);
void IrcNetSendStr_P(const char *s_pgm);

/* Called once per VBlank right after WaitVsync(1): polls UMX1 events into the
 * 4 KiB SPI RAM RX ring and flushes queued TX chunks safely inside VBlank. */
void IrcNetVBlankPump(void);

/* Request fresh NTP time packet on UMX1 Stream 2 */
void IrcNetRequestTime(void);

/* Clean exit to AT mode (COPROC_CMD_EXIT) */
void IrcNetShutdown(void);

#endif /* IRC_NET_H */
