/* UzeNet automatic TLS bootstrap for Espressif ESP8266 NONOS SDK v3.0 / AT 1.7.
 *
 * The extension does not implement TLS. It stores one preferred UzeNet host and,
 * after the saved Wi-Fi configuration obtains an IP, feeds normal AT commands
 * back into Espressif's AT parser with at_fake_uart_rx(). The ordinary AT TLS
 * client therefore loads the client certificate/private key from its standard
 * partition and emits the ordinary CONNECT indication on UART.
 */
#include "uzenet_autolink.h"
#include "osapi.h"
#include "os_type.h"
#include "spi_flash.h"
#include <stddef.h>

#define UZAL_MAGIC   0x4C415A55UL /* "UZAL" little endian */
#define UZAL_VERSION 1u
#define UZAL_HOST_MAX 63u
#define UZAL_POLL_MS 250u
#define UZAL_STEP_MS 300u

typedef struct {
    uint32 magic;
    uint8 version;
    uint8 enabled;
    uint16 port;
    char host[UZAL_HOST_MAX + 1u];
    uint32 checksum;
} UzenetAutoLinkConfig;

static UzenetAutoLinkConfig s_cfg;
static os_timer_t s_timer;
static uint8 s_stage;

static uint32 ICACHE_FLASH_ATTR cfg_checksum(const UzenetAutoLinkConfig* c)
{
    const uint8* p=(const uint8*)c;
    uint32 h=2166136261UL;
    uint16 n=(uint16)offsetof(UzenetAutoLinkConfig,checksum);
    while(n--){ h^=*p++; h*=16777619UL; }
    return h;
}

static bool ICACHE_FLASH_ATTR host_valid(const char* host)
{
    uint8 n=0;
    if(!host || !host[0]) return false;
    while(host[n]){
        char c=host[n];
        if(n>=UZAL_HOST_MAX) return false;
        if(!((c>='A'&&c<='Z') || (c>='a'&&c<='z') ||
             (c>='0'&&c<='9') || c=='.' || c=='-')) return false;
        ++n;
    }
    if(host[0]=='.' || host[0]=='-' || host[n-1]=='.' || host[n-1]=='-')
        return false;
    return true;
}

static bool ICACHE_FLASH_ATTR cfg_load(void)
{
    os_memset(&s_cfg,0,sizeof(s_cfg));
    if(spi_flash_read(UZENET_AUTOLINK_FLASH_ADDR,(uint32*)&s_cfg,
                      (sizeof(s_cfg)+3u)&~3u)!=SPI_FLASH_RESULT_OK)
        return false;
    if(s_cfg.magic!=UZAL_MAGIC || s_cfg.version!=UZAL_VERSION ||
       s_cfg.port!=UZENET_AUTOLINK_PORT || !s_cfg.enabled ||
       !host_valid(s_cfg.host) || s_cfg.checksum!=cfg_checksum(&s_cfg)){
        os_memset(&s_cfg,0,sizeof(s_cfg));
        return false;
    }
    return true;
}

static bool ICACHE_FLASH_ATTR cfg_save(const char* host)
{
    UzenetAutoLinkConfig c;
    uint32 words[(sizeof(UzenetAutoLinkConfig)+3u)/4u];
    os_memset(&c,0,sizeof(c));
    c.magic=UZAL_MAGIC;
    c.version=UZAL_VERSION;
    c.enabled=1u;
    c.port=UZENET_AUTOLINK_PORT;
    os_strncpy(c.host,host,sizeof(c.host)-1u);
    c.checksum=cfg_checksum(&c);
    os_memset(words,0xff,sizeof(words));
    os_memcpy(words,&c,sizeof(c));
    if(spi_flash_erase_sector((uint16)(UZENET_AUTOLINK_FLASH_ADDR/0x1000UL))
            !=SPI_FLASH_RESULT_OK) return false;
    if(spi_flash_write(UZENET_AUTOLINK_FLASH_ADDR,words,sizeof(words))
            !=SPI_FLASH_RESULT_OK) return false;
    s_cfg=c;
    return true;
}

static bool ICACHE_FLASH_ATTR cfg_disable(void)
{
    if(spi_flash_erase_sector((uint16)(UZENET_AUTOLINK_FLASH_ADDR/0x1000UL))
            !=SPI_FLASH_RESULT_OK) return false;
    os_memset(&s_cfg,0,sizeof(s_cfg));
    return true;
}

static void ICACHE_FLASH_ATTR inject(const char* cmd)
{
    at_fake_uart_rx((uint8*)cmd,(uint32)os_strlen(cmd));
}

static void ICACHE_FLASH_ATTR arm(uint32 ms)
{
    os_timer_disarm(&s_timer);
    os_timer_arm(&s_timer,ms,0);
}

static void ICACHE_FLASH_ATTR autolink_timer(void* arg)
{
    char cmd[104];
    (void)arg;
    if(!s_cfg.enabled || !s_cfg.host[0]) return;

    if(s_stage==0u){
        if(wifi_station_get_connect_status()!=STATION_GOT_IP){
            arm(UZAL_POLL_MS);
            return;
        }
        /* Simple AT configuration commands are deliberately separated by a
         * timer tick. This avoids injecting a second command while libat is
         * still finishing the previous response. */
        inject("AT+CIPSSLCCONF=1\r\n");
        s_stage=1u; arm(UZAL_STEP_MS); return;
    }
    if(s_stage==1u){ inject("AT+CIPMUX=0\r\n"); s_stage=2u; arm(UZAL_STEP_MS); return; }
    if(s_stage==2u){ inject("AT+CIPMODE=0\r\n"); s_stage=3u; arm(UZAL_STEP_MS); return; }

    /* CIPSTART is the final injected command. The stock AT firmware prints its
     * normal CONNECT/ERROR result to the physical UART; Uzebox clients only
     * need to wait for CONNECT and then send their ROM identity. */
    os_sprintf(cmd,"AT+CIPSTART=\"SSL\",\"%s\",%u\r\n",
               s_cfg.host,(unsigned)UZENET_AUTOLINK_PORT);
    inject(cmd);
    s_stage=4u;
}

void ICACHE_FLASH_ATTR UzenetAutoLinkInit(void)
{
    os_timer_disarm(&s_timer);
    os_timer_setfn(&s_timer,autolink_timer,NULL);
    if(cfg_load()){
        s_stage=0u;
        arm(UZAL_POLL_MS);
    }
}

void ICACHE_FLASH_ATTR at_queryCmdUzenet(uint8 id)
{
    char line[104];
    (void)id;
    if(cfg_load())
        os_sprintf(line,"+UZENET:\"%s\",%u,1\r\n",s_cfg.host,(unsigned)UZENET_AUTOLINK_PORT);
    else
        os_sprintf(line,"+UZENET:\"\",%u,0\r\n",(unsigned)UZENET_AUTOLINK_PORT);
    at_port_print(line);
    at_response_ok();
}

void ICACHE_FLASH_ATTR at_setupCmdUzenet(uint8 id,char* pPara)
{
    char host[UZAL_HOST_MAX+1u];
    int32 n;
    (void)id;
    if(!pPara || *pPara!='='){ at_response_error(); return; }
    ++pPara;

    /* AT+UZENET=0 disables automatic boot connection. */
    if(pPara[0]=='0' && pPara[1]=='\r'){
        if(cfg_disable()) at_response_ok(); else at_response_error();
        return;
    }

    os_memset(host,0,sizeof(host));
    n=at_data_str_copy(host,&pPara,UZAL_HOST_MAX);
    if(n<=0 || !host_valid(host) || *pPara!='\r'){
        at_response_error();
        return;
    }
    if(cfg_save(host)) at_response_ok(); else at_response_error();
}

void ICACHE_FLASH_ATTR at_exeCmdUzenet(uint8 id)
{
    (void)id;
    if(!cfg_load()){ at_response_error(); return; }
    s_stage=0u;
    arm(20u);
    at_response_ok();
}

#ifdef UZENET_AUTOLINK_TEST
void ICACHE_FLASH_ATTR UzenetAutoLinkTestTick(void)
{
    autolink_timer(NULL);
}
#endif
