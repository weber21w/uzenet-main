/* Optional native AVR smoke fixture. Headless peripheral stubs adapted from
 * CUzeBoxEX tests/serial_link/catacombs_pair_headless.c. The ROM is unmodified;
 * controller buttons drive menus, and two inherited pipes form a UART cable.
 * Run through tests/emulator_smoke.py, which supplies addresses from the current ELF.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "cu_avr.h"
#include "cu_ctr.h"
#include "cu_esp.h"

static cu_state_esp_t headless_esp;
cu_state_esp_t* cu_esp_get_state(void){ return &headless_esp; }
void cu_esp_reset_pin(uint8 state, auint cycle){ (void)state; (void)cycle; }
auint cu_gun_build_packet(sint32 wx, sint32 wy, auint trigger_down, auint* light_out){ (void)wx;(void)wy;(void)trigger_down; if(light_out)*light_out=0; return 0; }
/* Minimal nonblocking TCP byte cable for the headless two-console regression. */
static int cable_fd=-1,cable_tx_fd=-1; static int cable_closed=0;
static uint8 cable_rx[4096], cable_tx[4096];
static unsigned cable_rx_h=0,cable_rx_t=0,cable_rx_n=0,cable_tx_h=0,cable_tx_t=0,cable_tx_n=0;
static void cable_pump(void){
  if(cable_closed) return;
  while(cable_tx_n){
    unsigned chunk=sizeof(cable_tx)-cable_tx_h; if(chunk>cable_tx_n)chunk=cable_tx_n;
    ssize_t n=write(cable_tx_fd,cable_tx+cable_tx_h,chunk);
    if(n>0){ cable_tx_h=(cable_tx_h+(unsigned)n)%sizeof(cable_tx); cable_tx_n-=(unsigned)n; continue; }
    if(errno==EAGAIN||errno==EWOULDBLOCK) break; perror("send"); exit(3);
  }
  while(cable_rx_n<sizeof(cable_rx)){
    unsigned free_n=sizeof(cable_rx)-cable_rx_n;
    unsigned chunk=sizeof(cable_rx)-cable_rx_t; if(chunk>free_n)chunk=free_n;
    ssize_t n=read(cable_fd,cable_rx+cable_rx_t,chunk);
    if(n>0){ cable_rx_t=(cable_rx_t+(unsigned)n)%sizeof(cable_rx); cable_rx_n+=(unsigned)n; continue; }
    if(n==0){ cable_closed=1; return; }
    if(errno==EAGAIN||errno==EWOULDBLOCK) break; perror("recv"); exit(3);
  }
}
sint32 cu_esp_host_serial_start(void){ return -1; }
void cu_esp_host_serial_end(void){}
void cu_esp_host_serial_write(uint8 c){ (void)c; }
uint8 cu_esp_host_serial_read(void){ return 0; }
auint cu_esp_host_serial_rx_bytes_ready(void){ return 0; }
sint32 cu_esp_tcp_serial_start(void){ return 0; }
void cu_esp_tcp_serial_end(void){}
void cu_esp_tcp_serial_write(uint8 c){
  if(cable_tx_n>=sizeof(cable_tx)){ fprintf(stderr,"tx overflow\n"); exit(3); }
  cable_tx[cable_tx_t]=c; cable_tx_t=(cable_tx_t+1)%sizeof(cable_tx); cable_tx_n++; cable_pump();
}
uint8 cu_esp_tcp_serial_read(void){ uint8 c=0; cable_pump(); if(cable_rx_n){ c=cable_rx[cable_rx_h]; cable_rx_h=(cable_rx_h+1)%sizeof(cable_rx); cable_rx_n--; } return c; }
auint cu_esp_tcp_serial_rx_bytes_ready(void){ cable_pump(); return cable_rx_n; }
void cu_esp_serial_midi_write(uint8 c){ (void)c; }
uint8 cu_esp_serial_midi_read(void){ return 0; }
auint cu_esp_serial_midi_rx_bytes_ready(void){ return 0; }
void cu_esp_txp(const char *s){ (void)s; }
void cu_esp_txl(const char *s, auint l){ (void)s;(void)l; }
void cu_esp_txi(sint32 v){ (void)v; }
void cu_esp_txp_error(void){}
void cu_esp_txp_ok(void){}
sint32 cu_esp_mqtt_publish(const char *topic, const uint8 *data, uint32 len, uint8 qos, uint8 retain){(void)topic;(void)data;(void)len;(void)qos;(void)retain;return -1;}
sint32 cu_esp_net_send(uint32 s, sint8 *b, sint32 l, sint32 f){ (void)s;(void)b;(void)l;(void)f; return -1; }
void cu_esp_process_at(sint8 *b){ (void)b; }
void cu_esp_save_uart(void){}
void cu_esp_clear_at_command(void){}
auint cu_esp_update_timer_counts(auint cycle){ return cycle; }
sint32 cu_esp_process_ipd(void){ return 0; }
void cu_esp_service_host_state(void){}
void cu_esp_runtime_shutdown(void){}
boole cu_esp_config_live_ready(void){ return TRUE; }
auint cu_esp_load_config(void){ return 1; }
void cu_esp_apply_serial_route_live(void){}
auint cu_kbd_enabled = 0;
auint cu_kbd_state=0, cu_kbd_clock=0, cu_kbd_data_in=0, cu_kbd_data_out=0, cu_kbd_bypassed=0;
auint cu_kbd_queue_in=0, cu_kbd_queue_out=0, cu_kbd_held_lctrl=0;
uint8 cu_kbd_queue[512];
uint8 cu_mouse_enabled=0, cu_mouse_buttons=0, cu_mouse_scale=0;
sint32 cu_mouse_dx=0, cu_mouse_dy=0;

auint cu_hap_process(auint prev, auint curr){ (void)prev; return curr; }
auint cu_kbd_process(auint prev, auint curr){ (void)prev; return curr; }

/* SPI is irrelevant for this boot/link test. */
void cu_spi_reset(auint cycle){ (void)cycle; }
void cu_spi_cs_set(auint id, boole ena, auint cycle){ (void)id; (void)ena; (void)cycle; }
void cu_spi_send(auint data, auint cycle){ (void)data; (void)cycle; }
auint cu_spi_recv(auint cycle){ (void)cycle; return 0xFFu; }

/* Optional input devices are disabled. */
void cu_gun_reset(void){}
void cu_gun_latch_event(void){}
auint cu_gun_any_enabled(void){ return 0; }
auint cu_gun_get_enabled(auint p){ (void)p; return 0; }
auint cu_gun_get_latched(auint p){ (void)p; return 0; }
void cu_hap_reset_sessions(void){}
void cu_hap_route_payload_port(auint p, uint8 v){ (void)p; (void)v; }
auint cu_kbd_get_enabled(void){ return 0; }
void cu_kbd_reset_sessions(void){}
auint cu_kbd_response_for_port_command(auint p, auint c){ (void)p; (void)c; return 0xFF; }
void cu_kbd_set_vdev_session(auint p, boole e){ (void)p; (void)e; }
auint cu_mouse_get_enabled(void){ return 0; }

boole ginput_gameplay_controller_buttons(auint i,auint*out){(void)i;if(out)*out=0;return FALSE;}
boole ginput_host_get_controller_buttons(auint i,auint*out){(void)i;if(out)*out=0;return FALSE;}
auint ginput_host_get_keyboard_buttons(void){ return 0; }
void ginput_host_get_mouse_buttons(auint*out){if(out)*out=0;}
void ginput_host_consume_mouse_delta(sint32 *x, sint32 *y){ if(x)*x=0; if(y)*y=0; }

static int hexbyte(const char *p){ char b[3]={p[0],p[1],0}; return (int)strtol(b,NULL,16); }
static int load_hex(const char *path){
  FILE *f=fopen(path,"r"); char line[1024]; uint32_t base=0; cu_state_cpu_t *s=cu_avr_get_state();
  if(!f){perror(path); return 0;} memset(s->crom,0xFF,sizeof(s->crom));
  while(fgets(line,sizeof(line),f)){
    if(line[0]!=':') continue; int n=hexbyte(line+1); uint32_t a=(hexbyte(line+3)<<8)|hexbyte(line+5); int t=hexbyte(line+7);
    if(t==0){ for(int i=0;i<n;i++){ uint32_t x=base+a+i; if(x<sizeof(s->crom)) s->crom[x]=(uint8)hexbyte(line+9+i*2); } }
    else if(t==4){ base=((uint32_t)((hexbyte(line+9)<<8)|hexbyte(line+11)))<<16; }
    else if(t==1) break;
  }
  fclose(f); return 1;
}

static void run_frame(unsigned *rows_out, uint32_t *cycles_out){
  unsigned rows=0; uint32_t start=cu_avr_getcycle();
  while(rows<400){ auint r=cu_avr_run(); if(r & CU_GET_ROW) rows++; if(r & CU_GET_FRAME) break; }
  *rows_out=rows; *cycles_out=(uint32_t)(cu_avr_getcycle()-start);
}

static int open_cable(const char *role,unsigned port){
 (void)role;(void)port;const char*rx=getenv("BONE_CABLE_RX"),*tx=getenv("BONE_CABLE_TX");
 if(!rx||!tx)return -1;int fd=atoi(rx);cable_tx_fd=atoi(tx);
 fcntl(fd,F_SETFL,fcntl(fd,F_GETFL,0)|O_NONBLOCK);
 fcntl(cable_tx_fd,F_SETFL,fcntl(cable_tx_fd,F_GETFL,0)|O_NONBLOCK);return fd;
}

#ifndef BONE_TARGET_FRAME
#define BONE_TARGET_FRAME 1000u
#endif
static unsigned profile_mode=0;
static unsigned hook_ticks=0,hook_displays=0,hook_bad_r1=0;
static unsigned canonical_ready=0,joins_observed=0;
static unsigned checkpoint_frame=65535;
static uint32_t canonical_hash=0;
static uint16_t word(cu_state_cpu_t*c,unsigned a);
static uint32_t hash(uint32_t v,const uint8_t*p,unsigned n);
static const char *instance_role="single";
static uint32_t physical_hash(cu_state_cpu_t*c){
 uint32_t h=2166136261u;
 for(unsigned i=0;i<4;i++){
  const uint8_t*p=c->sram+BONE_PLAYERS_ADDR+i*(BONE_PLAYERS_SIZE/4);
  h=hash(h,p,13);h=hash(h,p+18,BONE_PLAYERS_SIZE/4-18);
 }
 h=hash(h,c->sram+BONE_STATS_ADDR,BONE_STATS_SIZE);
 h=hash(h,c->sram+BONE_POSITIONS_ADDR,BONE_POSITIONS_SIZE);
 h=hash(h,c->sram+BONE_SHOTS_ADDR,BONE_SHOTS_SIZE);
 h=hash(h,c->sram+BONE_MINES_ADDR,BONE_MINES_SIZE);
 h=hash(h,c->sram+BONE_PICKUPS_ADDR,BONE_PICKUPS_SIZE);
 h=hash(h,c->sram+BONE_BALLOONS_ADDR,BONE_BALLOONS_SIZE);
 h=hash(h,c->sram+BONE_POPS_ADDR,BONE_POPS_SIZE);
 return hash(h,c->sram+BONE_RACE_ADDR,2);
}
static boole invariant_hook(auint pc){
#ifdef BONE_RESTORED_PC
 if(pc==BONE_RESTORED_PC){joins_observed++;
  cu_state_cpu_t*c=cu_avr_get_state();
  printf("%s JOIN frame=%u race=%u mask=%u hash=%08x\n",instance_role,
         word(c,BONE_FRAME_ADDR),word(c,BONE_RACE_ADDR),BONE_JOIN_MASK(),physical_hash(c));
  printf("%s AUTH host=%u epoch=%u\n",instance_role,BONE_JOIN_HOST(),BONE_JOIN_EPOCH());fflush(stdout);
 }
#endif
 if(pc==BONE_TICK_PC || pc==BONE_DISPLAY_PC){
  if(pc==BONE_TICK_PC){
   hook_ticks++;
   cu_state_cpu_t*c=cu_avr_get_state();
#ifdef BONE_RESTORED_PC
   unsigned current=word(c,BONE_FRAME_ADDR);
   if(current && !(current&63u) && current!=checkpoint_frame){
    checkpoint_frame=current;printf("%s CHECK frame=%u mask=%u host=%u hash=%08x\n",instance_role,current,BONE_JOIN_MASK(),BONE_JOIN_HOST(),physical_hash(c));fflush(stdout);
   }
#endif
   if(!canonical_ready && word(c,profile_mode?BONE_RACE_ADDR:BONE_FRAME_ADDR)==BONE_TARGET_FRAME){
    canonical_hash=physical_hash(c);canonical_ready=1;
   }
  }else hook_displays++;
  if(cu_avr_get_state()->iors[1]){hook_bad_r1++;if(hook_bad_r1<5)fprintf(stderr,"r1 nonzero pc=%x value=%u\n",pc,cu_avr_get_state()->iors[1]);}
 }return FALSE;
}
static uint16_t word(cu_state_cpu_t*c,unsigned a){return c->sram[a]|((uint16_t)c->sram[a+1]<<8);}
static uint32_t hash(uint32_t v,const uint8_t*p,unsigned n){while(n--)v=(v^*p++)*16777619u;return v;}
int main(int argc,char**argv){
 if(argc<3)return 2;profile_mode=!strcmp(argv[2],"profile");int pair=argc>3,server=pair&&!strcmp(argv[2],"server");
 if(pair){cable_fd=open_cable(argv[2],strtoul(argv[3],0,10));if(cable_fd<0)return 2;}else cable_closed=1;
 if(!load_hex(argv[1]))return 2;
 memset(&headless_esp,0,sizeof headless_esp);headless_esp.serial_route=CU_ESP_SERIAL_TCP_SERIAL;headless_esp.uart_profile=CU_UART_PROFILE_FAST;
 cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();cu_avr_set_execution_hook(invariant_hook);
 unsigned rows,cyc,last=255,bad_timing=0,progress=0,target_at=0,play_at=0;uint32_t target_hash=0;int saw_multi=0,saw_online=0,saw_uart=0,saw_title=0;
 for(unsigned f=0;f<(pair?8000u:5000u);f++){
  cu_state_cpu_t*c=cu_avr_get_state();unsigned st=word(c,BONE_STATE_ADDR);auint buttons=0;
  if((f>=60&&f<66)||(f>=78&&f<84)||(f>=96&&f<102))buttons=CU_CTR_SNES_M_DOWN;
  if(f>=114&&f<120)buttons=CU_CTR_SNES_M_A;
  if(f>=138&&f<144 && !pair)buttons=CU_CTR_SNES_M_DOWN;
  if((!pair&&f>=156&&f<162)||(pair&&f>=(server?156u:174u)&&f<(server?162u:180u)))buttons=CU_CTR_SNES_M_A;
  if(!pair&&f>=330&&f<336)buttons=CU_CTR_SNES_M_START;
  if(!pair&&f>=350&&f<356)buttons=CU_CTR_SNES_M_DOWN;
  if(!pair&&f>=368&&f<374)buttons=CU_CTR_SNES_M_A;
  if(!pair&&st==3 && f>390)buttons=(f%18u<6u)?CU_CTR_SNES_M_A:0;
  if(pair&&st==3&&f>165)buttons=(f%18u<6u)?CU_CTR_SNES_M_A:0;
  if(pair&&st==7)buttons=CU_CTR_SNES_M_B|((f&32u)?CU_CTR_SNES_M_LEFT:CU_CTR_SNES_M_RIGHT);
  if(!pair&&st==7)buttons=CU_CTR_SNES_M_B;
  if(profile_mode){
   buttons=0;if(f>=60&&f<66)buttons=CU_CTR_SNES_M_A;
   if(st==3&&f>70)buttons=f%18<6?CU_CTR_SNES_M_A:0;
   if(st==7)buttons=CU_CTR_SNES_M_B|((f&64)?CU_CTR_SNES_M_LEFT:CU_CTR_SNES_M_RIGHT);
  }
  if(st==7&&!play_at)play_at=f;
  cu_ctr_setsnes(0,buttons);run_frame(&rows,&cyc);if(pair)cable_pump();
  c=cu_avr_get_state();st=word(c,BONE_STATE_ADDR);
  if(st!=last){printf("%s f=%u state=%u title=%u multiplayer=%u link=%u online=%u frame=%u race=%u rows=%u cycles=%u\n",argv[2],f,st,c->sram[BONE_TITLE_ADDR],c->sram[BONE_MULTI_ADDR],c->sram[BONE_LINK_ADDR],c->sram[BONE_ONLINE_ADDR],word(c,BONE_FRAME_ADDR),word(c,BONE_RACE_ADDR),rows,cyc);fflush(stdout);last=st;}
  if(f>60&&(rows!=262||cyc!=476840u)){bad_timing++;if(bad_timing<5)printf("bad timing f=%u rows=%u cycles=%u\n",f,rows,cyc);}
  if(f>20&&st==0)saw_title=1;if(st==1)saw_multi=1;
  if(st==2){saw_online=1;if(c->iors[CU_IO_UBRR0L]==61 && c->iors[CU_IO_UBRR0H]==0 && (c->iors[CU_IO_UCSR0A]&2))saw_uart=1;}
  unsigned tick=pair?word(c,BONE_FRAME_ADDR):word(c,BONE_RACE_ADDR);
  if(st==7&&canonical_ready&&!target_at){target_at=f;target_hash=canonical_hash;printf("%s target tick=%u world_hash=%08x observed_frame=%u\n",argv[2],BONE_TARGET_FRAME,target_hash,tick);}
  if(profile_mode&&target_at){printf("offline pacing: %u simulation ticks / %u video fields\n",word(c,BONE_RACE_ADDR),f-play_at);progress=1;break;}
  if(target_at&&f-target_at>120u){progress=1;break;}
  
  if(pair)usleep(1000);
 }
 printf("%s final_frame=%u final_race=%u\n",argv[2],word(cu_avr_get_state(),BONE_FRAME_ADDR),word(cu_avr_get_state(),BONE_RACE_ADDR));
 printf("%s RESULT title=%d multiplayer=%d online=%d uart57600=%d target=%d ticks=%u displays=%u bad_r1=%u bad_video_fields=%u hash=%08x\n",argv[2],saw_title,saw_multi,saw_online,saw_uart,progress,hook_ticks,hook_displays,hook_bad_r1,bad_timing,target_hash);
 return hook_bad_r1||bad_timing||((pair||profile_mode)?!progress:!(saw_title&&saw_multi&&saw_online&&saw_uart));
}
