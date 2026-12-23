/* Opt-in, ten-minute LAN UART loopback terminal. No AT parser shortcut: web
 * input is sent over UART, and is admitted only after the AVR returns its literal bytes.
 * AT output takes the same physical round trip before entering the web ring. */
#ifdef CONFIG_UN_LAN_TERMINAL
#include "lan_terminal.h"
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include <stdlib.h>
#include <stdio.h>
#include "un_lan_page.h"
#define UL_RING 1024u
static SemaphoreHandle_t ul_lock,ul_wire_lock;
static volatile bool ul_enabled,ul_active,ul_ending,ul_fenced;
static volatile TaskHandle_t ul_task;
static uint32_t ul_start,ul_peer,ul_head,ul_tail;
static bool ul_approved;
/* Buffers and HTTP task stack consume no RAM until the tool is selected.
 * UNTool resets the ESP on exit, releasing all terminal allocations. */
typedef struct {uint8_t output[UL_RING],input[128];} UlBuffers;
static UlBuffers *ul_buffers;
#define ul_ring (ul_buffers->output)
#define ul_input (ul_buffers->input)
static uint8_t ul_in_head,ul_in_count;
static LtDecoder ul_decoder;
static uint16_t ul_in_seq,ul_out_seq,ul_echo_out;
static uint8_t ul_last_input[LT_DATA],ul_last_n;
static bool ul_in_wait,ul_out_wait,ul_raw_wait;
static uint8_t ul_raw_count;
static int ul_listener=-1;
static uint32_t ul_now(void){return (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS;}
static bool ul_live(void){return ul_enabled&&!ul_ending&&(uint32_t)(ul_now()-ul_start)<LT_SECONDS*1000u;}
static bool ul_frame(uint8_t type,uint16_t seq,const uint8_t *p,uint8_t n){
 uint8_t wire[LT_WIRE];uint8_t count=lt_encode(wire,type,seq,p,n);bool ok=true;
 xSemaphoreTake(un_tx_lock,portMAX_DELAY);
 for(unsigned i=0;i<count;){int32_t sent=at_port_write_data(wire+i,count-i);if(sent<=0||(unsigned)sent>count-i){ok=false;break;}i+=(unsigned)sent;}
 xSemaphoreGive(un_tx_lock);return ok;
}
static int32_t ul_read(uint8_t *p,int32_t n){
 xSemaphoreTake(ul_lock,portMAX_DELAY);
 int32_t size=ul_fenced?0:ul_in_count;if(n>=0&&size>n)size=n;
 for(int32_t i=0;i<size;i++){if(p)p[i]=ul_input[ul_in_head];ul_in_head=(ul_in_head+1)&127;}
 ul_in_count-=(uint8_t)size;xSemaphoreGive(ul_lock);return size;
}
static int32_t ul_available(void){xSemaphoreTake(ul_lock,portMAX_DELAY);int32_t n=ul_fenced?0:ul_in_count;xSemaphoreGive(ul_lock);return n;}
static int32_t ul_write(uint8_t *p,int32_t n){
 int32_t done=0;xSemaphoreTake(un_writer_lock,portMAX_DELAY);
 while(done<n&&ul_live()){
  uint8_t count=n-done>LT_DATA?LT_DATA:(uint8_t)(n-done);
  xSemaphoreTake(ul_wire_lock,portMAX_DELAY);
  xSemaphoreTake(ul_lock,portMAX_DELAY);uint16_t seq=++ul_out_seq;ul_out_wait=true;xSemaphoreGive(ul_lock);
  if(!ul_frame(LT_OUTPUT,seq,p+done,count)){ul_ending=true;xSemaphoreGive(ul_wire_lock);break;}
  uint32_t at=ul_now();bool delivered=false;
  while(ul_live()&&(uint32_t)(ul_now()-at)<3000){
   xSemaphoreTake(ul_lock,portMAX_DELAY);delivered=!ul_out_wait&&ul_echo_out==seq;xSemaphoreGive(ul_lock);
   if(delivered)break;
   vTaskDelay(1);
  }
  xSemaphoreGive(ul_wire_lock);
  if(!delivered){ul_ending=true;break;}done+=count;
 }
 xSemaphoreGive(un_writer_lock);return done?done:-1;
}
static void ul_packet(void){
 uint8_t *p=ul_decoder.data,n=p[3],type=p[0];uint16_t seq=(uint16_t)p[1]|(uint16_t)p[2]<<8;
 xSemaphoreTake(ul_lock,portMAX_DELAY);
 if(type==LT_OUTPUT&&ul_out_wait&&seq==ul_out_seq&&ul_tail-ul_head+n<=UL_RING){
  for(uint8_t i=0;i<n;i++)ul_ring[ul_tail++&(UL_RING-1)]=p[4+i];
  ul_echo_out=seq;ul_out_wait=false;
 }else if(type==LT_APPROVE&&n==4&&ul_peer&&!memcmp(p+4,&ul_peer,4))ul_approved=true;
 else if(type==LT_END&&n==0)ul_ending=true;
 xSemaphoreGive(ul_lock);
}
/* Input returns as literal AVR TX bytes, not a framed parser shortcut.
 * One UART transaction owns the wire until its reply completes, so output
 * envelopes cannot interleave with these raw bytes. Verify the entire chunk
 * before admitting any part of it to the AT parser. */
static bool ul_raw_byte(uint8_t b){
 xSemaphoreTake(ul_lock,portMAX_DELAY);bool raw=ul_raw_wait;
 if(raw){
  ul_decoder.data[ul_raw_count++]=b;
  if(ul_raw_count==ul_last_n){
   if(!memcmp(ul_decoder.data,ul_last_input,ul_last_n)&&ul_in_count+ul_last_n<=128){
    for(uint8_t i=0;i<ul_last_n;i++)ul_input[(ul_in_head+ul_in_count+i)&127]=ul_last_input[i];
    ul_in_count+=ul_last_n;ul_in_seq++;ul_in_wait=false;
   }else ul_ending=true;
   ul_raw_wait=false;ul_decoder.used=ul_decoder.escape=ul_decoder.bad=0;
  }
 }
 xSemaphoreGive(ul_lock);return raw;
}
static bool ul_tick(void){
 if(ul_fenced){
  uint8_t discard[32];unsigned budget=256;
  while(budget&&at_port_get_data_length()>0){
   int n=at_port_read_data(discard,sizeof discard);
   if(n<=0)break;
   budget-=(unsigned)n>budget?budget:(unsigned)n;
  }
  return true;
 }
 if(!ul_enabled)return false;
 if(!ul_live()){
  (void)ul_frame(LT_END,0,NULL,0);
  /* Never release a stale framed UART tail into the normal AT parser.
   * The AVR resets the ESP on End; until then UART admission stays fenced. */
  xSemaphoreTake(ul_lock,portMAX_DELAY);ul_fenced=true;ul_in_count=0;ul_active=false;ul_enabled=false;xSemaphoreGive(ul_lock);
  xSemaphoreTake(ul_lock,portMAX_DELAY);
  if(ul_listener>=0)shutdown(ul_listener,SHUT_RDWR);
  xSemaphoreGive(ul_lock);
  return true;
 }
 if(!ul_active){if((uint32_t)(ul_now()-ul_start)>=250)ul_active=true;else return true;}
 uint8_t b;unsigned budget=256;
 while(budget--&&at_port_get_data_length()>0&&at_port_read_data(&b,1)==1)if(!ul_raw_byte(b)&&lt_feed(&ul_decoder,b))ul_packet();
 int32_t available=ul_available();if(available)esp_at_port_recv_data_notify(available,0);
 return true;
}
static bool ul_send(int fd,const void *p,unsigned n){
 const uint8_t *bytes=p;while(n){int part=send(fd,bytes,n,0);if(part<=0)return false;bytes+=part;n-=(unsigned)part;}return true;
}
static void ul_reply(int fd,unsigned status,const void *body,unsigned n,uint32_t next,uint16_t seq){
 char h[224];int count=snprintf(h,sizeof h,"HTTP/1.1 %u UzeNet\r\nContent-Type: application/octet-stream\r\nContent-Length: %u\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Next: %lu\r\nX-Seq: %u\r\nConnection: close\r\n\r\n",status,n,(unsigned long)next,seq);
 if(count>0&&(unsigned)count<sizeof h&&ul_send(fd,h,count))ul_send(fd,body,n);
}
static void ul_error(int fd,unsigned status,const char *text){ul_reply(fd,status,text,strlen(text),0,0);}
/* Exactly one bounded request per connection. No chunked bodies, CORS, upgrades,
 * cacheable output or arbitrary filesystem paths. POST uses non-simple headers
 * so another website cannot submit commands with forms/no-CORS fetch. */
static void ul_http(int fd,uint32_t peer){
 char request[1024];unsigned used=0,headers=0,length=0;uint32_t sequence=0;bool has_length=false,has_seq=false,octets=false,host_ok=false,origin_seen=false;
 struct sockaddr_in local;socklen_t local_n=sizeof local;
 if(getsockname(fd,(struct sockaddr *)&local,&local_n))return;
 const uint8_t *ip=(const uint8_t *)&local.sin_addr.s_addr;char host[32],origin[40];
 snprintf(host,sizeof host,"%u.%u.%u.%u:%u",ip[0],ip[1],ip[2],ip[3],LT_PORT);
 snprintf(origin,sizeof origin,"http://%s",host);
 while(used<sizeof request-1){int n=recv(fd,request+used,sizeof request-1-used,0);if(n<=0)return;used+=(unsigned)n;request[used]=0;char *end=strstr(request,"\r\n\r\n");if(end){headers=(unsigned)(end+4-request);break;}}
 if(!headers){ul_error(fd,431,"Headers too long");return;}
 char method[8],path[64],version[16];if(sscanf(request,"%7s %63s %15s",method,path,version)!=3||strcmp(version,"HTTP/1.1")){ul_error(fd,400,"Bad request");return;}
 char *line=strstr(request,"\r\n")+2;
 while(line<request+headers-2){char *end=strstr(line,"\r\n");if(!end){ul_error(fd,400,"Bad headers");return;}*end=0;
  if(!strncasecmp(line,"Host:",5)){char *p=line+5;while(*p==' ')p++;if(host_ok||strcmp(p,host)){ul_error(fd,403,"Use the IP URL shown on the Uzebox");return;}host_ok=true;}
  if(!strncasecmp(line,"Origin:",7)){char *p=line+7;while(*p==' ')p++;if(origin_seen||strcmp(p,origin)){ul_error(fd,403,"Wrong origin");return;}origin_seen=true;}
  if(!strncasecmp(line,"Content-Length:",15)){char *tail;if(has_length){ul_error(fd,400,"Duplicate length");return;}unsigned long value=strtoul(line+15,&tail,10);if(*tail||value>LT_DATA){ul_error(fd,413,"Maximum 32 bytes per send");return;}length=(unsigned)value;has_length=true;}
  if(!strncasecmp(line,"X-Seq:",6)){char *tail;unsigned long value=strtoul(line+6,&tail,10);if(has_seq||*tail||value>65535){ul_error(fd,400,"Bad sequence");return;}sequence=value;has_seq=true;}
  if(!strncasecmp(line,"Content-Type:",13)){char *p=line+13;while(*p==' ')p++;octets=!strcmp(p,"application/octet-stream");}
  if(!strncasecmp(line,"Transfer-Encoding:",18)){ul_error(fd,400,"Chunked input unsupported");return;}
  line=end+2;
 }
 if(!host_ok){ul_error(fd,403,"Numeric Host required");return;}
 if(length>sizeof request-headers){ul_error(fd,431,"Request too large");return;}
 if(used>headers+length){ul_error(fd,400,"Extra request data");return;}
 while(used<headers+length){int n=recv(fd,request+used,headers+length-used,0);if(n<=0)return;used+=(unsigned)n;}
 if(!strcmp(method,"GET")&&!strcmp(path,"/")){
  char h[256];int n=snprintf(h,sizeof h,"HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Encoding: gzip\r\nContent-Length: %u\r\nCache-Control: no-store\r\nContent-Security-Policy: default-src 'self' 'unsafe-inline'; frame-ancestors 'none'\r\nConnection: close\r\n\r\n",(unsigned)(sizeof un_lan_page-1));
  if(n>0&&(unsigned)n<sizeof h&&ul_send(fd,h,n))ul_send(fd,un_lan_page,sizeof un_lan_page-1);
  return;
 }
 if(!ul_active||!ul_live()){ul_error(fd,503,"Terminal not active");return;}
 xSemaphoreTake(ul_lock,portMAX_DELAY);
 if(!ul_peer&&!strcmp(method,"GET")&&!strcmp(path,"/state"))ul_peer=peer;
 bool ours=peer==ul_peer,approved=ul_approved;uint16_t next_seq=ul_in_seq+1;
 xSemaphoreGive(ul_lock);
 if(!ours){ul_error(fd,423,"Another computer owns this session");return;}
 if(!strcmp(method,"GET")&&!strcmp(path,"/state")){
  if(!approved)ul_frame(LT_PEER,0,(const uint8_t *)&peer,4);
  ul_reply(fd,200,approved?"ready":"pending",approved?5:7,0,next_seq);return;
 }
 if(!approved){ul_error(fd,403,"Approve this computer on the Uzebox");return;}
 if(!strcmp(method,"GET")&&!strncmp(path,"/rx?ack=",8)){
  char *tail;unsigned long ack=strtoul(path+8,&tail,10);if(*tail){ul_error(fd,400,"Bad cursor");return;}
  uint8_t output[256];unsigned count=0;uint32_t next;
  xSemaphoreTake(ul_lock,portMAX_DELAY);
  if(ack<ul_head||ack>ul_tail){xSemaphoreGive(ul_lock);ul_error(fd,409,"Output cursor lost; restart session");return;}
  ul_head=ack;while(count<sizeof output&&ul_head+count<ul_tail){output[count]=ul_ring[(ul_head+count)&(UL_RING-1)];count++;}next=ul_head+count;
  xSemaphoreGive(ul_lock);ul_reply(fd,200,output,count,next,next_seq);return;
 }
 if(strcmp(method,"POST")||!has_length||!has_seq||!octets){ul_error(fd,400,"Binary POST with length and sequence required");return;}
 if(!strcmp(path,"/end")){ul_reply(fd,200,"Ended",5,0,0);ul_ending=true;return;}
 if(strcmp(path,"/tx")||!length){ul_error(fd,404,"Unknown operation");return;}
 bool replay=false,conflict=false,busy=false;
 xSemaphoreTake(ul_lock,portMAX_DELAY);
 if(sequence==ul_in_seq){replay=length==ul_last_n&&!memcmp(request+headers,ul_last_input,length);conflict=!replay;}
 else if(sequence!=(uint16_t)(ul_in_seq+1)||ul_in_wait)conflict=true;
 else if(ul_in_count+length>128)busy=true;

 xSemaphoreGive(ul_lock);
 if(busy){ul_error(fd,429,"Input queue full; not sent");return;}
 if(conflict){ul_error(fd,409,"Sequence or input queue conflict");return;}
 if(!replay){
  if(xSemaphoreTake(ul_wire_lock,0)!=pdTRUE){ul_error(fd,429,"UART busy; not sent");return;}
  xSemaphoreTake(ul_lock,portMAX_DELAY);
  memcpy(ul_last_input,request+headers,length);ul_last_n=length;ul_in_wait=ul_raw_wait=true;ul_raw_count=0;
  xSemaphoreGive(ul_lock);
  if(!ul_frame(LT_INPUT,(uint16_t)sequence,(uint8_t *)request+headers,length)){ul_error(fd,503,"UART write failed");ul_ending=true;xSemaphoreGive(ul_wire_lock);return;}
  uint32_t at=ul_now();bool done=false;
  while(ul_live()&&(uint32_t)(ul_now()-at)<3000){xSemaphoreTake(ul_lock,portMAX_DELAY);done=!ul_in_wait&&ul_in_seq==sequence;xSemaphoreGive(ul_lock);if(done)break;vTaskDelay(1);}
  xSemaphoreGive(ul_wire_lock);
  if(!done){ul_error(fd,504,"UART echo unconfirmed; do not retry");ul_ending=true;return;}
 }
 ul_reply(fd,200,"Sent",4,0,(uint16_t)sequence+1);
}
static void ul_server(void *unused){
 (void)unused;
 while(ul_live()){
  fd_set fds;FD_ZERO(&fds);FD_SET(ul_listener,&fds);struct timeval wait={1,0};
  if(select(ul_listener+1,&fds,NULL,NULL,&wait)<=0)continue;
  struct sockaddr_in peer;socklen_t bytes=sizeof peer;int fd=accept(ul_listener,(struct sockaddr *)&peer,&bytes);if(fd<0)continue;
  struct timeval timeout={2,0};setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout);setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout);
  ul_http(fd,peer.sin_addr.s_addr);close(fd);
 }
 xSemaphoreTake(ul_lock,portMAX_DELAY);int listener=ul_listener;ul_listener=-1;close(listener);xSemaphoreGive(ul_lock);
 ul_ending=true;ul_task=NULL;vTaskDelete(NULL);
}
static uint8_t un_setup_lan(uint8_t count){
 int32_t port;
 if(count!=1||esp_at_get_para_as_digit(0,&port)!=ESP_AT_PARA_PARSE_RESULT_OK||port!=LT_PORT||!un_ready||ul_fenced||ul_enabled||ul_task||un_session.active||un_boot_owned())return ESP_AT_RESULT_CODE_ERROR;
 if(!ul_lock)ul_lock=xSemaphoreCreateMutex();
 if(!ul_wire_lock)ul_wire_lock=xSemaphoreCreateMutex();
 if(!ul_lock||!ul_wire_lock)return ESP_AT_RESULT_CODE_ERROR;
 int fd=socket(AF_INET,SOCK_STREAM,0);if(fd<0)return ESP_AT_RESULT_CODE_ERROR;
 struct sockaddr_in address={0};address.sin_family=AF_INET;address.sin_port=htons(LT_PORT);address.sin_addr.s_addr=htonl(INADDR_ANY);
 int yes=1;setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes);
 if(bind(fd,(struct sockaddr *)&address,sizeof address)||listen(fd,2)){close(fd);return ESP_AT_RESULT_CODE_ERROR;}
 if(!ul_buffers)ul_buffers=calloc(1,sizeof(*ul_buffers));
 if(!ul_buffers){close(fd);return ESP_AT_RESULT_CODE_ERROR;}
 ul_listener=fd;ul_peer=ul_head=ul_tail=0;ul_approved=false;ul_in_head=ul_in_count=ul_last_n=0;ul_in_seq=ul_out_seq=ul_echo_out=0;ul_in_wait=ul_out_wait=ul_raw_wait=false;ul_raw_count=0;memset(&ul_decoder,0,sizeof ul_decoder);
 ul_start=ul_now();ul_ending=false;ul_active=false;ul_enabled=true;
 if(xTaskCreate(ul_server,"lan-term",4096,NULL,3,(TaskHandle_t *)&ul_task)!=pdPASS){close(fd);ul_listener=-1;ul_enabled=false;ul_task=NULL;return ESP_AT_RESULT_CODE_ERROR;}
 return ESP_AT_RESULT_CODE_OK;
}
#endif
