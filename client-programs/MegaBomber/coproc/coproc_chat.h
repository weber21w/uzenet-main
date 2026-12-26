/* MegaBomber Coprocessor Port 2 PS/2 Keyboard & 1-Line Bottom Chat Bar. */
#ifndef MEGABOMBER_COPROC_CHAT_H
#define MEGABOMBER_COPROC_CHAT_H

#include <stdint.h>

#define MB_CHAT_COLS       38U
#define MB_CHAT_MAX_MSG    31U /* "XXXX: " (6) + 31 = 37 <= 38 cols */
#define MB_CHAT_DISPLAY_FR 360U /* 6 seconds @ 60 Hz */
#define MB_CHAT_COMPOSE_FR 600U /* 10 seconds idle compose timeout */
#define MB_CHAT_COLOR_MSG  0xFFU /* Crisp white */
#define MB_CHAT_COLOR_TYPE 0x3FU /* Bright yellow while typing */
#define MB_CHAT_CHANNEL    1U

/* SPI RAM Bank 1 persistent chat storage (0x1D030..0x1D09F, 0 B AVR SRAM):
 *   0xD030..0xD03F : 4 x 4-byte uppercase short names for seats 0..3
 *   0xD040..0xD05F : 32 B live typing draft
 *   0xD060..0xD07F : 32 B outgoing UzeNet chat TX payload
 *   0xD080..0xD09F : 32 B incoming UzeNet chat RX reassembly buffer
 */
#define MB_CHAT_SPI_BANK     1U
#define MB_CHAT_SPI_NAMES    0xD030U
#define MB_CHAT_SPI_DRAFT    0xD040U
#define MB_CHAT_SPI_TXBUF    0xD060U
#define MB_CHAT_SPI_RXBUF    0xD080U

/* Resident Mode-3 bottom-border strip registers (in videoMode3core.s) */
extern volatile uint8_t mb_chat_color;
extern uint8_t mb_chat_line[MB_CHAT_COLS];

/* Probe Port 2 PS/2 keyboard (0x02 -> 0xCC) and reset display strip. */
void MbChatInit(void);
extern uint8_t mb_chat_kb_present;
static inline uint8_t MbChatKbPresent(void) { return mb_chat_kb_present; }

/* Poll Port 2 PS/2 keyboard + advance display/blink timer (call 1x/frame). */
void MbChatService(void);

/* Name & seat helpers (persisted in SPI RAM across map flashes). */
void MbChatSetLocalSeat(uint8_t seat);
void MbChatSetSeatName(uint8_t seat, const char *raw_name, uint8_t raw_len);

/* Quick-chat emotes (SELECT + D-Pad) & local PROGMEM status banners. */
void MbChatQuickSend(uint8_t emote_idx);
void MbChatShowBanner(const char *pstr);
void MbChatShowBannerIdx(const char *packed, uint8_t idx);

/* UzeNet OOB chat TX/RX hooks driven by pipeline_client.h */
extern uint8_t mb_chat_rx_pending;
extern uint8_t mb_chat_tx_state;
extern uint8_t mb_chat_tx_len;
extern uint8_t mb_chat_tx_off;
void MbChatRxChunk(uint8_t src_mask, uint8_t total, uint8_t offset,
                   const uint8_t *data, uint8_t n);

#endif
