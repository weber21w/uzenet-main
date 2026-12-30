/*
 * UzeNetIRC — Full RFC 1459 / 2812 IRC Engine & Command/Input Processor
 */
#ifndef IRC_PROTO_H
#define IRC_PROTO_H

#include <stdint.h>
#include "irc_config.h"
#include "irc_input.h"

void IrcProtoInit(void);
void IrcProtoLoadDefaults(void);

/* Network callbacks invoked by irc_net.c */
void IrcProtoOnTcpConnected(void);
void IrcProtoOnTcpClosed(void);

/* Process buffered bytes from 4 KiB SPI RAM RX ring + periodic timers */
void IrcProtoTick(void);

/* Formatted wrapped logging into any window (0..7) */
void IrcProtoPrint(uint8_t win, uint8_t style, const char *text);
void IrcProtoPrint_P(uint8_t win, uint8_t style, const char *text_pgm);

/* Connection / Server management */
void IrcProtoConnectBookmark(uint8_t idx);
void IrcProtoConnectHost(const char *host, uint16_t port, const char *auto_chan);
void IrcProtoDisconnect(const char *reason);

/* Input & UI actions */
void IrcProtoInputChar(char c);
void IrcProtoInputBksp(void);
void IrcProtoInputDel(void);
void IrcProtoTabComplete(void);
void IrcProtoSubmitInput(void);
void IrcProtoSwitchWin(uint8_t win);
void IrcProtoStepWin(int8_t delta);
void IrcProtoHandleInput(const irc_input_ev_t *ev);

#endif /* IRC_PROTO_H */
