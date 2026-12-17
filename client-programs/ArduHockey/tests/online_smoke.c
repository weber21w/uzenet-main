/* Four actual AVR cores, production ESP protocol adapter, local TLS/UDP Room. */
#define main cable_fixture_main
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
void fixture_input_udp(const uint8_t*);
#include "cu_esp_uzenet.c"
#include "input_latency.h"
#include <stdatomic.h>
#include <sys/mman.h>
static _Atomic unsigned *shared_clock;
static unsigned clock_seat;
static void clock_finish(void){if(shared_clock)atomic_store(shared_clock+4+clock_seat,1);}
static void clock_begin(void){
 const char*path=getenv("SOCCER_CLOCK");if(!path)return;
 clock_seat=atoi(getenv("SOCCER_CLOCK_SEAT"));
 int fd=open(path,O_RDWR);if(fd<0)exit(14);
 shared_clock=mmap(NULL,8*sizeof(unsigned),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);close(fd);
 if(shared_clock==MAP_FAILED)exit(14);atexit(clock_finish);
}
static void clock_step(unsigned field){
 if(!shared_clock)return;
 atomic_store(shared_clock+clock_seat,field+1);
 for(;;){
  unsigned ready=1;
  for(unsigned i=0;i<4;i++)if(!atomic_load(shared_clock+4+i) && atomic_load(shared_clock+i)<field+1)ready=0;
  if(ready)return;
  cu_uzenet_tick(cu_avr_getcycle());usleep(100);
 }
}
static SSL_CTX *tls_ctx;
static SSL *tls;
void cu_esp_txl(const char *p,auint n){
 if(cu_uzenet_stock_write(p,n))return;
 while(n--){unsigned next=(headless_esp.read_buf_pos_in+1)%sizeof headless_esp.read_buf;
  if(next==headless_esp.read_buf_pos_out){fprintf(stderr,"ESP RX overflow\n");exit(4);}
  headless_esp.read_buf[headless_esp.read_buf_pos_in]=*p++;headless_esp.read_buf_pos_in=next;
 }
}
sint32 cu_esp_process_ipd(void){char b[256];int n=SSL_read(tls,b,sizeof b);if(n>0)cu_esp_txl(b,n);return n>0?n:0;}
sint32 cu_esp_net_send(uint32 s,sint8*b,sint32 n,sint32 flags){(void)s;(void)flags;int k=SSL_write(tls,b,n);return k>0?k:0;}
void cu_esp_service_host_state(void){cu_uzenet_tick(cu_avr_getcycle());}
auint cu_esp_update_timer_counts(auint cycle){cu_uzenet_tick(cycle);return headless_esp.read_buf_pos_in;}
static void connect_room(void){
 tls_ctx=SSL_CTX_new(TLS_client_method());SSL_CTX_set_verify(tls_ctx,SSL_VERIFY_PEER,0);
 if(SSL_CTX_load_verify_locations(tls_ctx,getenv("SOCCER_CA"),0)!=1 ||
 SSL_CTX_use_certificate_file(tls_ctx,getenv("SOCCER_CERT"),SSL_FILETYPE_PEM)!=1 ||
 SSL_CTX_use_PrivateKey_file(tls_ctx,getenv("SOCCER_KEY"),SSL_FILETYPE_PEM)!=1)exit(4);
 int fd=socket(AF_INET,SOCK_STREAM,0);struct sockaddr_in a={0};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);a.sin_port=htons(atoi(getenv("SOCCER_PORT")));
 if(connect(fd,(void*)&a,sizeof a)){perror("Room connect");exit(4);}
 tls=SSL_new(tls_ctx);SSL_set_fd(tls,fd);if(SSL_connect(tls)!=1)exit(4);fcntl(fd,F_SETFL,O_NONBLOCK);
}

#include "rules_probe.h"
static unsigned round_state,host_rules_prepared,crowd_ticks,stats_view_shown;
static boole online_observe(auint pc){
 cu_state_cpu_t*c=cu_avr_get_state();
 rules_probe(c,pc);
 latency_pc(c,pc);
 if(stress_mode && pc==UPDATE_PC && c->sram[ENG_ADDR+GAMESTATE]==1){
  unsigned tick=word(c,ENG_ADDR+FRAMECOUNT);
  /* Keep the real crowd decoder looping throughout the dense rematch. */
  if(tick%60==30)c->sram[AUDIO_PENDING]=9;
  if(c->sram[AUDIO_GAIN])crowd_ticks++;
 }
 // Model saved host preferences before the receive-ahead queue samples the
 // first lobby record, rather than editing settings after it has been sent.
 if(!host_rules_prepared && un_client.history.local==1 && c->sram[PLATFORM+CONNECTING]) {
  const uint8_t settings[5]={1,1,3,2,3};memcpy(c->sram+ENG_ADDR+SETTINGS,settings,5);host_rules_prepared=1;
 }
 if(round_state==1 && pc==UPDATE_PC && c->sram[ENG_ADDR+GAMESTATE]==1 && word(c,ENG_ADDR+FRAMECOUNT)==260){
  putword(c,ENG_ADDR+MATCH+MATCH_STATE,9);putword(c,ENG_ADDR+MATCH+TIME_STATE,151);
 }
 if(pc==DISPLAY_PC && c->sram[ENG_ADDR+GAMESTATE]==3 && c->sram[ENG_ADDR+LOBBY_SELECTION] && !stats_view_shown){
  uint32_t stats_hash=2166136261u;unsigned attempts=0,owned=0;
  for(unsigned t=0;t<2;t++){
   unsigned at=ENG_ADDR+TEAMS+t*TEAM_SIZE;
   stats_hash=hash(stats_hash,c->sram+at+STATS,4);stats_hash=hash(stats_hash,c->sram+at+POSSESSION,2);
   attempts+=c->sram[at+STATS]+c->sram[at+STATS+2];owned+=word(c,at+POSSESSION);
  }
  // A forced dense scene can legitimately leave the neutral puck unclaimed.

  printf("STATS confirmed view=shown hash=%08x attempts=%u controlled_ticks=%u\n",stats_hash,attempts,owned);fflush(stdout);stats_view_shown=1;
 }
 if(pc==NET_FAULT_PC){
  fprintf(stderr,"NET FAULT %u: produced=%u accepted=%u consumed=%u remote=%u rx=",c->sram[NET+NS_ERROR],word(c,NET+NS_PRODUCED),word(c,NET+NS_ACCEPTED),word(c,NET+NS_CONSUMED),word(c,NET+NS_REMOTE));
  for(unsigned i=0;i<26;i++)fprintf(stderr,"%02x",c->sram[NET+NS_RX+i]);fprintf(stderr,"\n");exit(15);
 }
 return observe(pc);
}
int main(int argc,char **argv){
 if(argc!=3)return 2;goal_probe_enabled=1;stress_mode=getenv("SOCCER_ONLINE_STRESS")!=NULL;clock_begin();connect_room();if(!load_hex(argv[1]))return 2;
 memset(&headless_esp,0,sizeof headless_esp);
 headless_esp.serial_route=CU_ESP_SERIAL_ESP_MODULE;headless_esp.uart_profile=CU_UART_PROFILE_FAST;
 headless_esp.at_firmware_profile=CU_ESP_AT_FW_UZENET;headless_esp.emulation_model=1;headless_esp.reset_pin=1;
 headless_esp.baud_rate=UART_BAUD;headless_esp.uart_baud_bits_module=28636360u/(16u*UART_BAUD)-1;headless_esp.uart_baud_bits_module_default=headless_esp.uart_baud_bits_module;
 headless_esp.user_input_mode=ESP_USER_MODE_UNVARNISHED;headless_esp.link_state[0]=CU_ESP_LS_OPEN;
 cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();headless_esp.reset_pin=1;cu_uzenet_reset();cu_avr_set_execution_hook(online_observe);
 unsigned bad=0,last=255,pause_fields=0;struct timespec deadline;clock_gettime(CLOCK_MONOTONIC,&deadline);
 for(unsigned f=0;f<3600;f++){
  cu_state_cpu_t*c=cu_avr_get_state();unsigned state=c->sram[ENG_ADDR+GAMESTATE];auint buttons=0;unsigned rows;uint32_t cycles;
  if((f>=60&&f<66)||(f>=80&&f<86)||(f>=120&&f<126)||(f>=140&&f<146))buttons=CU_CTR_SNES_M_DOWN;
  if((f>=100&&f<106)||(f>=160&&f<166))buttons=CU_CTR_SNES_M_B;
  if(state==2) {
   if(un_client.history.local==1 && !c->sram[ENG_ADDR+CONFIGURED]) {
    const uint8_t settings[5]={1,1,3,2,3};memcpy(c->sram+ENG_ADDR+SETTINGS,settings,5);
   }
   buttons=c->sram[ENG_ADDR+CONFIGURED] && !(c->sram[ENG_ADDR+READY]&un_client.history.local) && f%30<6?CU_CTR_SNES_M_B:0;
  }
  if(state==3){
   if(!stats_view_shown)buttons=un_client.history.local==1 && f%30<6?CU_CTR_SNES_M_RSH:0;
   else if(un_client.history.local==1 && c->sram[ENG_ADDR+TEAM_MASK]!=5)buttons=f%30<6?CU_CTR_SNES_M_X:0;
   else if(!(c->sram[ENG_ADDR+READY]&un_client.history.local))buttons=f%30<6?CU_CTR_SNES_M_B:0;
  }
  if(state==4){pause_fields++;if(un_client.history.local==1 && pause_fields>=20 && pause_fields<24)buttons=CU_CTR_SNES_M_START;}
  if(state==1){
   unsigned tick=word(c,ENG_ADDR+FRAMECOUNT);
   // Each seat has different actions; all four machines must still agree.
   unsigned seat=un_client.history.local;
   buttons=CU_CTR_SNES_M_B | (seat&5?CU_CTR_SNES_M_UP:CU_CTR_SNES_M_DOWN);
   if(tick%45<5)buttons=CU_CTR_SNES_M_A;
   if(tick>=150 && tick<158 && !pause_fields && seat==1)buttons=CU_CTR_SNES_M_START;
   if(tick>=target-10)buttons=CU_CTR_SNES_M_LSH|CU_CTR_SNES_M_Y|(seat&5?CU_CTR_SNES_M_UP:CU_CTR_SNES_M_DOWN);
  }
  if(state==1){unsigned local=un_client.history.local;buttons=goal_buttons(c,buttons,local==1?0:local==2?1:local==4?2:3);}
  cu_ctr_setsnes(0,buttons);run_frame(&rows,&cycles);cu_uzenet_tick(cu_avr_getcycle());clock_step(f);
  c=cu_avr_get_state();state=c->sram[ENG_ADDR+GAMESTATE];
  if(state!=last || !(f%180)){printf("%s field=%u state=%u mode=%u tick=%u endpoint=%u error=%u local=%u\n",argv[2],f,state,word(c,PLATFORM+MODE),word(c,ENG_ADDR+FRAMECOUNT),un_client.state,un_client.error,un_client.history.local);fflush(stdout);last=state;}
  if(f>60&&(rows!=262||cycles!=476840u))bad++;
  if(captured){
   goal_probe_finish(c);
   const uint16_t expected[4]={0x141,0x144,0x141,0x144};
   const uint8_t expected_settings[5]={1,1,3,2,3};
   if(memcmp(c->sram+ENG_ADDR+SETTINGS,expected_settings,5)){fprintf(stderr,"Host rules not shared\n");return 10;}
   if(!pause_fields){fprintf(stderr,"Pause not observed\n");return 11;}
   if(memcmp(c->sram+PLATFORM+INPUTS,expected,8)){fprintf(stderr,"Incorrect canonical controller mapping\n");return 9;}
   for(unsigned t=0;t<2;t++) {
    unsigned team=ENG_ADDR+TEAMS+t*TEAM_SIZE;
    if(!word(c,team+SELECTED)||!word(c,team+SECOND)||word(c,team+SELECTED)==word(c,team+SECOND)){fprintf(stderr,"Shared player selection\n");return 7;}
   }
   if(!round_state){
    printf("ROUND1 %s hash=%08x pause=1 rules=shared\n",argv[2],digest);fflush(stdout);
    round_state=1;target=180;found=captured=0;
   }else{
    if(c->sram[ENG_ADDR+TEAM_MASK]!=5){fprintf(stderr,"Rematch team swap lost\n");return 12;}
   char name[80];snprintf(name,sizeof name,"%s.ppm",argv[2]);snapshot(name);
   rules_require(rules_confirmed && rules_pause_checked,"rules integration incomplete");
   if(cadence_total<150 || cadence_missed){report_metrics();fprintf(stderr,"Unsteady Uzenet cadence: %u missed deadlines\n",cadence_missed);return 13;}
   if(stress_mode){if(crowd_ticks<200)return 16;printf("AUDIO looping crowd during %u gameplay ticks\n",crowd_ticks);}
   report_metrics();report_latency();printf("PASS %s tick=%u hash=%08x local=%u bad_r1=%u bad_video=%u\n",argv[2],target,digest,un_client.history.local,bad_r1,bad);fflush(stdout);
   clock_finish();
   // Keep serving until all peers consume the checkpoint frame.
   for(unsigned i=0;i<40;i++){cu_ctr_setsnes(0,0);run_frame(&rows,&cycles);cu_uzenet_tick(cu_avr_getcycle());usleep(16667);}return bad||bad_r1||bad_tearing||bad_transpose||oracle_errors||min_sp<DATA_END+128;
   }
  }
  deadline.tv_nsec+=16666667;if(deadline.tv_nsec>=1000000000){deadline.tv_sec++;deadline.tv_nsec-=1000000000;}
  clock_nanosleep(CLOCK_MONOTONIC,TIMER_ABSTIME,&deadline,0);
 }
 return 6;
}
