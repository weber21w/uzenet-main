/* Bench-only, live RAM trace. No payload storage, NVS or RTC writes. */
#include "un_rx_path.h"
#include "un_build.h"
#include "lwip/pbuf.h"
#include "esp_heap_caps.h"
#ifndef CONFIG_UN_RX_PATH_COPY
#define CONFIG_UN_RX_PATH_COPY 0
#endif
static UnRxPath un_rx_path;
static uint8_t un_rx_window_armed;
static uint32_t un_rx_clock(void){return (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS;}
static void un_rx_ready(void){if(un_rx_path.words[UNRP_MAGIC]!=UN_RX_PATH_MAGIC)unrp_init(&un_rx_path,UN_BUILD_ID,CONFIG_UN_RX_PATH_COPY);}
void un_rx_path_driver(const void *p,uint16_t n){taskENTER_CRITICAL();un_rx_ready();unrp_arrival(&un_rx_path,0,unrp_ethernet(p,n),un_rx_clock());taskEXIT_CRITICAL();}
void un_rx_path_bind(struct pbuf *p,const void *frame,uint16_t n,int driver){taskENTER_CRITICAL();un_rx_ready();unrp_bind(&un_rx_path,(uintptr_t)p,unrp_ethernet(frame,n),driver,un_rx_clock());taskEXIT_CRITICAL();}
void un_rx_path_mark(struct pbuf *p,unsigned flag){taskENTER_CRITICAL();un_rx_ready();for(;p;p=p->next)unrp_mark(&un_rx_path,(uintptr_t)p,flag,p->ref);taskEXIT_CRITICAL();}
void un_rx_path_tcp(struct pbuf *p){taskENTER_CRITICAL();un_rx_ready();unrp_arrival(&un_rx_path,1,unrp_tcp(p->payload,p->len,p->tot_len),un_rx_clock());unrp_mark(&un_rx_path,(uintptr_t)p,UNRP_TCP,p->ref);taskEXIT_CRITICAL();}
void un_rx_path_failure(unsigned kind){taskENTER_CRITICAL();un_rx_ready();if(kind<UNRP_WORDS)++un_rx_path.words[kind];taskEXIT_CRITICAL();}
void un_rx_path_tcp_error(struct pbuf *p,unsigned kind){if(unrp_tcp(p->payload,p->len,p->tot_len).valid)un_rx_path_failure(kind);}
void un_rx_path_free(struct pbuf *p,int driver){taskENTER_CRITICAL();un_rx_ready();unrp_release(&un_rx_path,(uintptr_t)p,driver,p->ref,un_rx_clock());taskEXIT_CRITICAL();}
/* The allocator can lock: sample outside the pbuf/trace critical section.
 * Free callbacks use the latest worker sample, not an allocator call. */
static void un_rx_path_tick(void){uint32_t heap=heap_caps_get_free_size(MALLOC_CAP_8BIT);taskENTER_CRITICAL();un_rx_ready();unrp_heap(&un_rx_path,heap);for(unsigned i=0;i<UN_RX_PATH_SLOTS;++i)if(un_rx_path.buffers[i].key)un_rx_path.buffers[i].refs=((struct pbuf *)un_rx_path.buffers[i].key)->ref;unrp_sample(&un_rx_path,un_rx_clock());taskEXIT_CRITICAL();}
static uint8_t un_rx_path_page(uint8_t page,uint8_t out[24]){un_rx_path_tick();taskENTER_CRITICAL();unsigned ok=unrp_page(&un_rx_path,page,out);if(page==10&&!un_rx_window_armed){un_rx_window_armed=1;if(!un_rx_path.words[UNRP_DRIVER_PACKETS])unrp_window(&un_rx_path,un_rx_clock());}taskEXIT_CRITICAL();return ok;}
