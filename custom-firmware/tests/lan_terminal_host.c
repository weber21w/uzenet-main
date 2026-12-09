#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <strings.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>
#include <assert.h>
#include <sys/socket.h>
#include <unistd.h>
#define CONFIG_UN_LAN_TERMINAL 1
#define pdPASS 1
#define pdTRUE 1
#define portMAX_DELAY 0xffffffffu
#define portTICK_PERIOD_MS 1
#define ESP_AT_PARA_PARSE_RESULT_OK 0
#define ESP_AT_RESULT_CODE_ERROR 1
#define ESP_AT_RESULT_CODE_OK 0
typedef pthread_mutex_t *SemaphoreHandle_t;
typedef void *TaskHandle_t;
static SemaphoreHandle_t xSemaphoreCreateMutex(void){pthread_mutex_t *p=malloc(sizeof(*p));assert(p);pthread_mutex_init(p,NULL);return p;}
static int xSemaphoreTake(SemaphoreHandle_t p,unsigned wait){return (wait?pthread_mutex_lock(p):pthread_mutex_trylock(p))==0?pdTRUE:0;}
static int xSemaphoreGive(SemaphoreHandle_t p){return pthread_mutex_unlock(p);}
static uint32_t xTaskGetTickCount(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000);}
static void vTaskDelay(unsigned n){struct timespec t={n/1000,(n%1000)*1000000};nanosleep(&t,NULL);}
struct launch {void (*fn)(void *);void *p;};
static void *launch(void *p){struct launch l=*(struct launch *)p;free(p);l.fn(l.p);return NULL;}
static int xTaskCreate(void (*fn)(void *),const char *name,unsigned stack,void *p,int priority,TaskHandle_t *out){(void)name;(void)stack;(void)priority;struct launch *l=malloc(sizeof(*l));l->fn=fn;l->p=p;pthread_t thread;*out=(void *)1;int e=pthread_create(&thread,NULL,launch,l);if(e)return 0;pthread_detach(thread);return pdPASS;}
static void vTaskDelete(void *p){(void)p;pthread_exit(NULL);}
static SemaphoreHandle_t un_tx_lock,un_writer_lock;
static bool un_ready=true;
static struct {bool active;} un_session;
static bool un_boot_owned(void){return false;}
static int esp_at_get_para_as_digit(int index,int32_t *out){(void)index;*out=8077;return 0;}
static pthread_mutex_t serial=PTHREAD_MUTEX_INITIALIZER;
static uint8_t tx[65536],rx[65536],capture[65536];
static unsigned txh,txt,rxh,rxt,captured;
static int32_t at_port_get_data_length(void){pthread_mutex_lock(&serial);int n=rxt-rxh;pthread_mutex_unlock(&serial);return n;}
static int32_t at_port_read_data(uint8_t *p,int32_t n){pthread_mutex_lock(&serial);int32_t done=0;while(done<n&&rxh<rxt)p[done++]=rx[rxh++&65535];pthread_mutex_unlock(&serial);return done;}
static int32_t at_port_write_data(uint8_t *p,int32_t n){pthread_mutex_lock(&serial);assert(txt-txh+(unsigned)n<65536);for(int32_t i=0;i<n;i++)tx[txt++&65535]=p[i];pthread_mutex_unlock(&serial);return n;}
static bool esp_at_port_recv_data_notify(int32_t n,unsigned timeout){(void)n;(void)timeout;return true;}
#include "../firmware/un_lan.inc"
static LtDecoder avr;
static uint8_t pending[4];
static bool pending_peer,corrupt_input;
static void avr_send(uint8_t type,uint16_t seq,const uint8_t *p,uint8_t n){uint8_t wire[LT_WIRE];uint8_t count=lt_encode(wire,type,seq,p,n);pthread_mutex_lock(&serial);for(uint8_t i=0;i<count;i++)rx[rxt++&65535]=wire[i];pthread_mutex_unlock(&serial);}
void pump_echo(int approve){
 for(;;){pthread_mutex_lock(&serial);int b=txh<txt?tx[txh++&65535]:-1;pthread_mutex_unlock(&serial);if(b<0)break;
  if(lt_feed(&avr,(uint8_t)b)){uint8_t *p=avr.data;if(p[0]==LT_PEER){memcpy(pending,p+4,4);pending_peer=true;}else if(p[0]==LT_INPUT){pthread_mutex_lock(&serial);for(uint8_t i=0;i<p[3];i++)rx[rxt++&65535]=p[4+i]^(corrupt_input&&!i?1:0);pthread_mutex_unlock(&serial);}
   else if(p[0]==LT_OUTPUT)avr_send(p[0],p[1]|(uint16_t)p[2]<<8,p+4,p[3]);}
 }
 if(approve&&pending_peer){avr_send(LT_APPROVE,0,pending,4);pending_peer=false;}
 ul_tick();
}
static void *core(void *unused){(void)unused;while(ul_live()){if(ul_active){uint8_t b[32];int n=ul_read(b,sizeof b);if(n>0){pthread_mutex_lock(&serial);memcpy(capture+captured,b,n);captured+=(unsigned)n;pthread_mutex_unlock(&serial);ul_write(b,n);}}vTaskDelay(1);}return NULL;}
int start_terminal(void){un_tx_lock=xSemaphoreCreateMutex();un_writer_lock=xSemaphoreCreateMutex();int result=un_setup_lan(1);if(result==0){pthread_t thread;pthread_create(&thread,NULL,core,NULL);pthread_detach(thread);}return result;}
unsigned captured_bytes(void){pthread_mutex_lock(&serial);unsigned n=captured;pthread_mutex_unlock(&serial);return n;}
unsigned copy_capture(uint8_t *out,unsigned size){pthread_mutex_lock(&serial);unsigned n=captured<size?captured:size;memcpy(out,capture,n);pthread_mutex_unlock(&serial);return n;}
void end_terminal(void){ul_ending=true;}
int terminal_active(void){return ul_active;}
void expire_terminal(void){ul_start=xTaskGetTickCount()-LT_SECONDS*1000u;}

void sequence_near_wrap(void){xSemaphoreTake(ul_lock,portMAX_DELAY);ul_in_seq=65534;xSemaphoreGive(ul_lock);}

unsigned output_bytes(void){xSemaphoreTake(ul_lock,portMAX_DELAY);unsigned n=ul_tail-ul_head;xSemaphoreGive(ul_lock);return n;}

int late_input_blocked(void){
 uint8_t text[]={65,84,13,10};avr_send(LT_INPUT,(uint16_t)(ul_in_seq+1),text,sizeof text);ul_tick();
 uint8_t b[32];return ul_fenced&&ul_available()==0&&ul_read(b,sizeof b)==0&&at_port_get_data_length()==0;
}

void corrupt_next_input(void){corrupt_input=true;}
