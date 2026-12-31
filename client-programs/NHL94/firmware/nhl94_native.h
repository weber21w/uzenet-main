#pragma once
#include <stdint.h>
int nhl94_native_step(void *user,void *context,uint32_t model,uint32_t compatibility,
    const uint8_t *input,uint16_t input_len,uint8_t *output,uint16_t output_cap,uint16_t *output_len);
