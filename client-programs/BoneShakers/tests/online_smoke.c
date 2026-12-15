/* Actual BoneShakers AVR + CUzeBox UART/ESP adapter + real local TLS/UDP Room.
 * Reuse only the offline fixture's peripheral stubs and observation helpers. */
static unsigned online_mask(void);
static unsigned online_host(void);
static unsigned online_epoch(void);
#define BONE_JOIN_MASK online_mask
#define BONE_JOIN_HOST online_host
#define BONE_JOIN_EPOCH online_epoch
#define main offline_fixture_main
#define cu_esp_txl unused_txl
#define cu_esp_process_ipd unused_ipd
#define cu_esp_net_send unused_send
#define cu_esp_update_timer_counts unused_timer
#define cu_esp_service_host_state unused_service
#include "emulator_smoke.c"
#undef main
#undef cu_esp_txl
#undef cu_esp_process_ipd
#undef cu_esp_net_send
#undef cu_esp_update_timer_counts
#undef cu_esp_service_host_state
#include <openssl/ssl.h>
#include <time.h>
void cu_esp_txl(const char*,auint);
sint32 cu_esp_process_ipd(void);
sint32 cu_esp_net_send(uint32,sint8*,sint32,sint32);
#include "cu_esp_uzenet.c"
static unsigned online_mask(void){return un_client.lobby.active;}
static unsigned online_host(void){return 1u<<un_client.lobby.host;}
static unsigned online_epoch(void){return un_client.lobby.epoch;}
static SSL_CTX *tls_ctx;
static SSL *tls;
void cu_esp_txl(const char *p,auint n){
 if(cu_uzenet_stock_write(p,n))return;
 while(n--){unsigned next=(headless_esp.read_buf_pos_in+1)%sizeof headless_esp.read_buf;
  if(next==headless_esp.read_buf_pos_out){fprintf(stderr,"ESP RX overflow\n");exit(4);}
  headless_esp.read_buf[headless_esp.read_buf_pos_in]=*p++;headless_esp.read_buf_pos_in=next;
 }
}
sint32 cu_esp_process_ipd(void){
 char b[256];int n=SSL_read(tls,b,sizeof b);if(n>0)cu_esp_txl(b,n);return n>0?n:0;
}
sint32 cu_esp_net_send(uint32 s,sint8*b,sint32 n,sint32 flags){(void)s;(void)flags;int k=SSL_write(tls,b,n);return k>0?k:0;}
void cu_esp_service_host_state(void){cu_uzenet_tick(cu_avr_getcycle());}
auint cu_esp_update_timer_counts(auint cycle){cu_uzenet_tick(cycle);return headless_esp.read_buf_pos_in;}
static void connect_room(void){
 tls_ctx=SSL_CTX_new(TLS_client_method());SSL_CTX_set_verify(tls_ctx,SSL_VERIFY_PEER,0);
 if(SSL_CTX_load_verify_locations(tls_ctx,getenv("BONE_CA"),0)!=1 ||
 SSL_CTX_use_certificate_file(tls_ctx,getenv("BONE_CERT"),SSL_FILETYPE_PEM)!=1 ||
 SSL_CTX_use_PrivateKey_file(tls_ctx,getenv("BONE_KEY"),SSL_FILETYPE_PEM)!=1)exit(4);
 int fd=socket(AF_INET,SOCK_STREAM,0);struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);a.sin_port=htons(atoi(getenv("BONE_PORT")));
 if(connect(fd,(void*)&a,sizeof a)){perror("Room connect");exit(4);}
 tls=SSL_new(tls_ctx);SSL_set_fd(tls,fd);if(SSL_connect(tls)!=1)exit(4);fcntl(fd,F_SETFL,O_NONBLOCK);
}
int main(int argc,char **argv){
 if(argc!=3)return 2;instance_role=argv[2];unsigned humans=getenv("BONE_PLAYERS")?atoi(getenv("BONE_PLAYERS")):2;
 if(humans<2||humans>4)return 2;connect_room();if(!load_hex(argv[1]))return 2;
 memset(&headless_esp,0,sizeof headless_esp);
 headless_esp.serial_route=CU_ESP_SERIAL_ESP_MODULE;headless_esp.uart_profile=CU_UART_PROFILE_FAST;
 headless_esp.at_firmware_profile=CU_ESP_AT_FW_UZENET;headless_esp.emulation_model=1;headless_esp.reset_pin=1;
 headless_esp.baud_rate=57600;headless_esp.uart_baud_bits_module=30;headless_esp.uart_baud_bits_module_default=30;
 headless_esp.user_input_mode=ESP_USER_MODE_UNVARNISHED;headless_esp.link_state[0]=CU_ESP_LS_OPEN;
 cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();headless_esp.reset_pin=1;cu_uzenet_reset();
 cu_avr_set_execution_hook(invariant_hook);
 unsigned rows,cyc,last=255,bad=0,play_at=0,pace_clock=0,epoch_seen=0,restore_seen=0,leave_at=0;int course=0,play=0,online=0;
 struct timespec deadline;clock_gettime(CLOCK_MONOTONIC,&deadline);
 for(unsigned f=0;f<7000;f++){
  cu_state_cpu_t*c=cu_avr_get_state();unsigned st=word(c,BONE_STATE_ADDR);auint buttons=0;
  if((f>=60&&f<66)||(f>=78&&f<84)||(f>=96&&f<102))buttons=CU_CTR_SNES_M_DOWN;
  if(f>=138&&f<144)buttons=CU_CTR_SNES_M_DOWN;
  unsigned confirm=156;
  if((f>=114&&f<120)||(f>=confirm&&f<confirm+6))buttons=CU_CTR_SNES_M_A;
  if(st==3&&f>170){course=1;buttons=f%18<6?CU_CTR_SNES_M_A:0;}
  if(st==7){if(!play || epoch_seen!=un_client.lobby.epoch || restore_seen!=joins_observed){play_at=f;pace_clock=word(c,BONE_RACE_ADDR);epoch_seen=un_client.lobby.epoch;restore_seen=joins_observed;}play=1;buttons=CU_CTR_SNES_M_B|((f&64)?CU_CTR_SNES_M_LEFT:CU_CTR_SNES_M_RIGHT);}
  const char *control=getenv("BONE_CONTROL_FILE");
  if(control && !leave_at){FILE *file=fopen(control,"r");if(file){leave_at=f;fclose(file);}}
  if(leave_at){unsigned elapsed=f-leave_at;buttons=elapsed<6?CU_CTR_SNES_M_START:elapsed>=12&&elapsed<18?CU_CTR_SNES_M_DOWN:elapsed>=24?CU_CTR_SNES_M_A:0;}
  cu_ctr_setsnes(0,buttons);run_frame(&rows,&cyc);cu_uzenet_tick(cu_avr_getcycle());
  c=cu_avr_get_state();st=word(c,BONE_STATE_ADDR);if(c->sram[BONE_ONLINE_ADDR])online=1;
  if(st!=last){printf("%s field=%u state=%u online=%u frame=%u race=%u endpoint=%u error=%u\n",argv[2],f,st,c->sram[BONE_ONLINE_ADDR],word(c,BONE_FRAME_ADDR),word(c,BONE_RACE_ADDR),un_client.state,un_client.error);fflush(stdout);last=st;}
  if(f>60&&(rows!=262||cyc!=476840)){bad++;fprintf(stderr,"%s bad timing field=%u rows=%u cycles=%u pc=%x state=%u race=%u\n",argv[2],f,rows,cyc,c->pc,st,word(c,BONE_RACE_ADDR));}
  if(leave_at && st==0){printf("%s LEFT voluntarily bad_r1=%u bad_video=%u\n",argv[2],hook_bad_r1,bad);return bad||hook_bad_r1;}
  if(st==15 || (play&&st!=7)){fprintf(stderr,"Unexpected game exit %u\n",st);return 5;}
  if(canonical_ready){
   printf("%s human top speeds:",argv[2]);
   for(unsigned i=0;i<humans;i++){
    unsigned speed=c->sram[BONE_STATS_ADDR+i*(BONE_STATS_SIZE/4)+2];
    if(!speed){fprintf(stderr,"Human car %u did not accelerate\n",i);return 8;}
    printf(" %u",speed);
   }
   printf(" car positions:");for(unsigned i=0;i<4;i++)printf(" (%d,%d)",(int16_t)word(c,BONE_PLAYERS_ADDR+i*31),(int16_t)word(c,BONE_PLAYERS_ADDR+i*31+2));puts("");
   printf("%s pacing: %u simulation ticks / %u video fields\n",argv[2],word(c,BONE_RACE_ADDR)-pace_clock,f-play_at);
   printf("%s PASS online=%d host_course=%d play=%d frame=%u race=%u hash=%08x mask=%u bad_r1=%u bad_video=%u\n",argv[2],online,course,play,word(c,BONE_FRAME_ADDR),word(c,BONE_RACE_ADDR),canonical_hash,un_client.history.local,hook_bad_r1,bad);return !online||!play||bad||hook_bad_r1;}
  deadline.tv_nsec+=16666667;if(deadline.tv_nsec>=1000000000){deadline.tv_sec++;deadline.tv_nsec-=1000000000;}
  clock_nanosleep(CLOCK_MONOTONIC,TIMER_ABSTIME,&deadline,0);
 }
 fprintf(stderr,"Online pair timed out\n");return 6;
}
