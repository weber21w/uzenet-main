#ifndef BJ_SOURCE_H
#define BJ_SOURCE_H
#include <stdint.h>

enum {
    BJ_SRC_BUILTIN = 0,
    BJ_SRC_SD      = 1,
    BJ_SRC_SPIRAM  = 2
};

extern uint8_t bj_page[256], bj_from_sd, bj_source_kind, bj_mb_flags;
extern uint16_t bj_target_version, bj_native_word;
extern uint32_t bj_target_crc;
extern void (*bj_source_progress)(uint8_t page);
void bj_source_builtin(uint8_t generation);
uint16_t bj_helper_in_page(const uint8_t *page, uint8_t from_flash);
void bj_helper_image(uint8_t *out);
uint8_t bj_source_sd(void);
uint8_t bj_source_spiram(void);
void bj_mailbox_write_result(uint8_t code, uint32_t crc);
uint8_t bj_source_page(uint8_t page);
uint8_t bj_source_verify(void);
#endif
