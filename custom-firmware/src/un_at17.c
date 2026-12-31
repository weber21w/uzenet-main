/* AT 1.7 (NONOS) spellings of the Wi-Fi/IP settings commands: +CWMODE_CUR,
 * +CWMODE_DEF and so on. ESP-AT 2.x replaced the pairs with one command plus
 * AT+SYSSTORE. Each old name runs the stock 2.x command with saving forced
 * off (_CUR) or on (_DEF) for that command only; AT+SYSSTORE is not changed.
 * Formats follow the ESP8266 Non-OS AT Instruction Set (2021.08).
 *
 * The suffix is removed while the core dispatches the command and put back in
 * its replies. That needs no command table, which would not fit the 1 MiB
 * image. Commands are dispatched one at a time, by the AT process task.
 *
 * Relies on the hash-checked libesp8266_at_core.a (tools/apply_overlay.py):
 * the at_cmd_process() record starts with the typed name and has the command
 * type at byte 5; these commands reply only through at_port_print(); and the
 * wrapped functions are undefined references in the objects that matter.
 * +SYSMSG shares an object with at_sys_store_mode_is_flash(), so that wrap
 * cannot reach it: its save is skipped or added separately. */
#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
#if defined(CONFIG_UN_ENABLE) && defined(CONFIG_IDF_TARGET_ESP8266) && defined(__XTENSA__) && !defined(UN_AT17_HOST_TEST) && !defined(UN_AT17_C_REF)
/* ESP8266 production builds link firmware/un_at17_xtensa.S to save flash while
 * keeping this portable C reference intact. Guard every ABI constant used by
 * the assembly at compile time (zero runtime bytes). */
#include <stddef.h>
#include "esp_at.h"
#include "esp_wifi.h"
#include "lwip/dns.h"
_Static_assert(sizeof(char *) == 4u, "un_at17_xtensa.S assumes 32-bit pointers");
_Static_assert(ESP_OK == 0, "un_at17_xtensa.S assumes ESP_OK == 0");
_Static_assert(ESP_AT_RESULT_CODE_OK == 0 && ESP_AT_RESULT_CODE_ERROR == 1 &&
               ESP_AT_RESULT_CODE_FAIL == 2, "un_at17_xtensa.S result code ABI");
_Static_assert(ESP_AT_PARA_PARSE_RESULT_OK == 0, "un_at17_xtensa.S parse OK ABI");
_Static_assert(WIFI_STORAGE_FLASH == 0 && WIFI_STORAGE_RAM == 1, "un_at17_xtensa.S wifi storage ABI");
#ifdef CONFIG_LWIP_IPV6
_Static_assert(IPADDR_TYPE_V6 == 6 && offsetof(ip_addr_t, type) == 20u &&
               offsetof(ip_addr_t, u_addr.ip6.addr) == 0u &&
               offsetof(ip_addr_t, u_addr.ip4.addr) == 0u,
               "un_at17_xtensa.S IPv6 ip_addr_t layout");
#else
_Static_assert(offsetof(ip_addr_t, addr) == 0u, "un_at17_xtensa.S IPv4 ip_addr_t layout");
#endif
#elif (defined(CONFIG_UN_ENABLE) && defined(CONFIG_IDF_TARGET_ESP8266)) || defined(UN_AT17_HOST_TEST) || defined(UN_AT17_C_REF)
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef UN_AT17_HOST_TEST
#include "esp_at.h"
#include "esp_wifi.h"
#include "lwip/dns.h"
#endif

enum { TYPE_QUERY=2,TYPE_SETUP=3 };
extern uint8_t __real_at_cmd_process(void *record,uint32_t length);
extern bool __real_at_sys_store_mode_is_flash(void);
extern bool __real_at_nvm_sys_msg_set(const void *record);
extern void __real_at_port_print(char *line);
extern esp_at_para_parse_result_type __real_esp_at_get_para_as_digit(int32_t index,int32_t *value);
extern uint32_t at_get_sys_msg(void);
extern wifi_storage_t un_wifi_storage(void);

/* Name while an old command runs, otherwise NULL. Its '_' is a NUL then, so
 * "CUR" or "DEF" follows the end of the string. */
static const char *un_at17_name;
static bool un_at17_flash;

bool __wrap_at_sys_store_mode_is_flash(void)
{
    return un_at17_name?un_at17_flash:__real_at_sys_store_mode_is_flash();
}
bool __wrap_at_nvm_sys_msg_set(const void *record)
{
    return (un_at17_name && !un_at17_flash) || __real_at_nvm_sys_msg_set(record);
}

/* 1.7 is <mode>,<en> with mode 0 SoftAP, 1 station, 2 both. 2.x is
 * <operate>,<mode> with mode bit 0 station, bit 1 SoftAP. */
static bool un_at17_dhcp(void)
{
    const char *name=un_at17_name;
    return name && name[3]=='D' && !name[7]; /* Not +CWDHCPS. */
}
esp_at_para_parse_result_type __wrap_esp_at_get_para_as_digit(int32_t index,int32_t *value)
{
    if((uint32_t)index>1u || !un_at17_dhcp())return __real_esp_at_get_para_as_digit(index,value);
    esp_at_para_parse_result_type result=__real_esp_at_get_para_as_digit(index^1,value);
    /* A bad 1.7 mode becomes 0, which the 2.x handler rejects. */
    if(result==ESP_AT_PARA_PARSE_RESULT_OK && index)
        *value=(uint32_t)*value<3u?(0x312>>(*value*4))&3:0;
    return result;
}

/* The handlers pass their own writable sprintf buffers. */
void __wrap_at_port_print(char *line)
{
    const char *name=un_at17_name;
    size_t length=name?strlen(name):0;
    char *renamed=NULL;
    if(length && line && !strncmp(line,name,length) && line[length]==':'){
        if(un_at17_dhcp()){
            /* 1.7 reports SoftAP in bit 0 and station in bit 1. */
            if(line[8]=='1' || line[8]=='2')line[8]^=3;
        }else if(name[3]=='J'){
            /* 1.7 ends at <pci_en>: drop the four 2.x numbers after it.
             * Error codes have no comma and are left alone. */
            char *comma=NULL;
            for(unsigned i=0;i<4u && (comma=strrchr(line,','))!=NULL;++i)*comma=0;
            if(comma)strcpy(comma,"\r\n");
        }
        renamed=malloc(strlen(line)+5u);
        if(renamed){
            sprintf(renamed,"%s_%s%s",name,name+length+1u,line+length);
            line=renamed;
        }
    }
    __real_at_port_print(line);
    free(renamed);
}

/* +UART_CUR and +UART_DEF are already stock. +CWCOUNTRY_DEF is refused: the
 * 2.x handler cannot save the country, and OK for a setting that is lost at
 * reset would be worse than ERROR. */
static const char un_at17_names[]="+CWMODE+CWJAP+CWSAP+CWDHCP+CWDHCPS+CIPSTAMAC+CIPAPMAC+CIPSTA+CIPAP+CIPDNS+SYSMSG+CWCOUNTRY+";

/* +CIPDNS query: 1.7 prints one line per server, 2.x one combined line. */
static void __attribute__((noinline)) un_at17_dns(const char *name)
{
    for(unsigned i=0;i<2u;++i){
        const ip_addr_t *ip=dns_getserver(i);
        char line[64];
        if(ip_addr_isany(ip))continue;
        sprintf(line,"%s:%s\r\n",name,ipaddr_ntoa(ip));
        __real_at_port_print(line);
    }
}

uint8_t __wrap_at_cmd_process(void *record,uint32_t length)
{
    char *name=record?*(char **)record:NULL;
    size_t size=name?strlen(name):0;
    if(size<9u)goto stock;
    char *suffix=name+size-4u,first=suffix[1];
    if(suffix[0]!='_' || !strstr("_CUR_DEF",suffix))goto stock;
    bool flash=first=='D';
    /* Look for "+NAME+", so that only whole names match. */
    suffix[0]='+';suffix[1]=0;
    bool known=strstr(un_at17_names,name)!=NULL && !(flash && name[3]=='C');
    suffix[0]='_';suffix[1]=first;
    if(!known)goto stock;

    uint8_t type=((const uint8_t *)record)[sizeof(char *)+1u]; /* Byte 5. */
    if(size==11u && name[4]=='D' && type==TYPE_QUERY){ /* Only +CIPDNS_xxx. */
        un_at17_dns(name);
        return ESP_AT_RESULT_CODE_OK;
    }
    wifi_storage_t before=un_wifi_storage();
    if(esp_wifi_set_storage(flash?WIFI_STORAGE_FLASH:WIFI_STORAGE_RAM)!=ESP_OK)return ESP_AT_RESULT_CODE_ERROR;
    suffix[0]=0;
    un_at17_flash=flash;un_at17_name=name;
    uint8_t result=__real_at_cmd_process(record,length);
    if(result==ESP_AT_RESULT_CODE_OK && flash && type==TYPE_SETUP && name[1]=='S'){
        /* Stock +SYSMSG saved already only if AT+SYSSTORE=1. */
        uint32_t value=at_get_sys_msg();
        if(!__real_at_nvm_sys_msg_set(&value))result=ESP_AT_RESULT_CODE_FAIL;
    }
    un_at17_name=NULL;
    suffix[0]='_';
    (void)esp_wifi_set_storage(before);
    return result;
stock:
    return __real_at_cmd_process(record,length);
}
#endif
