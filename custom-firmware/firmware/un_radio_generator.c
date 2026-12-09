#include "sdkconfig.h"
#ifdef CONFIG_UN_RADIO_GENERATOR
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "un_uart_path.h"
#ifndef UN_RADIO_HOST
#define UN_RADIO_HOST "10.83.244.186"
#endif
#ifndef UN_RADIO_PORT
#define UN_RADIO_PORT 18081
#endif
static uint8_t generator_buffer[1460];
#ifdef CONFIG_UN_RADIO_GENERATOR_MATRIX
static uint32_t generator_options[2];
void un_radio_generator_options(uint32_t out[2]){memcpy(out,generator_options,sizeof generator_options);}
#endif
static uint32_t generator_ms(void){return (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS;}
/* Isolated bench: one bounded socket, generated known data, no UART bulk I/O.
 * Result is payload bytes queued, total elapsed ms, terminal code. */
int un_radio_generate(unsigned rate,unsigned frames,uint32_t out[3]){
 uint32_t begin=generator_ms(),sent=0;int fd=-1,code=6;out[0]=out[1]=0;out[2]=6;
 unsigned write_bytes=sizeof generator_buffer;int nodelay=1;
#ifdef CONFIG_UN_RADIO_GENERATOR_MATRIX
 generator_options[0]=generator_options[1]=0;
#endif
 if(rate<1000||rate>44744||frames<1||frames>500||frames*528u>rate*60u)goto done;
 code=1;fd=lwip_socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(fd<0)goto done;
 code=2;int flags=lwip_fcntl(fd,F_GETFL,0);if(flags<0||lwip_fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0)goto done;
 struct sockaddr_in address;memset(&address,0,sizeof address);address.sin_family=AF_INET;address.sin_port=htons(UN_RADIO_PORT);address.sin_addr.s_addr=inet_addr(UN_RADIO_HOST);
 code=3;int connected=lwip_connect(fd,(struct sockaddr *)&address,sizeof address);
 if(connected<0&&errno!=EINPROGRESS)goto done;
 if(connected<0){fd_set writes;FD_ZERO(&writes);FD_SET(fd,&writes);struct timeval wait={10,0};int error=0;socklen_t size=sizeof error;
  if(lwip_select(fd+1,NULL,&writes,NULL,&wait)<=0||lwip_getsockopt(fd,SOL_SOCKET,SO_ERROR,&error,&size)<0||error)goto done;
 }
 code=2;if(lwip_fcntl(fd,F_SETFL,flags)<0)goto done;
 struct timeval timeout={20,0};if(lwip_setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout)<0)goto done;
#ifdef CONFIG_UN_RADIO_GENERATOR_MATRIX
 /* Isolated bench only: PC sends UGC1, LE16 write size, NODELAY, reserved0.
  * Receive exactly the bounded header before sending the unchanged test data.
  * Never persist options or change the stack's recovery/timer configuration. */
 code=7;struct timeval config_timeout={5,0};uint8_t config[8];
 if(lwip_setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&config_timeout,sizeof config_timeout)<0)goto done;
 for(unsigned at=0;at<sizeof config;){int got=lwip_recv(fd,config+at,sizeof config-at,0);if(got<=0)goto done;at+=(unsigned)got;}
 write_bytes=(unsigned)config[4]|((unsigned)config[5]<<8);nodelay=config[6];
 if(memcmp(config,"UGC1",4)||!write_bytes||write_bytes>sizeof generator_buffer||nodelay>1||config[7])goto done;
#endif
 code=2;if(lwip_setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&nodelay,sizeof nodelay)<0)goto done;
#ifdef CONFIG_UN_RADIO_GENERATOR_MATRIX
 generator_options[0]=write_bytes;generator_options[1]=(uint32_t)nodelay;
#endif
 UnUartStream generator;unut_init(&generator);uint32_t started=generator_ms(),total=frames*528u;
 while(sent<total){
  if(generator_ms()-started>=60000u){code=5;goto done;}
  unsigned n=total-sent;if(n>write_bytes)n=write_bytes;unut_generate(&generator,generator_buffer,n);
  for(unsigned at=0;at<n;){int wrote=lwip_send(fd,generator_buffer+at,n-at,0);if(wrote<=0){code=4;goto done;}at+=wrote;sent+=wrote;}
  uint32_t target=(uint32_t)(((uint64_t)sent*1000u+rate-1u)/rate);
  while(generator_ms()-started<target)vTaskDelay(1);
 }
 /* Existing matcher recognizes this end marker at a frame boundary. */
 for(unsigned at=0;at<4;){int wrote=lwip_send(fd,"UZR1"+at,4-at,0);if(wrote<=0){code=4;goto done;}at+=wrote;}
 code=0;
done:
 if(fd>=0)lwip_close(fd);
#ifdef CONFIG_UN_PACKET_FLIGHT
 extern void un_uart_packet_seal(void);un_uart_packet_seal();
#endif
 out[0]=sent;out[1]=generator_ms()-begin;out[2]=(uint32_t)code;return code;
}
#endif
