#include "hardware.h"
#include "platform_uart.h"
#include <uzebox.h>
#include <spiram.h>
#include <avr/pgmspace.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char response[80];
static int8_t client=-1;
static uint8_t available[5],online,discovering;
static uint8_t wifi_saved,network_failures,reply_error,response_used;
static uint32_t verified_baud;
uint32_t rig_control_baud;
static uint8_t bulk_link=255;
#ifdef RIG_BENCH_READ_WINDOW
uint8_t rig_bulk_window=128;
#endif
#ifdef RIG_BENCH_CACHED_READS
static uint16_t bulk_available;
#endif
static uint8_t link_generation[5],closed_links,request_generation;
uint16_t rig_net_poll_failures,rig_net_read_failures;
uint8_t rig_net_uart_faults;
extern volatile uint8_t uart_rx_faults;
uint8_t RigOnline(void){return online;}
static void lost_network(void){online=discovering=0;client=-1;rig_ip[0]=0;RigDisconnect();}
static uint8_t ipv4(const char *p){
 uint8_t any=0;
 for(uint8_t part=0;part<4;part++){
  uint16_t n=0;uint8_t digits=0;
  while(*p>='0'&&*p<='9'){if(++digits>3)return 0;n=n*10+(*p++-'0');}
  if(!digits||n>255)return 0;
  any|=(uint8_t)n;
  if(part<3&&*p++!='.')return 0;
 }
 return any&&!*p;
}
uint8_t RigSetWifi(const uint8_t *data,uint8_t length){
 if(length<3||data[0]<1||data[0]>32||data[1]>64||length!=2+data[0]+data[1])return 0;
 if(data[1]&&data[1]<8)return 0;
 for(uint8_t i=2;i<length;i++)if(data[i]<32||data[i]>126)return 0;
 if(!SpiRamInit())return 0;
 SpiRamWriteFrom(1,0xc000,(void*)data,length);wifi_saved=1;return 1;
}
static void line_received(void){
 if(response[0]>='0'&&response[0]<='4'&&response[1]==','){
  uint8_t id=response[0]-'0',bit=(uint8_t)(1u<<id);
  if(!strcmp_P(response+2,PSTR("CONNECT"))){link_generation[id]++;closed_links&=(uint8_t)~bit;}
  else if(!strcmp_P(response+2,PSTR("CLOSED")))closed_links|=bit;
 }
 if(!strcmp_P(response,PSTR("WIFI DISCONNECT")))lost_network();
 if(!strncmp_P(response,PSTR("+CIFSR:STAIP,\""),14)){
  char *p=response+14,*end=strchr(p,'"');
  if(end&&end-p>0&&end-p<16){*end=0;if(ipv4(p))strcpy(rig_ip,p);else rig_ip[0]=0;}
 }
 if(!strncmp_P(response,PSTR("+CIFSR:STAMAC,\""),15)&&strlen(response+15)==18){
  char *p=response+15;uint8_t valid=p[17]=='"';
  for(uint8_t i=0;i<17;i++)if((i+1)%3==0? p[i]!=':': !((p[i]>='0'&&p[i]<='9')||(p[i]>='a'&&p[i]<='f')||(p[i]>='A'&&p[i]<='F')))valid=0;
  if(valid){memcpy(rig_id,p,17);rig_id[17]=0;}
 }
 if(!strncmp_P(response,PSTR("+CIPRECVLEN:"),12)){
  char *p=response+12;
  for(uint8_t i=0;i<5;i++){
   uint32_t n=0;uint8_t digits=0;
   while(*p>='0'&&*p<='9'){if(++digits>5)return;n=n*10+(*p++-'0');}
   available[i]=digits&&n!=0;
#ifdef RIG_BENCH_CACHED_READS
   if(i==bulk_link)bulk_available=n>65535UL?65535:(uint16_t)n;
#endif
   if(*p!=',')break;
   p++;
  }
 }
}
/* One persistent text parser also handles unsolicited socket events between
 * commands. Never discard a partial CONNECT/CLOSED notification as RX junk. */
static uint8_t line_byte(uint8_t c){
 if(c=='\r')return 0;
 if(c=='\n'){
  response[response_used]=0;response_used=0;line_received();
  if(!strcmp_P(response,PSTR("OK"))||!strcmp_P(response,PSTR("SEND OK")))return 1;
  if(strstr_P(response,PSTR("ERROR"))||strstr_P(response,PSTR("FAIL"))){reply_error=1;return 2;}
 }else if(response_used<sizeof(response)-1)response[response_used++]=c;
 return 0;
}
static void drain_events(void){
 for(uint16_t n=0;n<4096;n++){int16_t c=EspUartGet();if(c<0)break;(void)line_byte((uint8_t)c);}
}
static uint8_t reply(uint16_t frames,uint8_t prompt){
 uint16_t start=RigFrames();
 while((uint16_t)(RigFrames()-start)<frames){
  int16_t c=EspUartGet();if(c<0)continue;
  if(prompt&&c=='>'){response_used=0;return 1;}
  uint8_t result=line_byte((uint8_t)c);
  if(result==2)return 0;
  if(result==1&&!prompt)return 1;
 }
 return 0;
}
uint8_t RigAt(const char *cmd,uint16_t timeout){
 drain_events();reply_error=0;EspUartWrite(cmd);EspUartWrite_P(PSTR("\r\n"));return reply(timeout,0);
}
static uint8_t at_P(PGM_P command,uint16_t timeout){
 drain_events();EspUartWrite_P(command);EspUartWrite_P(PSTR("\r\n"));return reply(timeout,0);
}
uint8_t RigAtFlash(const char *command,uint16_t timeout){return at_P(command,timeout);}
/* Binary command frames: A5, opcode, sequence, flags, 16-bit length, payload,
 * CRC-8 (reflected 0x8C). A reply's opcode is the request's with bit 7 set. */
static uint8_t crc8(uint8_t crc,uint8_t b){
 crc^=b;for(uint8_t i=0;i<8;i++)crc=crc&1?(crc>>1)^0x8c:crc>>1;return crc;
}
static void binary_send(uint8_t opcode,const uint8_t *data,uint8_t n){
 const uint8_t head[6]={0xa5,opcode,1,0,n,0};uint8_t crc=0;
 for(uint8_t i=0;i<6;i++){EspUartPut(head[i]);crc=crc8(crc,head[i]);}
 while(n--){EspUartPut(*data);crc=crc8(crc,*data++);}
 EspUartPut(crc);
}
/* AT events may still arrive between frames; keep feeding them to the parser. */
static uint8_t binary_reply(uint8_t opcode,uint8_t *out,uint8_t size,uint16_t frames){
 uint8_t head[6],at=0,crc=0;uint16_t start=RigFrames();
 while((uint16_t)(RigFrames()-start)<frames){
  int16_t c=EspUartGet();if(c<0)continue;
  uint8_t b=(uint8_t)c;
  if(!at&&b!=0xa5){(void)line_byte(b);continue;}
  if(at<6){
   head[at++]=b;crc=crc8(crc,b);
   if(at==6&&(head[5]||head[4]>128||(head[3]&4)))at=crc=0;
   continue;
  }
  if(at<6+head[4]){if(at-6<size)out[at-6]=b;at++;crc=crc8(crc,b);continue;}
  if(b==crc){
   if(head[1]==opcode)return head[4]>=size;
   if(head[1]==0xfe)return 0;
  }
  at=crc=0;
 }
 return 0;
}
void RigBinaryClose(void){
 binary_send(0xff,0,0);(void)binary_reply(0x82,0,0,15);
}
uint8_t RigBinaryOpen(void){
 /* Default speed, 1 KiB working memory, borrowing network memory if idle. */
 static const uint8_t setup[8]={0,0,0,0,0,4,5,0};
 drain_events();binary_send(1,setup,8);
 if(binary_reply(0x81,0,0,30))return 1;
 /* Stock firmware took the frame as text, or the reply was lost: leave AT usable. */
 RigBinaryClose();EspUartWrite_P(PSTR("\r\n"));(void)reply(15,0);return 0;
}
uint8_t RigBinary(uint8_t opcode,const uint8_t *data,uint8_t n,uint8_t *out,uint8_t size){
 binary_send(opcode,data,n);return binary_reply(opcode|0x80,out,size,30);
}
static void quoted(char **out,const uint8_t *s,uint8_t length){
 *(*out)++='"';
 while(length--){uint8_t c=*s++;if(c=='"'||c=='\\'||c==',')*(*out)++='\\';*(*out)++=(char)c;}
 *(*out)++='"';
}
static uint8_t __attribute__((noinline)) apply_wifi(void){
 if(!wifi_saved)return 1;
 uint8_t saved[98];char command[220],*p=command;
 SpiRamReadInto(1,0xc000,saved,98);
 if(saved[0]<1||saved[0]>32||saved[1]>64)return 0;
 if(!at_P(PSTR("AT+CWMODE=1"),60))return 0;
 strcpy_P(command,PSTR("AT+CWJAP="));p+=9;
 quoted(&p,saved+2,saved[0]);*p++=',';quoted(&p,saved+2+saved[0],saved[1]);*p=0;
 uint8_t ok=RigAt(command,1800);
 memset(saved,0,sizeof(saved));memset(command,0,sizeof(command));return ok;
}
static void close_client(uint8_t id){char cmd[24];sprintf_P(cmd,PSTR("AT+CIPCLOSE=%u"),id);RigAt(cmd,12);}
void RigDiscovery(uint8_t enable){
 if(!enable){if(discovering)close_client(4);discovering=0;return;}
 if(online&&!discovering)discovering=at_P(PSTR("AT+CIPSTART=4,\"UDP\",\"255.255.255.255\",33333,33333,2"),60);
}
void RigStopServer(void){
 RigDiscovery(0);online=0;at_P(PSTR("AT+CIPSERVER=0"),30);client=-1;RigDisconnect();
}
uint8_t RigResumeServer(void){
 online=rig_ip[0]&&at_P(PSTR("AT+CIPSERVER=1,8080"),60);
 return online;
}
#ifdef RIG_BENCH_GAME
#ifndef RIG_BENCH_ROOM_HOST
#define RIG_BENCH_ROOM_HOST "192.168.0.10"
#endif
uint8_t RigRoomOpen(void){
 memset(&rig_game,0,sizeof rig_game);rig_game.stage=1;
 if(!at_P(PSTR("AT+SYSSTORE=0"),60))return 0;
 (void)at_P(PSTR("AT+CIPCLOSE=5"),60);
 if(!at_P(PSTR("AT+CIPMUX=0"),60))return 0;
 rig_game.stage=2;
 if(!at_P(PSTR("AT+CIPRECVMODE=0"),60)||!at_P(PSTR("AT+CIPMODE=1"),60))return 0;
 /* Transient lab TLS uses the provisioned client certificate, no key read
  * or provisioning write. SYSSTORE=0 keeps this out of NVS. */
 rig_game.stage=3;
 /* Pinned SDK parses all three fields even when CA verification is off. */
 if(!at_P(PSTR("AT+CIPSSLCCONF=1,0,0"),60))return 0;
 rig_game.stage=4;
 if(!at_P(PSTR("AT+CIPSTART=\"SSL\",\"" RIG_BENCH_ROOM_HOST "\",33334"),1800))return 0;
 rig_game.stage=5;drain_events();reply_error=0;
 EspUartWrite_P(PSTR("AT+CIPSEND\r\n"));
 if(!reply(120,1))return 0;
 rig_game.stage=6;return 1;
}
uint8_t RigRoomClose(void){
 /* Normal command-mode recovery; no saved autoconnect or SSL changes. */
 WaitVsync(65);EspUartWrite_P(PSTR("+++"));EspUartDrain(30);WaitVsync(65);
 if(!at_P(PSTR("AT"),60)&&!at_P(PSTR("AT"),60))return 0;
 (void)at_P(PSTR("AT+CIPCLOSE"),60);
 return at_P(PSTR("AT+CIPMODE=0"),60)&&at_P(PSTR("AT+CIPMUX=1"),60)&&at_P(PSTR("AT+CIPRECVMODE=1"),60);
}
#endif
static uint8_t probe_baud(uint32_t baud){
 EspUartReopen(baud);response_used=0;WaitVsync(2);
 return at_P(PSTR("AT"),45)||at_P(PSTR("AT"),45);
}
uint8_t RigUartBaud(uint32_t baud){
 uint32_t previous_baud=verified_baud;
 char command[48];
 snprintf_P(command,sizeof command,PSTR("AT+UART_CUR=%lu,8,1,0,0"),(unsigned long)baud);
 /* SDK ACK is sent before the UART changes speed. */
 uint8_t ack=RigAt(command,120);
 if(!ack&&reply_error)return 0; /* Explicit rejection leaves the old UART intact. */
 WaitVsync(3);EspUartReopen(baud);response_used=0;WaitVsync(2);
 for(uint8_t attempt=0;;attempt++){
  if(at_P(PSTR("AT"),60)){verified_baud=baud;return 1;}
  if(attempt==2){
   /* Recover a verified AT link without claiming that the requested rate passed. */
   verified_baud=0;
   if(previous_baud&&previous_baud!=baud&&probe_baud(previous_baud))verified_baud=previous_baud;
   else{EspUartReopen(baud);response_used=0;} /* The module may have changed despite a lost reply. */
   RigProgress_P(ack?PSTR("No target baud reply"):PSTR("No old-baud ACK"),0,1);return 0;
  }
  WaitVsync(3);
 }
}
uint8_t RigConnect(void){
 online=discovering=network_failures=0;client=-1;rig_control_baud=verified_baud=0;rig_ip[0]=rig_id[0]=0;rig_link_step=1;
 static const uint32_t bauds[] PROGMEM={9600,115200,57600,38400,19200,230400};
 for(uint8_t attempt=0;attempt<sizeof(bauds)/sizeof(bauds[0]);attempt++){
  EspUartReopen(pgm_read_dword(bauds+attempt));response_used=0;
  RigProgress_P(PSTR("Baud/100"),(uint16_t)(pgm_read_dword(bauds+attempt)/100),0);
  /* Transparent mode requires a full quiet guard before and after +++. */
  WaitVsync(65);EspUartWrite_P(PSTR("+++"));EspUartDrain(30);WaitVsync(65);
  /* In command mode +++ may become a partial line; the first AT clears it. */
  if(at_P(PSTR("AT"),60)||at_P(PSTR("AT"),60)){verified_baud=pgm_read_dword(bauds+attempt);goto found;}
 }
 return 0;
found:
 rig_link_step=2;RigProgress_P(PSTR("AT setup"),2,7);
 if(!at_P(PSTR("ATE0"),60)||!at_P(PSTR("AT+SYSSTORE=0"),60)||!at_P(PSTR("AT+SLEEP=0"),60)||(wifi_saved&&!apply_wifi()))return 0;
 /* A warm ROM restart can leave TCP clients and discovery UDP link 4 alive.
  * Stop the listener, then close both possible socket-mode contexts. */
 (void)at_P(PSTR("AT+CIPSERVER=0"),30);
 (void)at_P(PSTR("AT+CIPCLOSE=5"),30);
 (void)at_P(PSTR("AT+CIPCLOSE"),30);
 WaitVsync(2);
 RigProgress_P(PSTR("Socket mode"),3,7);
 /* This ESP-AT core rejects every CIPMODE set while CIPMUX is nonzero. */
 rig_link_step=35;if(!at_P(PSTR("AT+CIPMUX=0"),60))return 0;
 rig_link_step=31;if(!at_P(PSTR("AT+CIPMODE=0"),60))return 0;
 rig_link_step=32;if(!at_P(PSTR("AT+CIPMUX=1"),60))return 0;
 rig_link_step=33;if(!at_P(PSTR("AT+CIPDINFO=0"),60))return 0;
 rig_link_step=34;if(!at_P(PSTR("AT+CIPRECVMODE=1"),60))return 0;
 rig_link_step=4;RigProgress_P(PSTR("Old-baud ACK"),4,7);
 /* Control traffic may use a slower verified link. Explicit stress jobs never
  * turn a failed requested rate into a successful fallback test. */
 if(!RigUartBaud(115200) && !RigUartBaud(57600) && !RigUartBaud(9600))return 0;
 rig_control_baud=verified_baud;
 rig_link_step=5;RigProgress_P(PSTR("Wi-Fi IP"),5,7);
 for(uint8_t i=0;i<10&&!rig_ip[0];i++){
  RigProgress_P(PSTR("Waiting Wi-Fi"),i,10);
  (void)at_P(PSTR("AT+CIFSR"),60);if(!rig_ip[0])WaitVsync(60);
 }
 if(!rig_ip[0])return 0;
 /* Allow a new HTTP connection while the preceding response is closing. */
 (void)at_P(PSTR("AT+CIPSERVERMAXCONN=3"),30);
 (void)at_P(PSTR("AT+CIPSTO=120"),30);
 rig_link_step=6;RigProgress_P(PSTR("LAN server"),6,7);online=at_P(PSTR("AT+CIPSERVER=1,8080"),60);RigDiscovery(1);
 if(online)rig_link_step=7;
 return online;
}
/* Large passive reads exercise the real scanline RX service without echo
 * pauses, binary framing, SPI RAM, or an ESP firmware modification. */
uint8_t __attribute__((noinline)) RigBulkUart(void){
 char command[32];
 uint32_t position=0,crc=UINT32_MAX;
 uint16_t began=RigFrames(),last=began;
 uint8_t ok=0,failure=1;uint16_t bad_pair=0;uint32_t bad_tail=0;
#ifdef RIG_BENCH_CACHED_READS
 bulk_available=0;
#endif
 if(bulk_link>=4){rig_result.min_ticks=0;rig_result.max_ticks=1UL<<24;return 0;}
 WaitVsync(2);
 extern volatile uint8_t uart_rx_faults;
 rig_result.divisor=8;began=last=RigFrames();
 while(position<262144UL){
  /* A passive TCP window may be temporarily empty even while the sender
   * is active. Do not issue CIPRECVDATA until the module reports data. */
  /* No other consumer reads this socket during the bench. An advertised
   * byte count remains usable across bounded reads; query again when spent. */
#ifdef RIG_BENCH_CACHED_READS
  if(!bulk_available)
#endif
  for(;;){
   available[bulk_link]=0;failure=11;
   if(!at_P(PSTR("AT+CIPRECVLEN?"),60))goto done;
   if(available[bulk_link])break;
   if((uint16_t)(RigFrames()-last)>=300){failure=9;goto done;}
   WaitVsync(1);
  }
#ifdef RIG_BENCH_READ_WINDOW
  snprintf_P(command,sizeof command,PSTR("AT+CIPRECVDATA=%u,%u\r\n"),bulk_link,rig_bulk_window);
#else
  snprintf_P(command,sizeof command,PSTR("AT+CIPRECVDATA=%u," RIG_STRINGIFY(RIG_BULK_BLOCK_MAX) "\r\n"),bulk_link);
#endif
  drain_events();EspUartWrite(command);
  static const char prefix[] PROGMEM="+CIPRECVDATA:";
  uint16_t start=RigFrames(),count=0;uint8_t matched=0,digits=0;failure=2;
  for(;;){
   if((uint16_t)(RigFrames()-start)>=180)goto done;
   int16_t c=EspUartGet();if(c<0)continue;
   if(matched<sizeof(prefix)-1){
    (void)line_byte((uint8_t)c);
    if(c==pgm_read_byte(prefix+matched))matched++;else matched=c=='+';
    if(matched==sizeof(prefix)-1)response_used=0;
   }else if(c>='0'&&c<='9'){
    if(++digits>4){failure=3;goto done;}
    count=count*10+c-'0';
   }else if(c==','&&digits&&count<=RIG_BULK_LIMIT)break;
   else{failure=3;goto done;}
  }
  if(count>262144UL-position){failure=4;goto done;}
#ifdef RIG_BENCH_CACHED_READS
  /* The snapshot is a lower bound: more TCP bytes may arrive before the
   * read. Still enforce the fixed request limit above, and never underflow. */
  bulk_available=count && count<bulk_available?bulk_available-count:0;
#endif
  failure=5;
  for(uint16_t i=0;i<count;i++){
   int16_t c;
   do{c=EspUartGet();if((uint16_t)(RigFrames()-start)>=180)goto done;}while(c<0);
   uint8_t expected=(uint8_t)(position^(position>>8)^(position>>16)^0xa5);
   rig_result.bytes++;
   if((uint8_t)c!=expected){failure=6;bad_pair=((uint16_t)expected<<8)|(uint8_t)c;rig_result.errors++;
    for(uint8_t j=0;j<4;j++){
     uint16_t cap_start=RigFrames();int16_t next;
     do{next=EspUartGet();}while(next<0&&(uint16_t)(RigFrames()-cap_start)<2);
     bad_tail=(bad_tail<<8)|(next<0?0:(uint8_t)next);
    }
    goto done;}
   uint8_t byte=(uint8_t)c;crc=RigCrc(crc,&byte,1);position++;
  }
  failure=7;if(!reply(120,0))goto done;
  if(count){
   rig_result.samples++;
   uint16_t now=RigFrames(),elapsed=(uint16_t)(now-last);last=now;
   uint32_t dt=(uint32_t)elapsed*(28636363UL/8/60);
   if(rig_result.samples==1||dt<rig_result.min_ticks)rig_result.min_ticks=dt;
   if(dt>rig_result.max_ticks)rig_result.max_ticks=dt;
  }else{if((uint16_t)(RigFrames()-last)>=300){failure=9;goto done;}WaitVsync(1);}
  rig_result.uart_errors|=uart_rx_faults;
  if(rig_result.uart_errors){failure=8;goto done;}
 }
 ok=1;
done:
 rig_result.uart_errors|=uart_rx_faults;rig_net_uart_faults|=uart_rx_faults;
 rig_result.ticks=rig_result.sample_ticks=(uint32_t)(uint16_t)(RigFrames()-began)*(28636363UL/8/60);
 rig_result.crc=failure==6?bad_tail:~crc;
 if(!ok){rig_result.min_ticks=position;rig_result.max_ticks=((uint32_t)failure<<24)|bad_pair;}
 close_client(bulk_link);bulk_link=255;
 return ok;
}
static uint8_t send_data(const uint8_t *text,uint16_t n){
 char command[32];
 sprintf_P(command,PSTR("AT+CIPSEND=%u,%u"),(uint8_t)client,n);
 drain_events();EspUartWrite(command);EspUartWrite_P(PSTR("\r\n"));
 if(!reply(120,1))return 0;
 for(uint16_t i=0;i<n;i++)EspUartPut(text[i]);
 return EspUartDrain(180)&&reply(120,0);
}
static uint8_t send_bytes(const char *text){return send_data((const uint8_t*)text,strlen(text));}
static void reply_data(uint16_t status,const uint8_t *body,uint16_t length,uint8_t binary){
 if(client<0)return;
 uint8_t id=(uint8_t)client,generation=link_generation[(uint8_t)client];
 char header[148];
 snprintf_P(header,sizeof(header),binary?
 PSTR("HTTP/1.1 %u Response\r\nContent-Type: application/octet-stream\r\nContent-Length: %u\r\nConnection: close\r\nCache-Control: no-store\r\n\r\n"):
 PSTR("HTTP/1.1 %u Response\r\nContent-Type: application/json\r\nContent-Length: %u\r\nConnection: close\r\nCache-Control: no-store\r\n\r\n"),status,(unsigned)length);
 if(send_bytes(header))send_data(body,length);
 if(rig_result.running&&RIG_UART_BULK_JOB(rig_result.job)){
  /* Keep this accepted HTTP socket for the raw PC-to-AVR bulk payload. */
  bulk_link=link_generation[id]==generation&&!(closed_links&(1u<<id))?id:255;client=-1;return;
 }
 /* A peer can close and reconnect while SEND OK is still being parsed.
  * Never send the old response's CIPCLOSE to a newly reused link ID. */
 if(link_generation[id]==generation&&!(closed_links&(1u<<id)))close_client(id);
 client=-1;
}
void RigReplyBytes(uint16_t status,const uint8_t *body,uint16_t length){reply_data(status,body,length,1);}
void RigReply(uint16_t status,const char *body){reply_data(status,(const uint8_t*)body,strlen(body),0);}
static int16_t read_chunk(uint8_t id,uint8_t *data){
 char cmd[32];sprintf_P(cmd,PSTR("AT+CIPRECVDATA=%u,64"),id);
 drain_events();reply_error=0;EspUartWrite(cmd);EspUartWrite_P(PSTR("\r\n"));
 static const char prefix[] PROGMEM="+CIPRECVDATA:";
 uint8_t matched=0,digits=0;uint16_t count=0,start=RigFrames();
 while((uint16_t)(RigFrames()-start)<120){
  int16_t c=EspUartGet();if(c<0)continue;
  if(matched<sizeof(prefix)-1){
   (void)line_byte((uint8_t)c);
   if(c==pgm_read_byte(prefix+matched))matched++;else matched=c=='+';
   if(matched==sizeof(prefix)-1)response_used=0;
   continue;
  }
  if(c>='0'&&c<='9'){if(++digits>2)return -1;count=count*10+c-'0';}
  else if(c==','&&digits&&count<=64){
   uint8_t got=0;
   while(got<count){c=EspUartGet();if(c>=0)data[got++]=(uint8_t)c;else if((uint16_t)(RigFrames()-start)>=120)return -1;}
   return reply(60,0)?(int16_t)count:-1;
  }else return -1;
 }
 return -1;
}
static void __attribute__((noinline)) discovery_query(void){
 static uint16_t last;
 uint8_t data[64];int16_t n=read_chunk(4,data);
 if(n!=27||memcmp_P(data,PSTR("UNTESTRIG? "),11)||(uint16_t)(RigFrames()-last)<10)return;
 for(uint8_t i=11;i<27;i++)if(!((data[i]>='0'&&data[i]<='9')||(data[i]>='a'&&data[i]<='f')))return;
 data[27]=0;last=RigFrames();char answer[160];
 snprintf_P(answer,sizeof(answer),PSTR("{\"rig\":\"UNTestRig\",\"id\":\"%s\",\"nonce\":\"%s\",\"api\":1,\"build\":%lu,\"port\":8080}"),rig_id,data+11,(unsigned long)RIG_BUILD);
 int8_t saved=client;client=4;(void)send_bytes(answer);client=saved;
}
void __attribute__((noinline)) RigNetwork(void){
 if(!online)return;
 rig_net_uart_faults|=uart_rx_faults;
 memset(available,0,sizeof(available));
 if(!at_P(PSTR("AT+CIPRECVLEN?"),12)){
  rig_net_poll_failures++;if(++network_failures>=3)lost_network();
  return;
 }
 network_failures=0;
 if(!online)return;
 if(client>=0&&((closed_links&(1u<<(uint8_t)client))||link_generation[(uint8_t)client]!=request_generation)){
  client=-1;RigDisconnect();
 }
 for(uint8_t i=0;i<5;i++){
  if(!available[i])continue;
  if(i==4){if(discovering)discovery_query();continue;}
  if(client>=0&&client!=i){close_client(i);continue;}
  uint8_t new_request=client<0;
  if(client<0){client=i;request_generation=link_generation[i];RigRequestBegin();}
  for(uint8_t burst=0;burst<4;burst++){
   uint8_t data[64];int16_t n=read_chunk(i,data);
   if(n<0){rig_net_read_failures++;rig_net_uart_faults|=uart_rx_faults;if(link_generation[i]==request_generation&&!(closed_links&(1u<<i)))close_client(i);client=-1;RigDisconnect();return;}
   if(new_request){request_generation=link_generation[i];new_request=0;}
   if(n&&RigFeed(data,(uint8_t)n))return;
   if(n<64)break;
  }
 }
}
