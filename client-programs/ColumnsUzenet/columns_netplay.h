#ifndef COLUMNS_NETPLAY_H
#define COLUMNS_NETPLAY_H
#include <stdint.h>
#define CN_QUEUE 16u
#define CN_LOCAL_QUEUE 16u
#define CN_PACKET 4u
#define CN_CHANNEL 0xc7u
/* Owner records: six compact controls, four garbage bits, three curse bits,
 * final and loss. Each owner advances independently; effects are accepted
 * on the recipient's timeline and replayed at that exact tick. */
#define CN_FINAL 0x2000u
#define CN_LOST 0x4000u
typedef struct {
    uint16_t local[CN_LOCAL_QUEUE], remote[CN_QUEUE];
    uint16_t captured, sent, received, tick;
    uint8_t tx[CN_PACKET];
    uint8_t tx_length, seat, failed;
    uint8_t garbage[2], curses[6] /* two four-bit credit counts per curse */;
} ColumnsNetplay;
void CN_Init(ColumnsNetplay *n, uint8_t seat);
uint8_t CN_Capture(ColumnsNetplay *n, uint16_t record);
void CN_Flush(ColumnsNetplay *n);
uint8_t CN_Receive(ColumnsNetplay *n, const uint8_t *data, uint8_t length);
uint8_t CN_Remote(ColumnsNetplay *n, uint16_t *record);
void CN_Offer(ColumnsNetplay *n, uint8_t source, uint8_t garbage, uint8_t curse);
uint16_t CN_Effects(ColumnsNetplay *n);
uint8_t CN_Accept(ColumnsNetplay *n, uint8_t player, uint16_t record);
#endif

