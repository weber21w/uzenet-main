#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "spi_flash.h"
#include "osapi.h"
#include "user_interface.h"
#include "../user/uzenet_autolink.h"

static uint8_t flash_sector[4096];
static uint8_t wifi_status;
static char injected[512];
static size_t injected_len;
static unsigned oks, errors;

SpiFlashOpResult spi_flash_read(uint32 addr,uint32* dst,uint32 size)
{
    assert(addr == UZENET_AUTOLINK_FLASH_ADDR);
    assert(size <= sizeof(flash_sector));
    memcpy(dst, flash_sector, size);
    return SPI_FLASH_RESULT_OK;
}
SpiFlashOpResult spi_flash_write(uint32 addr,uint32* src,uint32 size)
{
    assert(addr == UZENET_AUTOLINK_FLASH_ADDR);
    assert(size <= sizeof(flash_sector));
    memcpy(flash_sector, src, size);
    return SPI_FLASH_RESULT_OK;
}
SpiFlashOpResult spi_flash_erase_sector(uint16 sec)
{
    assert(sec == (uint16)(UZENET_AUTOLINK_FLASH_ADDR / 0x1000UL));
    memset(flash_sector, 0xff, sizeof(flash_sector));
    return SPI_FLASH_RESULT_OK;
}
void os_timer_disarm(os_timer_t* t){ (void)t; }
void os_timer_setfn(os_timer_t* t,void(*fn)(void*),void* a){ (void)t;(void)fn;(void)a; }
void os_timer_arm(os_timer_t* t,uint32 ms,int repeat){ (void)t;(void)ms;(void)repeat; }
uint8 wifi_station_get_connect_status(void){ return wifi_status; }
uint32 at_fake_uart_rx(uint8* d,uint32 n)
{
    assert(injected_len + n < sizeof(injected));
    memcpy(injected + injected_len, d, n);
    injected_len += n;
    injected[injected_len] = 0;
    return n;
}
void at_port_print(const char* s){ (void)s; }
void at_response_ok(void){ ++oks; }
void at_response_error(void){ ++errors; }
int32 at_data_str_copy(char* d,char** s,int32 n)
{
    char *p=*s;
    int32 used=0;
    if(*p!='\"') return -1;
    ++p;
    while(*p && *p!='\"'){
        if(used>=n) return -1;
        d[used++]=*p++;
    }
    if(*p!='\"') return -1;
    d[used]=0;
    ++p;
    *s=p;
    return used;
}

int main(void)
{
    char set_cmd[] = "=\"uzenet.example.net\"\r";
    char disable_cmd[] = "=0\r";
    memset(flash_sector, 0xff, sizeof(flash_sector));

    at_setupCmdUzenet(0, set_cmd);
    assert(oks == 1 && errors == 0);

    wifi_status = 0;
    UzenetAutoLinkInit();
    UzenetAutoLinkTestTick();
    assert(injected_len == 0);

    wifi_status = STATION_GOT_IP;
    UzenetAutoLinkTestTick();
    UzenetAutoLinkTestTick();
    UzenetAutoLinkTestTick();
    UzenetAutoLinkTestTick();
    assert(strcmp(injected,
        "AT+CIPSSLCCONF=1\r\n"
        "AT+CIPMUX=0\r\n"
        "AT+CIPMODE=0\r\n"
        "AT+CIPSTART=\"SSL\",\"uzenet.example.net\",34567\r\n") == 0);

    at_setupCmdUzenet(0, disable_cmd);
    assert(oks == 2 && errors == 0);
    injected_len = 0; injected[0] = 0;
    UzenetAutoLinkInit();
    UzenetAutoLinkTestTick();
    assert(injected_len == 0);

    puts("PASS: saved UzeNet host drives exact automatic SSL boot command sequence");
    return 0;
}
