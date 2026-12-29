#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../network.c"
RigResult rig_result;
#ifdef RIG_BENCH_GAME
RigGameStats rig_game;
static uint8_t room_configured,room_connected;
#endif
volatile uint8_t uart_rx_faults;
static uint8_t bulk_mode,bulk_pending,bulk_idle_polls,bulk_ready;
static uint16_t bulk_remaining;
static uint32_t bulk_position;
static unsigned bulk_queries;
uint32_t RigCrc(uint32_t crc,const uint8_t *data,uint16_t n){
 while(n--){crc^=*data++;for(uint8_t i=0;i<8;i++)crc=crc&1?(crc>>1)^0xedb88320UL:crc>>1;}return crc;
}
uint8_t rig_reboot,rig_link_step;
char rig_ip[16],rig_id[18];
static char command[256],wire[2048],rx_data[512];
static unsigned command_len,wire_len,rx_at,rx_len,payload,closed;
static uint16_t frames;
static uint16_t last_tx;
static uint8_t reuse_on_send,finish_connect,sleep_disabled;
static uint8_t baud_reply_pending,baud_verified,verify_attempts,fail_poll;
static uint32_t host_baud=9600,esp_baud=9600,reject_baud,quiet_baud;
static uint8_t mux=1,stale_links=1,server=1;
static void queue(const char *text){if(rx_at==rx_len)rx_at=rx_len=0;assert(rx_len+strlen(text)<sizeof(rx_data));strcpy(rx_data+rx_len,text);rx_len+=strlen(text);}
uint16_t RigFrames(void){return frames;}
void WaitVsync(int n){frames+=(uint16_t)n;}
void RigProgress(const char *p,uint16_t a,uint16_t b){(void)p;(void)a;(void)b;}
void RigProgress_P(const char *p,uint16_t a,uint16_t b){RigProgress(p,a,b);}
void RigDisconnect(void){}
void RigRequestBegin(void){}
uint8_t RigFeed(const uint8_t *p,uint8_t n){(void)p;(void)n;return 0;}
uint8_t SpiRamInit(void){return 1;}
void SpiRamWriteFrom(uint8_t bank,uint16_t at,void *data,uint16_t n){(void)bank;(void)at;(void)data;(void)n;}
void SpiRamReadInto(uint8_t bank,uint16_t at,void *data,uint16_t n){(void)bank;(void)at;memset(data,0,n);}
void EspUartReopen(uint32_t baud){
 assert(baud==9600||baud==19200||baud==38400||baud==57600||baud==115200||baud==223722||baud==230400);
 assert(!baud_reply_pending);host_baud=baud;
}
void EspUartFlushRx(void){rx_at=rx_len=0;}
uint8_t EspUartDrain(uint16_t n){(void)n;return 1;}
int16_t EspUartGet(void){
 if(rx_at<rx_len){int16_t c=(uint8_t)rx_data[rx_at++];if(rx_at==rx_len)baud_reply_pending=0;return c;}
 if(bulk_pending){
  if(bulk_remaining){
   uint8_t byte=(uint8_t)(bulk_position^(bulk_position>>8)^(bulk_position>>16)^0xa5);
   if(bulk_mode==2&&bulk_position==5000)byte^=1;
   if(bulk_mode==3&&bulk_position>=5000){frames++;return -1;}
   if(bulk_mode==6&&bulk_position==5000)uart_rx_faults=0x80;
   bulk_remaining--;bulk_position++;if(!(bulk_position%256))frames++;
   return byte;
  }
  bulk_pending=0;queue("\r\nOK\r\n");return EspUartGet();
 }
 frames++;return -1;
}
/* UzeNet binary mode: frames in, frames out, with AT events in between. */
static uint8_t binary_on,binary_mode,binary_frame[32],binary_used,binary_bad_crc;
static void queue_bytes(const uint8_t *p,unsigned n){assert(rx_len+n<sizeof rx_data);memcpy(rx_data+rx_len,p,n);rx_len+=n;}
static uint8_t slow_crc(const uint8_t *p,unsigned n){uint8_t c=0;while(n--)for(uint8_t i=0,b=*p++;i<8;i++,b>>=1)c=(uint8_t)((c>>1)^(((c^b)&1)?0x8c:0));return c;}
static void frame_reply(uint8_t opcode,const uint8_t *p,uint8_t n){
 uint8_t f[40]={0xa5,opcode,1,0,n,0};memcpy(f+6,p,n);f[6+n]=slow_crc(f,6u+n)^binary_bad_crc;binary_bad_crc=0;queue_bytes(f,7u+n);
}
static uint8_t binary_byte(uint8_t c){
 if(!binary_on||payload||host_baud!=esp_baud||(!binary_used&&c!=0xa5))return 0;
 assert(binary_used<sizeof binary_frame);binary_frame[binary_used++]=c;
 if(binary_used<7||binary_used<7u+binary_frame[4])return 1;
 uint8_t *f=binary_frame,n=f[4];binary_used=0;assert(!f[3]&&!f[5]&&c==slow_crc(f,6u+n));
 if(f[1]==1){assert(!binary_mode&&n==8);binary_mode=1;uint8_t pong[20]={0xa5,0xa5};frame_reply(0x81,pong,20);}
 else if(f[1]==0xff){assert(!n);if(binary_mode){binary_mode=0;frame_reply(0x82,f,0);}}
 else{
  assert(binary_mode);
  if(f[1]==0x59){uint8_t r[28]={f[6],11,1};for(uint8_t i=4;i<28;i++)r[i]=(uint8_t)(0xa5+i);queue("0,CON");frame_reply(0xd9,r,28);queue("NECT\r\n");}
  else if(f[1]==0x5a){uint8_t r[2]={f[6],0};frame_reply(0xda,r,2);}
  else frame_reply(0xfe,f,4);
 }
 return 1;
}
static void out(uint8_t c){
 if(binary_byte(c))return;
 if(payload){assert(wire_len<sizeof(wire));wire[wire_len++]=(char)c;if(!--payload){if(reuse_on_send==2){queue("0,CLOSED\r\n0,CONNECT\r\n");reuse_on_send=0;}else if(reuse_on_send)reuse_on_send++;queue("\r\nSEND OK\r\n");}return;}
 if(c=='\r')return;
 if(c!='\n'){assert(command_len<sizeof(command)-1);command[command_len++]=(char)c;return;}
 command[command_len]=0;command_len=0;
 if(host_baud!=esp_baud)return;
#ifdef RIG_BENCH_GAME
 if(!strncmp(command,"AT+CIPSSLCCONF=",14)){
  room_configured=!strcmp(command,"AT+CIPSSLCCONF=1,0,0");queue(room_configured?"OK\r\n":"ERROR\r\n");return;
 }
 if(!strcmp(command,"AT+CIPSTART=\"SSL\",\"192.168.0.10\",33334")){
  assert(room_configured&&!mux&&!server);room_connected=1;queue("CONNECT\r\nOK\r\n");return;
 }
 if(!strcmp(command,"AT+CIPSEND")){assert(room_connected);queue("OK\r\n>");return;}
#endif
 if(!strcmp(command,"AT+SLEEP=0"))sleep_disabled=1;
 if(finish_connect&&!strcmp(command,"AT")){finish_connect=0;queue("NECT\r\nOK\r\n");return;}
 if(!strncmp(command,"AT+UART_CUR=",12)){
  uint32_t target=(uint32_t)strtoul(command+12,0,10);
  if(target==reject_baud){queue("ERROR\r\n");return;}
  queue("\r\nOK\r\n");baud_reply_pending=1;baud_verified=1;verify_attempts=0;esp_baud=target;return;
 }
 if(bulk_mode&&!strcmp(command,"AT+CIPRECVLEN?")){
  bulk_queries++;
  if(bulk_mode==8){bulk_ready=1;queue("+CIPRECVLEN:64,,,,\r\nOK\r\n");return;}
  bulk_ready=bulk_mode!=5&&!(bulk_mode==7&&bulk_idle_polls++<3);
  queue(bulk_ready?"+CIPRECVLEN:4096,,,,\r\nOK\r\n":"+CIPRECVLEN:,,,,\r\nOK\r\n");return;
 }
 unsigned requested=0;
 if(bulk_mode&&sscanf(command,"AT+CIPRECVDATA=0,%u",&requested)==1){
  assert(bulk_ready&&requested==RIG_BULK_LIMIT);
  if(bulk_mode==4){queue("+CIPRECVDATA:4097,");return;}
  if(bulk_mode==5){queue("+CIPRECVDATA:0,\r\nOK\r\n");return;}
  bulk_remaining=262144UL-bulk_position<requested?(uint16_t)(262144UL-bulk_position):(uint16_t)requested;
  bulk_pending=1;char header[40];snprintf(header,sizeof header,"+CIPRECVDATA:%u,",bulk_remaining);queue(header);return;
 }
 if(!strcmp(command,"AT")&&host_baud==quiet_baud)return;
 if(!strcmp(command,"AT+CIPSERVER=0")){server=0;queue("OK\r\n");return;}
 if(!strcmp(command,"AT+CIPCLOSE=5")){assert(!server);if(mux)stale_links=0;queue(mux?"OK\r\n":"ERROR\r\n");return;}
 if(!strcmp(command,"AT+CIPCLOSE")){if(!mux)stale_links=0;queue(mux?"ERROR\r\n":"OK\r\n");return;}
 if(!strcmp(command,"AT+CIPMODE=0")){
  if(mux||stale_links||server){queue("ERROR\r\n");return;}queue("OK\r\n");return;
 }
 if(!strcmp(command,"AT+CIPMUX=1")||!strcmp(command,"AT+CIPMUX=0")){
  if(stale_links||server){queue("ERROR\r\n");return;}mux=command[10]=='1';queue("OK\r\n");return;
 }
 if(!strcmp(command,"AT+CIPSERVER=1,8080"))server=1;
 if(!strncmp(command,"AT+CIPSTART=4,",14))stale_links=1;
 if(fail_poll&&!strcmp(command,"AT+CIPRECVLEN?"))queue("ERROR\r\n");
 else if(!strcmp(command,"+++AT"))queue("\r\nERROR\r\n");

 else if(baud_verified&&!strcmp(command,"AT")&&++verify_attempts<3){}
 else if(!strcmp(command,"AT+CIFSR"))queue("+CIFSR:STAIP,\"192.168.1.20\"\r\n+CIFSR:STAMAC,\"02:11:22:33:44:55\"\r\nOK\r\n");
 else if(sscanf(command,"AT+CIPSEND=0,%u",&payload)==1){assert(payload);queue("\r\nOK\r\n>");}
 else{if(!strcmp(command,"AT+CIPCLOSE=0"))closed++;queue("\r\nOK\r\n");}
}
void EspUartWrite(const char *s){if(!strcmp(s,"+++"))assert((uint16_t)(frames-last_tx)>=65);while(*s)out((uint8_t)*s++);last_tx=frames;}
void EspUartWrite_P(PGM_P s){EspUartWrite(s);}
void EspUartPut(uint8_t c){out(c);last_tx=frames;}
int main(void){
 assert(RigConnect());assert(verify_attempts==3&&sleep_disabled);assert(!strcmp(rig_ip,"192.168.1.20"));assert(!strcmp(rig_id,"02:11:22:33:44:55"));
 client=0;RigReply(200,"{\"ok\":1}");wire[wire_len]=0;
 assert(!strncmp(wire,"HTTP/1.1 200 Response\r\n",23));
 assert(strstr(wire,"Content-Length: 8\r\n"));assert(strstr(wire,"\r\n\r\n{\"ok\":1}"));
 assert(!strstr(wire,"AT+CIPCLOSE")&&!payload&&closed==1&&client==-1);
 uint8_t raw[512];for(unsigned i=0;i<sizeof raw;i++)raw[i]=(uint8_t)i;
 wire_len=0;client=0;RigReplyBytes(200,raw,sizeof raw);
 assert(wire_len>512&&!memcmp(wire+wire_len-512,raw,512));
 assert(!memcmp(wire,"HTTP/1.1 200 Response\r\n",23));
 wire_len=0;client=0;reuse_on_send=1;unsigned before_reuse=closed;
 RigReply(200,"{}");assert(closed==before_reuse&&client==-1&&link_generation[0]>0);
 uint8_t old_generation=link_generation[0];queue("0,CON");finish_connect=1;
 assert(at_P(PSTR("AT"),60));assert(link_generation[0]==(uint8_t)(old_generation+1)&&!response_used);
 assert(RigUartBaud(223722)&&verify_attempts==3);
 assert(RigUartBaud(230400)&&verify_attempts==3);
 assert(RigUartBaud(115200)&&verify_attempts==3);
 reject_baud=223722;assert(!RigUartBaud(223722));assert(verified_baud==115200&&host_baud==esp_baud);reject_baud=0;
 /* Warm restart retains discovery UDP and TCP listener; both must be closed. */
 assert(RigConnect()&&rig_control_baud==115200);
 mux=0;stale_links=1;server=0;assert(RigConnect()&&mux==1);
 esp_baud=9600;baud_verified=0;reject_baud=115200;assert(RigConnect()&&rig_control_baud==57600);
 reject_baud=0;quiet_baud=115200;assert(RigConnect()&&rig_control_baud==57600);
 /* Both faster control rates unusable: retain a verified 9600 link. */
 esp_baud=9600;baud_verified=0;reject_baud=57600;assert(RigConnect()&&rig_control_baud==9600);
 reject_baud=quiet_baud=0;
 uint16_t before_failures=rig_net_poll_failures;fail_poll=1;assert(RigOnline());RigNetwork();assert(RigOnline());RigNetwork();assert(RigOnline());RigNetwork();assert(!RigOnline()&&!rig_ip[0]);assert(rig_net_poll_failures==before_failures+3);
 fail_poll=0;assert(RigConnect());strcpy(response,"WIFI DISCONNECT");line_received();assert(!RigOnline()&&!rig_ip[0]);
 /* Stock firmware: the open frame fails and AT still works afterwards. */
 assert(RigConnect());assert(!RigBinaryOpen());verify_attempts=3;assert(at_P(PSTR("AT"),60));
 /* UzeNet firmware: page read keeps a CONNECT split around the frame. */
 binary_on=1;assert(RigBinaryOpen()&&binary_mode);
 uint8_t page=3,r28[28],generation=link_generation[0];
 assert(RigBinary(0x59,&page,1,r28,28)&&r28[0]==3&&r28[2]==1&&r28[4]==0xa9&&r28[27]==0xc0);
 binary_bad_crc=1;assert(!RigBinary(0x59,&page,1,r28,28));
 assert(RigBinary(0x59,&page,1,r28,28));
 uint8_t set[12]={15,0,23,0,0,0,10,0,9,0,20,0};assert(RigBinary(0x5a,set,12,r28,2)&&r28[0]==15&&!r28[1]);
 assert(!RigBinary(0x33,set,4,r28,2));
 RigBinaryClose();assert(!binary_mode);assert(at_P(PSTR("AT"),60));
 assert(link_generation[0]==(uint8_t)(generation+3)&&!response_used);binary_on=0;
 puts("PASS: binary commands, CRC, error replies, stock-firmware fallback and split AT events");
 wire_len=0;client=0;rig_result.running=1;rig_result.job=RIG_TEST_BULK;
 unsigned old_closed=closed;RigReply(202,"queued");assert(client==-1&&bulk_link==0&&closed==old_closed);
 rig_result.running=0;
#ifdef RIG_BENCH_READ_WINDOW
 for(unsigned window=128;window<=192;window+=32){rig_bulk_window=(uint8_t)window;
#endif
 RigStopServer();bulk_link=0;bulk_mode=1;bulk_position=0;memset(&rig_result,0,sizeof rig_result);
 bulk_queries=0;
 assert(RigBulkUart());assert(rig_result.bytes==262144UL&&rig_result.samples==(262144UL+RIG_BULK_LIMIT-1)/RIG_BULK_LIMIT&&rig_result.crc==0x0f4ef0f6UL&&!rig_result.errors&&!rig_result.uart_errors);
#ifdef RIG_BENCH_CACHED_READS
 unsigned span=((4096+RIG_BULK_LIMIT-1)/RIG_BULK_LIMIT)*RIG_BULK_LIMIT;
 assert(bulk_queries==(262144UL+span-1)/span);
#else
 assert(bulk_queries==(262144UL+RIG_BULK_LIMIT-1)/RIG_BULK_LIMIT);
#endif
 for(uint8_t m=2;m<=6;m++){
  bulk_link=0;bulk_mode=m;bulk_position=0;bulk_pending=0;uart_rx_faults=0;memset(&rig_result,0,sizeof rig_result);
  assert(!RigBulkUart());assert(rig_result.bytes<262144UL);
  if(m==2){assert((rig_result.max_ticks>>24)==6&&rig_result.min_ticks==5000);}
  if(m==3)assert((rig_result.max_ticks>>24)==5);
  if(m==5)assert((rig_result.max_ticks>>24)==9);
  if(m==6)assert((rig_result.max_ticks>>24)==8);
 }
 bulk_mode=7;bulk_idle_polls=0;bulk_link=0;bulk_position=0;bulk_pending=0;uart_rx_faults=0;memset(&rig_result,0,sizeof rig_result);
 assert(RigBulkUart()&&rig_result.bytes==262144UL&&rig_result.crc==0x0f4ef0f6UL&&bulk_idle_polls>=3);
#ifdef RIG_BENCH_CACHED_READS
 bulk_mode=8;bulk_link=0;bulk_position=0;bulk_pending=0;uart_rx_faults=0;memset(&rig_result,0,sizeof rig_result);
 bulk_queries=0;assert(RigBulkUart()&&rig_result.bytes==262144UL&&rig_result.crc==0x0f4ef0f6UL);
 assert(bulk_queries==(262144UL+RIG_BULK_LIMIT-1)/RIG_BULK_LIMIT);
 puts("PASS: cached counts reduce polls; arrivals after a short snapshot saturate without underflow");
#endif
#ifdef RIG_BENCH_READ_WINDOW
 }
#endif
#ifdef RIG_BENCH_GAME
 bulk_mode=0;bulk_pending=0;uart_rx_faults=0;RigStopServer();
 assert(RigRoomOpen()&&room_configured&&room_connected&&rig_game.stage==6);
 assert(RigRoomClose()&&mux==1&&!stale_links);
 puts("PASS: transient Room setup includes all SDK SSL arguments, enters transparent mode, restores command/mux mode");
#endif
 puts("PASS: temporary TCP receive-window gaps wait for data without issuing empty passive reads");
 puts("PASS: 256KiB bulk verification rejects corruption, timeout, oversized lengths, empty source and RX overflow");
 puts("PASS: stale socket cleanup, warm reconnect, verified baud fallback, explicit-rate failure and exact HTTP transmission");
}
