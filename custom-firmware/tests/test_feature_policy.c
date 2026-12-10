#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include "un_rx_filter.h"
#define UN_FEATURE_POLICY_HOST_TEST 1
typedef int esp_err_t;
typedef int wifi_mode_t;
typedef int wifi_storage_t;
typedef int smartconfig_start_config_t;
typedef int esp_wps_config_t;
typedef int wifi_scan_config_t;
typedef int *SemaphoreHandle_t;
#define WIFI_MODE_NULL 0
#define WIFI_MODE_STA 1
#define WIFI_MODE_AP 2
#define WIFI_STORAGE_FLASH 0
#define WIFI_STORAGE_RAM 1
#define ESP_OK 0
#define ESP_ERR_INVALID_STATE -2
#define ESP_ERR_WIFI_NOT_STARTED -3
#define ESP_ERR_NOT_SUPPORTED -4
#define ERR_OK 0
#define portMAX_DELAY 10000
static int mode=3,persistence,nvs_writes,sc_started,wps_started,sc_stopped,wps_stopped,scans,queue_error,lwip_error,mdns_error;
static uint32_t applied;
static int real_mode_error;
static esp_err_t esp_wifi_get_mode(int *m){*m=mode;return 0;}
esp_err_t __real_esp_wifi_set_storage(int p){persistence=p;return 0;}
esp_err_t __real_esp_wifi_set_mode(int m){if(real_mode_error)return -1;if(persistence==0)++nvs_writes;mode=m;return 0;}
esp_err_t __real_esp_smartconfig_start(const int *p){(void)p;++sc_started;return 0;}
esp_err_t __real_esp_smartconfig_stop(void){++sc_stopped;return 0;}
esp_err_t __real_esp_wifi_wps_enable(const int *p){(void)p;++wps_started;return 0;}
esp_err_t __real_esp_wifi_wps_disable(void){++wps_stopped;return 0;}
esp_err_t __real_esp_wifi_wps_start(int t){(void)t;return 0;}
esp_err_t __real_esp_wifi_scan_start(const int *p,bool b){(void)p;(void)b;++scans;return 0;}
static esp_err_t esp_wifi_scan_stop(void){return ESP_ERR_WIFI_NOT_STARTED;}
static SemaphoreHandle_t xSemaphoreCreateBinary(void){return calloc(1,sizeof(int));}
static int xSemaphoreGive(SemaphoreHandle_t s){*s=1;return 1;}
static int xSemaphoreTake(SemaphoreHandle_t s,int t){(void)t;assert(*s);return 1;}
static void vSemaphoreDelete(SemaphoreHandle_t s){free(s);}
static int tcpip_callback(void(*fn)(void*),void *p){if(queue_error)return -1;fn(p);return 0;}
int un_lwip_feature_policy(uint32_t old,uint32_t next){assert((old&UN_FEATURE_POLICY_MASK)==applied);assert(un_feature_disabled(UN_FEATURE_POLICY_MASK)==!!(next&UN_FEATURE_POLICY_MASK));if(lwip_error)return 0;applied=next&UN_FEATURE_POLICY_MASK;return 1;}
int un_mdns_feature_policy(int off){(void)off;return mdns_error;}
#include "../src/un_feature_policy.c"
int main(void){
 assert(un_rx_filter_get_mask()==0);
#ifdef CONFIG_UN_NANO
 assert(__wrap_esp_smartconfig_start(NULL)==ESP_ERR_NOT_SUPPORTED && __wrap_esp_wifi_wps_enable(NULL)==ESP_ERR_NOT_SUPPORTED);
 assert(__wrap_esp_wifi_wps_start(1)==ESP_ERR_NOT_SUPPORTED);
 assert(__wrap_esp_smartconfig_stop()==ESP_OK && __wrap_esp_wifi_wps_disable()==ESP_OK);
#else
 assert(__wrap_esp_smartconfig_start(NULL)==0 && __wrap_esp_wifi_wps_enable(NULL)==0);
#endif
 assert(un_rx_filter_set_mask(0x3ffe));assert(mode==1 && persistence==0 && !nvs_writes);
#ifdef CONFIG_UN_NANO
 assert(sc_stopped==0 && wps_stopped==0);
#else
 assert(sc_stopped==1 && wps_stopped==1);
#endif
 assert(__wrap_esp_wifi_set_mode(3)==ESP_ERR_INVALID_STATE);
 assert(__wrap_esp_smartconfig_start(NULL)==ESP_ERR_INVALID_STATE);
 assert(__wrap_esp_wifi_wps_enable(NULL)==ESP_ERR_INVALID_STATE);
 assert(__wrap_esp_wifi_wps_start(1)==ESP_ERR_INVALID_STATE);
 assert(__wrap_esp_wifi_scan_start(NULL,false)==ESP_ERR_INVALID_STATE);
 assert(!un_rx_filter_set_mask(0x4000) && un_rx_filter_get_mask()==0x3ffe);
 assert(un_rx_filter_set_mask(0));assert(mode==3 && !nvs_writes && persistence==0);
 assert(__wrap_esp_wifi_scan_start(NULL,false)==0 && scans==1);
#ifdef CONFIG_UN_NANO
 assert(sc_started==0 && wps_started==0);
#else
 assert(sc_started==1 && wps_started==1); /* clearing never restarts enrollment */
#endif
 queue_error=1;assert(!un_rx_filter_set_mask(0x0800));assert(mode==3 && !un_rx_filter_get_mask());queue_error=0;
 real_mode_error=1;assert(!un_rx_filter_set_mask(0x0800));assert(!un_rx_filter_get_mask() && !nvs_writes);real_mode_error=0;
 assert(un_rx_filter_set_mask(0x0800));assert(mode==1);
 assert(__wrap_esp_wifi_set_mode(1)==0);assert(un_rx_filter_set_mask(0) && mode==1);
 /* Every high bit operates independently of its neighbors and the RX bits. */
 for(uint32_t bit=0x100;bit<=0x2000;bit<<=1){
  assert(un_rx_filter_set_mask(bit));assert(un_feature_disabled(bit));
  assert(!un_feature_disabled(UN_FEATURE_POLICY_MASK&~bit));
  assert(un_rx_filter_set_mask(bit|2));assert(un_rx_filter_get_mask()==(bit|2));
  assert(un_rx_filter_set_mask(2));assert(!un_feature_disabled(UN_FEATURE_POLICY_MASK));
 }
 lwip_error=1;assert(!un_rx_filter_set_mask(0x100));assert(un_rx_filter_get_mask()==2 && !un_feature_disabled(0x100));lwip_error=0;
 mdns_error=1;assert(!un_rx_filter_set_mask(0x200));assert(un_rx_filter_get_mask()==2);mdns_error=0;
 assert(un_rx_filter_set_mask(0));
 puts("PASS: universal independent feature mask, volatile SoftAP suppression/restoration, blocked starts, provisioning cancellation, scan guard, failures and no NVS mode writes");
}
