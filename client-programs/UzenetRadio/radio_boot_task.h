#ifndef RADIO_BOOT_TASK_H
#define RADIO_BOOT_TASK_H
#include <stdint.h>
#include "uzenet_boot_client.h"

typedef struct {
    uint16_t since, limit, ping, started;
    uint32_t baud;
    uint8_t state, operation, next, length, position, retry, result;
    uint8_t ok, error, fail, received;
    uint8_t failed_state, rejected, rx_count;
    uint8_t verify_retry, rx_tail_pos, rx_tail_count, rx_tail[16];
    /* Resume diagnosis: STATUS digit and +CIPMODE digit, 0 = not yet asked,
     * '?' = asked without a usable answer. */
    uint8_t link_status, link_mode;
#if defined(RADIO_SSL_ENDPOINT_PROBE) && RADIO_SSL_ENDPOINT_PROBE
    uint8_t bytes[48];
#else
    uint8_t bytes[34];
#endif
} radio_boot_task_t;

enum { RADIO_BOOT_LINK, RADIO_BOOT_IDENTIFY, RADIO_BOOT_RESUME, RADIO_BOOT_BAUD };
enum { RADIO_BOOT_STAGE_TX, RADIO_BOOT_STAGE_ESCAPE, RADIO_BOOT_STAGE_UART,
       RADIO_BOOT_STAGE_VERIFY, RADIO_BOOT_STAGE_SEND, RADIO_BOOT_STAGE_LINK,
       RADIO_BOOT_STAGE_ID, RADIO_BOOT_STAGE_DRAIN, RADIO_BOOT_STAGE_FEATURES };
uint8_t RadioBootFailureStage(const radio_boot_task_t *task);
void RadioBootBegin(radio_boot_task_t *task, uint8_t operation, uint16_t now,
                    uint16_t frames, uint32_t baud, const uint8_t *rom);
/* Bounded work only: at most one TX byte and 16 RX bytes per call. Returns
 * nonzero on completion. All timing uses caller-supplied wrapping frame ticks. */
uint8_t RadioBootPoll(radio_boot_task_t *task, uint16_t now);
uint8_t UzenetPlatformUartTryPut(uint8_t byte);
#endif
