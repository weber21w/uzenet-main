#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include "freertos/semphr.h"
#include "un_uart_handoff.h"
SemaphoreHandle_t xSemaphoreCreateBinary(void){sem_t *s=malloc(sizeof(*s));assert(s);assert(!sem_init(s,0,0));return s;}
int xSemaphoreTake(SemaphoreHandle_t p,TickType_t timeout){
 int r;if(!timeout)r=sem_trywait(p);else do{r=sem_wait(p);}while(r&&errno==EINTR);
 return !r;
}
int xSemaphoreGive(SemaphoreHandle_t p){return sem_post(p)==0;}
TickType_t xTaskGetTickCount(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000);}
static sem_t item,space;
static pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t condition=PTHREAD_COND_INITIALIZER;
static uint8_t shared[1460],a[1460],b[1460],received[2][1460];
static unsigned length,entered,released,producer_done,copies,controls;
static int guarded,send_error;
void __real_at_transparent_transmit_preprocess(uint8_t *p,int32_t n){
 if(!n||(n==3&&!memcmp(p,"+++",3))){controls++;return;}
 pthread_mutex_lock(&mutex);memcpy(shared,p,(size_t)n);copies++;pthread_cond_broadcast(&condition);pthread_mutex_unlock(&mutex);
 assert(!sem_wait(&space));length=(unsigned)n;assert(!sem_post(&item));
}
static int32_t network_send(uint8_t *p,int32_t n){
 pthread_mutex_lock(&mutex);unsigned index=entered++;
 pthread_cond_broadcast(&condition);
 while(!released)pthread_cond_wait(&condition,&mutex);
 memcpy(received[index],p,(size_t)n);pthread_mutex_unlock(&mutex);
 return send_error?-1:n;
}
static void *consumer(void *unused){
 (void)unused;
 for(unsigned i=0;i<2;i++){
  assert(!sem_wait(&item));unsigned n=length;assert(!sem_post(&space));
  int32_t result=guarded?un_uart_handoff_send(shared,(int32_t)n,network_send):network_send(shared,(int32_t)n);
  assert(result==(send_error?-1:(int32_t)n));
 }
 return NULL;
}
static void *producer(void *unused){
 (void)unused;
 if(guarded){__wrap_at_transparent_transmit_preprocess(a,1460);__wrap_at_transparent_transmit_preprocess(b,1460);}
 else{__real_at_transparent_transmit_preprocess(a,1460);__real_at_transparent_transmit_preprocess(b,1460);}
 pthread_mutex_lock(&mutex);producer_done=1;pthread_cond_broadcast(&condition);pthread_mutex_unlock(&mutex);return NULL;
}
static void trial(int fix,int error){
 guarded=fix;send_error=error;length=entered=released=producer_done=copies=0;memset(received,0,sizeof(received));
 assert(!sem_init(&item,0,0));assert(!sem_init(&space,0,1));pthread_t c,p;
 assert(!pthread_create(&c,NULL,consumer,NULL));assert(!pthread_create(&p,NULL,producer,NULL));
 pthread_mutex_lock(&mutex);while(!entered)pthread_cond_wait(&condition,&mutex);
 if(!fix){while(!producer_done)pthread_cond_wait(&condition,&mutex);assert(copies==2);}
 else{
  struct timespec deadline;clock_gettime(CLOCK_REALTIME,&deadline);deadline.tv_nsec+=20000000;if(deadline.tv_nsec>=1000000000){deadline.tv_nsec-=1000000000;deadline.tv_sec++;}
  while(pthread_cond_timedwait(&condition,&mutex,&deadline)!=ETIMEDOUT){}
  assert(!producer_done&&copies==1);assert(!memcmp(shared,a,sizeof(a)));
 }
 released=1;pthread_cond_broadcast(&condition);pthread_mutex_unlock(&mutex);
 assert(!pthread_join(p,NULL));assert(!pthread_join(c,NULL));
 if(fix){assert(!memcmp(received[0],a,sizeof(a)));assert(!memcmp(received[1],b,sizeof(b)));}
 else{assert(memcmp(received[0],a,sizeof(a)));assert(!memcmp(received[0],b,sizeof(b)));}
 sem_destroy(&item);sem_destroy(&space);
}
int main(void){
 for(unsigned i=0;i<1460;i++){a[i]=(uint8_t)(i*7+11);b[i]=(uint8_t)(i*13+97);}
 trial(0,0); // Negative control reproduces the stock static-buffer overwrite.
 __wrap_at_transparent_transmit_preprocess((uint8_t *)"+++",3);
 __wrap_at_transparent_transmit_preprocess(NULL,0);assert(controls==2);
 for(unsigned i=0;i<20;i++)trial(1,i&1);
 uint32_t stats[4];un_uart_handoff_stats(stats);assert(stats[0]==1&&stats[1]==40&&stats[2]==40&&stats[3]>=10);
 puts("PASS: overwrite reproduced without guard; guarded success/error sends preserve both blocks; escape/empty calls complete;20 blocked-send cycles");return 0;
}
