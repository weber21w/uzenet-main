/* AT+RESTORE: the next boot, and only that one, runs the UART at 115200.
 * tools/check_at17.py extracts the restore wrapper into restore_wrap.inc. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define UN_CRASH_HOST_TEST 1
#define RTC_NOINIT_ATTR
#define IRAM_ATTR
#define ESP_OK 0
#define NVS_READWRITE 1
typedef int esp_err_t;typedef int UnLinkNvs;typedef struct {char host[8];} UnLinkRecord;
static bool link_stored,flash_fails;static int wiped,restarts,panics,esp_at_uart_port;static uint32_t baud,saved_baud;
static bool un_link_nvs_load(UnLinkRecord *r){if(link_stored)strcpy(r->host,"un");return link_stored;}
static bool un_link_nvs_store(const UnLinkRecord *r){assert(!strcmp(r->host,"un"));link_stored=true;return true;}
static int nvs_flash_deinit(void){return ESP_OK;}
static int nvs_flash_init(void){return flash_fails?-1:ESP_OK;}
static int nvs_open(const char *n,int m,int *h){(void)n;(void)m;*h=1;return ESP_OK;}
static int nvs_set_u8(int h,const char *k,uint8_t v){(void)h;(void)k;(void)v;return ESP_OK;}
static int nvs_commit(int h){(void)h;return ESP_OK;}
static void nvs_close(int h){(void)h;}
static int uart_set_baudrate(int port,uint32_t rate){assert(port==esp_at_uart_port);baud=rate;return ESP_OK;}
void __real_at_nvm_restore(void){++wiped;link_stored=false;saved_baud=0;}
void __real_esp_restart(void){++restarts;}
void __real_panicHandler(void *frame,int wdt){(void)frame;(void)wdt;++panics;}
#include "restore_wrap.inc"
#include "un_crash.inc"

/* A reset clears RAM but not un_crash; at_uart_init loads or saves 9600. */
static uint32_t boot(void){
    un_restoring=0;if(!saved_baud)saved_baud=9600;
    baud=saved_baud;un_restore_baud();return baud;
}
static void restore(void){__wrap_at_nvm_restore();__wrap_esp_restart();}

int main(void){
    memset((void *)un_crash,0xa5,sizeof un_crash);assert(boot()==9600); /* Power-on noise. */
    memset((void *)un_crash,0,sizeof un_crash);assert(boot()==9600);
    __wrap_esp_restart();assert(boot()==9600 && un_crash_valid());      /* AT+RST. */
    for(int variant=0;variant<4;++variant){                              /* With/without a link; NVS trouble. */
        link_stored=variant&1;flash_fails=variant&2;saved_baud=57600;
        restore();
        assert(boot()==115200 && saved_baud==9600);
        assert(link_stored==(variant==1));
        assert(un_crash_valid() && ((un_crash[0]>>16)&15u)==3u && !((un_crash[0]>>8)&255u)); /* Reported as a plain restart. */
        assert(boot()==9600 && boot()==9600);
        flash_fails=false;
    }
    restore();assert(boot()==115200);__wrap_esp_restart();assert(boot()==9600);
    restore();un_crash[1]^=1u;assert(boot()==9600);                      /* Damaged record. */
    uint32_t frame[32]={0};
    restore();un_restoring=0;__wrap_panicHandler(frame,0);assert(boot()==9600 && un_crash_valid());
    frame[20]=1;__wrap_panicHandler(frame,0);assert(boot()==9600);       /* Exception cause 1 is not a restore. */
    __wrap_panicHandler(frame,1);assert(boot()==9600);
    assert(wiped==7 && panics==3);
    puts("PASS: AT+RESTORE restarts once at 115200, then 9600; other restarts and crashes unchanged");
}
