/*
 * UzeNetIRC — 128 KiB SPI RAM Manager
 * Unified 17-bit addressing across Banks 0 & 1 (23LC1024),
 * managing 8-window scrollback, nick lists, history, /list cache,
 * RX/TX ring buffers, and ignore/highlight tables.
 */
#ifndef IRC_SPIRAM_H
#define IRC_SPIRAM_H

#include <stdint.h>
#include "irc_config.h"

/* Init SD idle + 23LC1024 128K SPI RAM; returns bank count (2 = 128 KiB). */
uint8_t IrcSpiInit(void);

/* Bank-crossing safe 17-bit SPI RAM read/write helpers */
void IrcSpiRead(uint32_t addr, void *dst, uint16_t len);
void IrcSpiWrite(uint32_t addr, const void *src, uint16_t len);
void IrcSpiZero(uint32_t addr, uint16_t len);

/* Window metadata & scrollback lines */
void IrcWinResetAll(void);
void IrcWinGetMeta(uint8_t win, irc_win_meta_t *meta);
void IrcWinSetMeta(uint8_t win, const irc_win_meta_t *meta);
int8_t IrcWinFind(const char *name);
int8_t IrcWinOpen(const char *name, uint8_t type);
void IrcWinClose(uint8_t win);
void IrcWinClearLines(uint8_t win);
void IrcWinAppendRaw(uint8_t win, uint8_t style, uint8_t flags, const char *text, uint8_t len);
void IrcWinReadLine(uint8_t win, uint8_t logical_idx, irc_line_rec_t *out);

/* Per-channel nick lists (windows 1..7, up to 64 nicks each) */
void IrcNickClear(uint8_t win);
void IrcNickAdd(uint8_t win, char prefix, const char *nick);
void IrcNickRemove(uint8_t win, const char *nick);
void IrcNickRenameAll(const char *old_nick, const char *new_nick);
void IrcNickSetPrefix(uint8_t win, const char *nick, char prefix, uint8_t add);
void IrcNickGet(uint8_t win, uint8_t idx, char *prefix_out, char *nick_out);
uint8_t IrcNickComplete(uint8_t win, const char *pfx, uint8_t pfx_len,
                        uint8_t match_idx, char *out_nick);

/* Input history (32 x 160 B) */
void IrcHistPush(const char *line);
uint8_t IrcHistGet(uint8_t rev_idx, char *dst, uint8_t cap);

/* Channel /list browser cache (128 x 64 B) */
void IrcListClear(void);
void IrcListAdd(const char *chan, uint16_t users, const char *topic);
void IrcListGet(uint16_t idx, irc_list_rec_t *out);

/* Ignore & highlight keyword lists */
uint8_t IrcIgnoreCheck(const char *nick);
uint8_t IrcIgnoreAdd(const char *nick);
uint8_t IrcIgnoreRemove(const char *nick);
void IrcIgnoreGet(uint8_t idx, char *out);

uint8_t IrcHlCheck(const char *text);
uint8_t IrcHlAdd(const char *word);
void IrcHlGet(uint8_t idx, char *out);

/* Raw IRC TCP RX (4 KiB) & TX (2 KiB) SPI RAM ring buffers */
void IrcRingReset(void);
uint16_t IrcRxAvail(void);
uint16_t IrcRxFree(void);
void IrcRxPush(const uint8_t *data, uint16_t len);
uint8_t IrcRxPopByte(void);

uint16_t IrcTxAvail(void);
uint16_t IrcTxFree(void);
void IrcTxPush(const uint8_t *data, uint16_t len);
uint16_t IrcTxPop(uint8_t *dst, uint16_t max_len);

/* Case-insensitive ASCII comparison helpers */
int8_t irc_stricmp(const char *a, const char *b);
int8_t irc_stricmp_P(const char *a, const char *b_pgm);
int8_t irc_strnicmp(const char *a, const char *b, uint8_t n);
int8_t irc_strnicmp_P(const char *a, const char *b_pgm, uint8_t n);
const char *irc_stristr(const char *hay, const char *needle);
uint8_t irc_stristr_P(const char *hay, const char *needle_pgm);

#endif /* IRC_SPIRAM_H */
