#include "sdkconfig.h"
#ifdef CONFIG_UN_UART_HANDOFF_FIX
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "un_uart_handoff.h"
/* Pinned AT archive: one at_recv_task producer copies into one shared transmit
 * buffer and queues its pointer. at_process_task borrows it through the send.
 * A dequeue frees a queue slot, not the borrowed buffer. Keep the producer in
 * preprocess until that send returns. Signal BEFORE the consumer queues its
 * ordinary completion notification, so the producer can drain that queue.
 * A binary semaphore permits completion from the other task. */
static SemaphoreHandle_t completed;
static uint32_t queued,done,max_wait_ms;
extern void __real_at_transparent_transmit_preprocess(uint8_t *,int32_t);
void __wrap_at_transparent_transmit_preprocess(uint8_t *p,int32_t n){
 if(!n||(n==3&&!memcmp(p,"+++",3))){__real_at_transparent_transmit_preprocess(p,n);return;}
 if(!completed){completed=xSemaphoreCreateBinary();if(!completed)abort();}
 while(xSemaphoreTake(completed,0)==pdTRUE){}
 TickType_t start=xTaskGetTickCount();queued++;
 __real_at_transparent_transmit_preprocess(p,n);
 if(xSemaphoreTake(completed,portMAX_DELAY)!=pdTRUE)abort();
 uint32_t elapsed=(uint32_t)(xTaskGetTickCount()-start)*portTICK_PERIOD_MS;
 if(elapsed>max_wait_ms)max_wait_ms=elapsed;
}
int32_t un_uart_handoff_send(uint8_t *p,int32_t n,int32_t (*send)(uint8_t *,int32_t)){
 int32_t result=send(p,n);
 if(completed){done++;if(xSemaphoreGive(completed)!=pdTRUE)abort();}
 return result;
}
void un_uart_handoff_stats(uint32_t out[4]){out[0]=1;out[1]=queued;out[2]=done;out[3]=max_wait_ms;}
#endif
