#ifndef AT_CUSTOM_H
#define AT_CUSTOM_H
#include <stdint.h>
#include <stdbool.h>
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef int32_t int32;
typedef struct { char* n; int8_t l; void(*t)(uint8); void(*q)(uint8); void(*s)(uint8,char*); void(*e)(uint8); } at_funcationType;
#define ICACHE_FLASH_ATTR
int32 at_data_str_copy(char* d,char** s,int32 n);
uint32 at_fake_uart_rx(uint8* d,uint32 n);
void at_port_print(const char* s);
void at_response_ok(void);
void at_response_error(void);
#endif
