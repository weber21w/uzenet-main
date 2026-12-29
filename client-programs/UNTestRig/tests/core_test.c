#include "rig.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static uint8_t card[RIG_TOTAL],image[RIG_ACTIVE];
uint16_t rig_net_poll_failures,rig_net_read_failures;
uint8_t rig_net_uart_faults;
uint16_t RigSpiJson(char *out,uint16_t capacity){(void)out;(void)capacity;return 0;}
#ifdef RIG_BENCH_VIDEO
uint8_t rig_video_lines=128,rig_video_hold;
static uint8_t actual_video=128;
uint8_t RigVideo(uint8_t lines){if(lines){rig_video_lines=actual_video=lines;rig_video_hold=1;}return actual_video;}
#endif
#ifdef RIG_BENCH_INLINE
uint8_t rig_pwm_min=120,rig_pwm_max=138;
#endif
#ifdef RIG_BENCH_READ_WINDOW
uint8_t rig_bulk_window=128;
#endif
#ifdef RIG_BENCH_FLOW
volatile uint8_t uart_rx_pause_level;
uint8_t rig_flow_peak;
uint16_t rig_flow_stops;
#endif
#ifdef RIG_BENCH_GAME
RigGameStats rig_game;
uint8_t rig_game_defer,rig_game_delay;
#endif
static uint16_t now,code;
static uint32_t writes,active_writes,fail_write;
static char answer[512];
uint16_t RigFrames(void){return now;}
uint8_t RigRead(uint32_t off,uint8_t *data){assert(!(off%512)&&off<=RIG_TOTAL-512);memcpy(data,card+off,512);return 1;}
uint8_t RigWrite(uint32_t off,const uint8_t *data){
 assert(!(off%512)&&off<=RIG_TOTAL-512);
 if(off<RIG_ACTIVE){assert(!memcmp(card+RIG_JOURNAL,"UNRIG001",8));active_writes++;}
 if(++writes==fail_write){memcpy(card+off,data,256);return 0;}
 memcpy(card+off,data,512);return 1;
}
void RigReply(uint16_t status,const char *body){code=status;assert(strlen(body)<sizeof(answer));strcpy(answer,body);}
static uint8_t binary_answer[512];
void RigReplyBytes(uint16_t status,const uint8_t *body,uint16_t n){assert(n==512);code=status;memcpy(binary_answer,body,n);}
void RigProgress(const char *text,uint16_t current,uint16_t total){(void)text;(void)current;(void)total;}
void RigProgress_P(const char *text,uint16_t current,uint16_t total){RigProgress(text,current,total);}
uint8_t RigSetWifi(const uint8_t *p,uint8_t n){return n==5&&p[0]==3&&p[1]==0&&!memcmp(p+2,"LAN",3);}
uint8_t RigAt(const char *s,uint16_t timeout){(void)s;(void)timeout;return 0;}
uint8_t RigReadDiagnostics(void);
static uint8_t binary_ready,binary_open;static uint16_t diag_pages_ready,diag_lost;
uint8_t RigBinaryOpen(void){assert(!binary_open);return binary_open=binary_ready;}
void RigBinaryClose(void){assert(binary_open);binary_open=0;}
uint8_t RigBinary(uint8_t opcode,const uint8_t *data,uint8_t n,uint8_t *r,uint8_t size){
 static const uint8_t page6[24]={7,0,0,0,8,0,0,0,9,0,0,0,10,0,0,0,0x40,6,0,0,1};
 assert(binary_open&&opcode==0x59&&n==1&&size==28);
 uint16_t bit=(uint16_t)(1u<<*data);if(diag_lost&bit){diag_lost&=(uint16_t)~bit;return 0;}
 memset(r,0,28);r[0]=*data;r[1]=11;r[2]=!!(diag_pages_ready&bit);if(*data==6)memcpy(r+4,page6,24);return 1;
}
static void put32(uint8_t *p,uint32_t n){for(uint8_t i=0;i<4;i++){p[i]=n;n>>=8;}}
static uint32_t crc32(const uint8_t *p,uint32_t n){uint32_t c=~0u;while(n--){c^=*p++;for(uint8_t i=0;i<8;i++)c=(c>>1)^((c&1)?0xedb88320UL:0);}return ~c;}
static void feed(const void *bytes,size_t n){
 const uint8_t *p=bytes;while(n){uint8_t count=n>37?37:(uint8_t)n;RigFeed(p,count);p+=count;n-=count;}
}
static void request(const char *s){code=0;RigRequestBegin();feed(s,strlen(s));}
static void reset(void){memset(card,255,sizeof(card));memset(card,0x55,RIG_ACTIVE);writes=active_writes=fail_write=now=code=0;RigInit();}
static void upload(void){
 char header[200];snprintf(header,sizeof(header),"POST /v1/update HTTP/1.1\r\nContent-Length: %lu\r\nX-Image-CRC32: %08lx\r\n\r\n",(unsigned long)RIG_ACTIVE,(unsigned long)crc32(image,RIG_ACTIVE));
 request(header);feed(image,RIG_ACTIVE);
}
static void begin_firmware(const uint8_t *firmware,uint32_t n){
 uint8_t descriptor[12];put32(descriptor,n);put32(descriptor+4,65536);put32(descriptor+8,crc32(firmware,n));
 request("POST /v1/firmware/begin HTTP/1.1\r\nContent-Length: 12\r\n\r\n");feed(descriptor,sizeof descriptor);
}
static void firmware_chunk(const uint8_t *data,uint16_t n,uint32_t offset,uint8_t bad_crc){
 char header[200];snprintf(header,sizeof header,"POST /v1/firmware/chunk HTTP/1.1\r\nContent-Length: %u\r\nX-Image-CRC32: %08lx\r\nX-Flash-Offset: %lu\r\n\r\n",n,(unsigned long)(crc32(data,n)^bad_crc),(unsigned long)offset);
 request(header);feed(data,n);
}
int main(int argc,char **argv){
 memset(image,255,sizeof(image));memcpy(image,"UZEBOX\1\0",8);put32(image+8,60000);put32(image+0x195,RIG_TOTAL-RIG_ACTIVE);
 for(uint32_t i=512;i<60512;i++)image[i]=(uint8_t)i;
 memcpy(image+1001,"UZROMID1UNTEST00",16);put32(image+0x14e,crc32(image+512,60000));
 char diag[512];assert(!RigReadDiagnostics()); /* stock firmware: no binary mode */
 binary_ready=1;diag_pages_ready=1;assert(!RigReadDiagnostics()&&!binary_open);
 assert(RigDiagnosticsJson(diag,sizeof diag)&&strstr(diag,"\"mask\":1"));
 diag_pages_ready=17;assert(!RigReadDiagnostics());
 assert(RigDiagnosticsJson(diag,sizeof diag)&&strstr(diag,"\"mask\":17"));
 diag_pages_ready=15;diag_lost=4;assert(RigReadDiagnostics()&&!diag_lost&&!binary_open); /* one lost reply is retried */
 diag_pages_ready=113;assert(!RigReadDiagnostics());
#ifdef RIG_BENCH_DIAG_STAGES
 assert(RigDiagnosticsJson(diag,sizeof diag)&&strstr(diag,"\"mask\":113")&&strstr(diag,"4006000001000000"));
#else
 assert(RigDiagnosticsJson(diag,sizeof diag)&&strstr(diag,"\"mask\":17"));
#endif
 assert(!RigDiagnosticsJson(diag,20));
 reset();request("POST /v1/tests/uart223722 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==202&&rig_result.job==RIG_TEST_UART_MATCHED);
 reset();request("POST /v1/tests/uart230400 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==202&&rig_result.job==RIG_TEST_UART_230400);
 reset();request("POST /v1/tests/uartbuffered223722 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==202&&rig_result.job==RIG_TEST_UART_BUFFERED_MATCHED);
 request("GET /v1/status HTTP/1.1\r\n\r\n");assert(code==200&&strstr(answer,"\"timer\":\"vsync\"")&&strstr(answer,"\"irq_off\":0"));
 reset();assert(RIG_TOTAL==4319232UL);assert(RigRecover()==0&&!RigInstall());
 memset(card+RIG_FIRMWARE+512,0x7e,512);
 request("GET /v1/capture/0 HTTP/1.1\r\n\r\n");assert(code==200&&binary_answer[0]==0x7e&&binary_answer[511]==0x7e);
 request("GET /v1/capture/320 HTTP/1.1\r\n\r\n");assert(code==400);
 request("GET /v1/capture/0x HTTP/1.1\r\n\r\n");assert(code==400);
 request("GET /v1/status HTTP/1.1\r\nHost: rig\r\n\r\n");assert(code==200&&strstr(answer,"timer1_polled")&&strstr(answer,"\"writes_enabled\":" RIG_STRINGIFY(RIG_WRITES_ENABLED)));
 request("POST /v1/tests/at HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==202&&rig_result.running&&rig_result.job==RIG_TEST_AT);
 request("POST /v1/tests/sd HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==409);
 reset();now=3600;upload();assert(code==202&&!active_writes&&RigInstall());
 RigInit();now+=3600;upload();assert(code==202&&RigInstall());
#ifdef RIG_BENCH_READ_WINDOW
 reset();
 for(unsigned window=128;window<=192;window+=32){
  char header[100];snprintf(header,sizeof header,"POST /v1/bulk/window/%u HTTP/1.1\r\nContent-Length: 0\r\n\r\n",window);
  request(header);assert(code==200&&rig_bulk_window==window);
  request("GET /v1/bulk/window HTTP/1.1\r\n\r\n");snprintf(header,sizeof header,"\"requested\":%u",window);
  assert(code==200&&strstr(answer,header)&&strstr(answer,"\"maximum\":192"));
 }
 const char *bad_window[]={"0","129","224","192x","4294967296",""};
 for(unsigned i=0;i<sizeof(bad_window)/sizeof(bad_window[0]);i++){
  char header[100];snprintf(header,sizeof header,"POST /v1/bulk/window/%s HTTP/1.1\r\nContent-Length: 0\r\n\r\n",bad_window[i]);request(header);assert(code==400&&rig_bulk_window==192);
 }
 request("POST /v1/bulk/window/128 HTTP/1.1\r\nContent-Length: 1\r\n\r\n");assert(code==400&&rig_bulk_window==192);
 rig_result.running=1;request("POST /v1/bulk/window/128 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==409&&rig_bulk_window==192);
#endif
#ifdef RIG_BENCH_VIDEO
 reset();request("POST /v1/video/8 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==200&&actual_video==8&&rig_video_hold);
 request("GET /v1/video HTTP/1.1\r\n\r\n");assert(code==200&&strstr(answer,"\"actual\":8"));
 request("POST /v1/video/128 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==200&&actual_video==128);
 request("POST /v1/video/224 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");
#ifdef RIG_BENCH_INLINE
 assert(code==200&&actual_video==224);
 request("GET /v1/video HTTP/1.1\r\n\r\n");assert(code==200&&strstr(answer,"\"pwm_min\":120")&&strstr(answer,"\"pwm_max\":138"));
 request("POST /v1/video/128 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==200&&actual_video==128);
#else
 assert(code==400&&actual_video==128);
#endif
 const char *bad_video[]={"0","255","128x","4294967296"};
 for(unsigned v=0;v<sizeof(bad_video)/sizeof(bad_video[0]);v++){
  char header[100];snprintf(header,sizeof header,"POST /v1/video/%s HTTP/1.1\r\nContent-Length: 0\r\n\r\n",bad_video[v]);request(header);assert(code==400&&actual_video==128);
 }
 request("POST /v1/video/8 HTTP/1.1\r\nContent-Length: 1\r\n\r\n");assert(code==400&&actual_video==128);
 rig_result.running=1;request("POST /v1/video/8 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==409&&actual_video==128);
#endif
#ifdef RIG_BENCH_ENDPOINT
 reset();request("POST /v1/tests/endpoint223722 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==202&&rig_result.job==RIG_TEST_ENDPOINT&&RIG_UART_BUFFERED_JOB(rig_result.job)&&!RIG_UART_BULK_JOB(rig_result.job));
#endif
 reset();request("POST /v1/tests/bulk223722 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");
 assert(code==202&&rig_result.job==RIG_TEST_BULK_MATCHED);
#ifdef RIG_BENCH_FAST
 reset();request("POST /v1/tests/bulk298295 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");
 assert(code==202&&rig_result.job==RIG_TEST_BULK_FAST&&RIG_UART_BULK_JOB(rig_result.job)&&RIG_UART_BUFFERED_JOB(rig_result.job));
 request("POST /v1/tests/bulk298295 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==400);
 reset();request("POST /v1/tests/bulk298295 HTTP/1.1\r\nContent-Length: 1\r\n\r\n");assert(code==400&&!rig_result.running);
#endif
 reset();request("POST /v1/tests/bulk HTTP/1.1\r\nContent-Length: 5\r\n\r\n");assert(code==400&&!rig_result.running);
 reset();rig_result.job=RIG_TEST_BULK;rig_result.min_ticks=5000;rig_result.max_ticks=(6UL<<24)|(17UL<<8)|18;
 request("GET /v1/bulk-error HTTP/1.1\r\n\r\n");assert(code==200&&strstr(answer,"\"stage\":6")&&strstr(answer,"\"offset\":5000")&&strstr(answer,"\"actual\":18"));
 reset();
#ifdef RIG_BENCH_FLOW
 reset();request("POST /v1/tests/flow223722 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==202&&rig_result.job==RIG_TEST_FLOW&&RIG_UART_BUFFERED_JOB(rig_result.job)&&!RIG_UART_BULK_JOB(rig_result.job));
 reset();rig_flow_peak=27;rig_flow_stops=256;uart_rx_pause_level=0;
 request("GET /v1/flow HTTP/1.1\r\n\r\n");assert(code==200&&strstr(answer,"\"peak_queued\":27")&&strstr(answer,"\"stops\":256"));
 reset();
#endif
#ifdef RIG_BENCH_GAME
 reset();request("POST /v1/tests/game223722 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==202&&rig_result.job==RIG_TEST_GAME&&RIG_UART_BUFFERED_JOB(rig_result.job)&&RIG_GAME_JOB(rig_result.job));
 reset();request("POST /v1/tests/gamepush223722 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==202&&rig_result.job==RIG_TEST_GAME_PUSH&&RIG_UART_BUFFERED_JOB(rig_result.job)&&!RIG_UART_BULK_JOB(rig_result.job));
 reset();rig_game.frames=600;rig_game.stage=12;
 request("GET /v1/game HTTP/1.1\r\n\r\n");assert(code==200&&strstr(answer,"\"frames\":600")&&strstr(answer,"\"stage\":12"));
 request("POST /v1/game/policy/1/2 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==200&&rig_game_defer==1&&rig_game_delay==2&&!writes);
 request("GET /v1/game HTTP/1.1\r\n\r\n");assert(code==200&&strstr(answer,"\"defer\":1")&&strstr(answer,"\"delay\":2"));
 const char *bad_policy[]={"2/2","1/9","1/02","1","1/2/","-1/2","1/x"};
 for(unsigned i=0;i<sizeof bad_policy/sizeof bad_policy[0];i++){
  char h[120];snprintf(h,sizeof h,"POST /v1/game/policy/%s HTTP/1.1\r\nContent-Length: 0\r\n\r\n",bad_policy[i]);request(h);assert(code==400&&rig_game_defer==1&&rig_game_delay==2);
 }
 request("POST /v1/game/policy/0/0 HTTP/1.1\r\nContent-Length: 1\r\n\r\n");assert(code==400&&rig_game_defer==1&&rig_game_delay==2);
 rig_result.running=1;request("POST /v1/game/policy/0/0 HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==409&&rig_game_defer==1&&rig_game_delay==2);
 reset();
#endif
 const char *invalid[]={
  "POST /v1/tests/at HTTP/1.1\r\nContent-Length: 0\r\nContent-Length: 0\r\n\r\n",
  "GET /v1/status HTTP/1.1\r\nOrigin: https://foreign.example\r\n\r\n",
  "POST /v1/tests/at HTTP/1.1\r\nContent-Length: 0\r\nTransfer-Encoding: chunked\r\n\r\n",
  "GET /v1/status HTTP/1.1\r\nContent-Length: 42949672960\r\n\r\n",
  "GET /v1/status HTTP/1.1\r\nInvalid\r\n\r\n"};
 for(unsigned i=0;i<sizeof(invalid)/sizeof(invalid[0]);i++){request(invalid[i]);assert(code==400&&!writes);}
 request("GET /v1/status HTTP/1.1\r\n");now+=601;RigTick();assert(code==408);
 reset();upload();assert(code==202&&RigRecover()==1&&!active_writes&&rig_result.job==RIG_INSTALL);
 assert(!memcmp(card+RIG_STAGE,image,RIG_ACTIVE));assert(RigInstall()&&rig_reboot&&!memcmp(card,image,RIG_ACTIVE));assert(RigRecover()==0);
 const unsigned cuts[]={1,31,RIG_ACTIVE/512};
 for(unsigned i=0;i<sizeof(cuts)/sizeof(cuts[0]);i++){
  reset();upload();fail_write=writes+cuts[i];assert(!RigInstall());assert(!memcmp(card+RIG_STAGE,image,RIG_ACTIVE));
  RigInit();fail_write=0;assert(RigRecover()==1&&RigInstall()&&!memcmp(card,image,RIG_ACTIVE));
 }
 reset();fail_write=3;upload();assert(code==503&&!active_writes&&RigRecover()==0);
 reset();image[1010]^=1;upload();assert(code==422&&!active_writes);image[1010]^=1;
 reset();request("POST /v1/wifi HTTP/1.1\r\nContent-Length: 5\r\n\r\n");const uint8_t wifi[]={3,0,'L','A','N'};feed(wifi,5);assert(code==200);
 uint8_t firmware[6167];for(unsigned i=0;i<sizeof(firmware);i++)firmware[i]=(uint8_t)(i*7);
 reset();begin_firmware(firmware,sizeof firmware);assert(code==200&&!RigFirmwarePending()&&!rig_result.running);
 request("POST /v1/firmware/commit HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==409&&!RigFirmwarePending());
 firmware_chunk(firmware+512,512,512,0);assert(code==409);
 firmware_chunk(firmware,4096,0,1);assert(code==422&&!RigFirmwarePending());
 request("GET /v1/firmware/stage HTTP/1.1\r\n\r\n");assert(code==200&&strstr(answer,"\"next\":0"));
 firmware_chunk(firmware,4096,0,0);assert(code==200&&!RigFirmwarePending());
 RigInit();request("GET /v1/firmware/stage HTTP/1.1\r\n\r\n");assert(code==200&&strstr(answer,"\"next\":4096"));
 firmware_chunk(firmware,4096,0,0);assert(code==200); /* lost-ACK replay */
 firmware_chunk(firmware+4096,sizeof firmware-4096,4096,0);assert(code==200&&!RigFirmwarePending());
 card[RIG_FIRMWARE+1]^=1;
 request("POST /v1/firmware/commit HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==422&&!rig_result.running&&!RigFirmwarePending());
 firmware_chunk(firmware,4096,0,0);assert(code==200);
 request("POST /v1/firmware/commit HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==202&&rig_result.running&&RigFirmwarePending());
 assert(!memcmp(card+RIG_FIRMWARE,firmware,sizeof firmware)&&!active_writes);
 reset();
 char h[200];snprintf(h,sizeof(h),"POST /v1/firmware HTTP/1.1\r\nContent-Length: %u\r\nX-Image-CRC32: %08lx\r\nX-Flash-Offset: 4096\r\n\r\n",(unsigned)sizeof(firmware),(unsigned long)crc32(firmware,sizeof(firmware)));
 request(h);feed(firmware,sizeof(firmware));assert(code==202&&!active_writes&&rig_result.job==RIG_FLASH);
 uint32_t n,off,c;assert(RigFirmwareInfo(&n,&off,&c)&&n==sizeof(firmware)&&off==4096&&c==crc32(firmware,n));
 assert(RigFirmwarePending()&&!memcmp(card+RIG_FIRMWARE,firmware,n));assert(RigFirmwareDone()&&!RigFirmwarePending());
 rig_result.running=0;request(h);feed(firmware,sizeof(firmware));assert(code==202&&RigFirmwarePending());
 request("POST /v1/firmware/discard HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==409&&RigFirmwarePending());
 rig_result.running=0;request("POST /v1/firmware/retry HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==202&&rig_result.running);
 rig_result.running=0;request("POST /v1/firmware/discard HTTP/1.1\r\nContent-Length: 0\r\n\r\n");assert(code==200&&!RigFirmwarePending());
 reset();rig_result.run=rig_result.bytes=rig_result.errors=rig_result.ticks=rig_result.min_ticks=rig_result.max_ticks=UINT32_MAX;
 rig_net_poll_failures=rig_net_read_failures=UINT16_MAX;rig_net_uart_faults=UINT8_MAX;
 strcpy(rig_ip,"255.255.255.255");assert(RigStatus(answer,sizeof(answer))>0);
 if(argc==2){FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(image,1,RIG_ACTIVE,f)==RIG_ACTIVE);fclose(f);reset();upload();assert(code==202&&RigInstall());}
 puts("PASS: unattended LAN updates, HTTP bounds, ROM CRC/identity, interrupted installs, firmware staging and journal");
}
