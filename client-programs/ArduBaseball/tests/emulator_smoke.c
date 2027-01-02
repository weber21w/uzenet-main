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
#include <stdatomic.h>
#include <sys/mman.h>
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
static unsigned cable_drop_ready_acks,cable_drop_bytes,cable_dropped_acks;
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
  /* Fault injection is outside the AVR: discard complete READY_ACK packets.
   * The negotiated 0x5303 handshake has no other 0x60 control/data bytes here.
   */
  if(cable_drop_bytes){--cable_drop_bytes;return;}
  if(cable_drop_ready_acks && c==0x60){--cable_drop_ready_acks;++cable_dropped_acks;cable_drop_bytes=3;return;}
  if(cable_tx_n>=sizeof(cable_tx)){ fprintf(stderr,"tx overflow\n"); exit(3); }
  cable_tx[cable_tx_t]=c; cable_tx_t=(cable_tx_t+1)%sizeof(cable_tx); cable_tx_n++; cable_pump();
}
uint8 cu_esp_tcp_serial_read(void){ uint8 c=0; cable_pump(); if(cable_rx_n){ c=cable_rx[cable_rx_h]; cable_rx_h=(cable_rx_h+1)%sizeof(cable_rx); cable_rx_n--; } return c; }
auint cu_esp_tcp_serial_rx_bytes_ready(void){ cable_pump(); return cable_rx_n; }
void cu_esp_serial_midi_write(uint8 c){ (void)c; }
uint8 cu_esp_serial_midi_read(void){ return 0; }
auint cu_esp_serial_midi_rx_bytes_ready(void){ return 0; }
/* Wi-Fi, saved settings, microphone and mouse speed: CUzeBoxEX parts that the
 * module's binary protocol refers to, but these tests never use. */
auint cu_esp_set_baud_rate(auint baud){
  auint rate=(headless_esp.uart_double_speed?8u:16u)*baud; if(!rate) return 1;
  headless_esp.baud_rate=baud; headless_esp.uart_baud_bits_module=(28636360u+rate/2)/rate-1; return 0;
}
void cu_esp_uart_break(auint cycle){ (void)cycle; }
int cu_esp_at_build_id(uint32 *build){ *build=0; return 0; }
int cu_esp_un_f_set(uint16 mask){ headless_esp.un_rx_mask=mask; return 1; }
int cu_esp_unlink_start(void){ return 0; }
sint32 cu_esp_ap_start_join(cu_state_esp_t *es, const char *ssid, const char *pwd, const char *bssid){ (void)es;(void)ssid;(void)pwd;(void)bssid; return -1; }
void cu_esp_ap_disconnect(cu_state_esp_t *es, uint8 close_sockets){ (void)es;(void)close_sockets; }
void cu_esp_lan_on_cwmode_change(cu_state_esp_t *es){ (void)es; }
void cu_esp_wifi_join_cycles(uint8 boot, auint *connect_cycles, auint *gotip_cycles){ (void)boot; *connect_cycles=*gotip_cycles=0; }
void cu_esp_close_socket(uint32 sock){ (void)sock; }
void cu_esp_save_config(void){}
void cu_esp_tls_session_clear(void){}
boole cu_mic_is_disabled(void){ return TRUE; }
boole cu_mic_is_port_attached(auint port){ (void)port; return FALSE; }
void cu_mic_reset_sessions(void){}
void cu_mic_ubus_begin(auint port){ (void)port; }
boole cu_mic_ubus_on_byte(auint port, uint8 rx_byte){ (void)port;(void)rx_byte; return FALSE; }
auint cu_mic_ubus_peek_tx(auint port){ (void)port; return 0xFFu; }
sint32 cu_mouse_apply_speed(sint32 d, auint speed){ (void)speed; return d; }
auint cu_mouse_get_speed(void){ return 0; }
void cu_mouse_set_speed(auint speed){ (void)speed; }
auint cu_mouse_next_speed(auint speed){ return speed; }
auint cu_mouse_report_speed(auint speed){ return speed; }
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

/* Pair tests share a video-field clock, as the four-console fixture does.
 * Host scheduling must not let one emulated UART run fields ahead of its peer.
 * UART byte/frame timing inside each AVR remains fully cycle accurate.
 */
static _Atomic unsigned *cable_clock;
static unsigned cable_clock_seat;
static void cable_clock_finish(void){if(cable_clock)atomic_store(cable_clock+2+cable_clock_seat,1);}
static void cable_clock_begin(void){
 const char*path=getenv("SOCCER_CABLE_CLOCK");if(!path)return;
 cable_clock_seat=atoi(getenv("SOCCER_CABLE_CLOCK_SEAT"));
 int fd=open(path,O_RDWR);if(fd<0){perror("cable clock");exit(17);}
 cable_clock=mmap(NULL,4*sizeof(unsigned),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);close(fd);
 if(cable_clock==MAP_FAILED){perror("cable clock mmap");exit(17);}
 atexit(cable_clock_finish);
}
static void cable_clock_step(unsigned field){
 if(!cable_clock)return;
 unsigned peer=cable_clock_seat^1;
 atomic_store(cable_clock+cable_clock_seat,field+1);
 while(!atomic_load(cable_clock+2+peer) && atomic_load(cable_clock+peer)<field+1){cable_pump();usleep(100);}
}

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


#include "layout.h"
#include "profile.h"
static unsigned paint_hits[32768];
#include "colour_oracle.h"
#include <time.h>
static uint16_t word(cu_state_cpu_t*c,unsigned a){return c->sram[a]|((uint16_t)c->sram[a+1]<<8);}
static unsigned target=240,found=0,bad_r1=0,captured=0;
static uint8_t completed_buffer[BUFFER_SIZE],completed_grass[HEIGHT],completed_radar[186],completed_radar_mode;static uint32_t digest=0;
static uint32_t hash(uint32_t h,const uint8_t*p,unsigned n){while(n--)h=(h^*p++)*16777619u;return h;}
static uint32_t pacing_start,pacing_cycles,frame_start,worst_frame;
static unsigned min_sp=65535,track_stack,stress_mode,clipped_mode,visibility_mode,bad_transpose,lobby_captured;
static void putword(cu_state_cpu_t*c,unsigned a,unsigned v){c->sram[a]=v;c->sram[a+1]=v>>8;}
#include "celebration_probe.h"
static void scene(cu_state_cpu_t*c){
 c->sram[BASEBALL+BB_CLOSE]=0; /* The crowded field is the dense view. */
 int cx=(int16_t)word(c,ENG_ADDR+CAMERA),cy=(int16_t)word(c,ENG_ADDR+CAMERA+2);
 for(unsigned i=0;i<9;i++){
  putword(c,ENG_ADDR+PEOPLE+i*PERSON_SIZE+PERSON_X,cx+10+(i%5)*24);
  putword(c,ENG_ADDR+PEOPLE+i*PERSON_SIZE+PERSON_Y,cy+24+(i/5)*24);
 }
}

static unsigned painting,bad_tearing,row_x,colour_pixels,radar_phases[2],radar_pairs,paint_serial,last_scan_serial,last_scan_phase,last_scan_valid;
static uint32_t row_cycle;
static uint32_t paint_start,worst_paint,fore_cycles,worst_fore,last_cycle;
static unsigned last_i,last_pc;
static uint32_t cadence_cycle;
static unsigned cadence_tick,cadence_valid,cadence_total,cadence_missed,cadence_max;
static uint32_t present_cycle;
static unsigned present_tick,present_valid,present_total,present_missed,present_max;
static void report_metrics(void){
 for(unsigned i=0;i<sizeof(profile_functions)/sizeof(*profile_functions);i++){
  unsigned count=0;for(unsigned pc=profile_functions[i].at;pc<profile_functions[i].at+profile_functions[i].size;pc++)count+=paint_hits[pc];
  if(getenv("SOCCER_PROFILE") && count>300000)printf("PROFILE %s %u\n",profile_functions[i].name,count);
 }
 printf("METRICS %.2f fps, worst work %.2f ms, stack margin %u bytes\n",
 pacing_cycles?(target-20.0)*28636360.0/pacing_cycles:0,worst_frame*1000.0/28636360.0,min_sp-DATA_END);
 printf("CADENCE ticks=%u missed=%u longest=%u fields\n",cadence_total,cadence_missed,cadence_max);
 printf("DISPLAY CADENCE ticks=%u missed=%u longest=%u fields\n",present_total,present_missed,present_max);
 printf("RADAR phases=%u/%u unchanged-layer pairs=%u\n",radar_phases[0],radar_phases[1],radar_pairs);
 printf("COMPOSITORS calls=%u errors=%u\n",oracle_calls,oracle_errors);
 printf("COLOUR pixels=%u errors=%u torn=%u paint=%.2f ms\n",colour_pixels,bad_transpose,bad_tearing,worst_paint*1000.0/28636360.0);
 printf("CPU paint %.2f ms\n",worst_fore*1000.0/28636360.0);
}
static unsigned radar_colour(unsigned pixel,unsigned x,unsigned y,unsigned phase,const uint8_t*layer,unsigned mode){
 if(!mode || x<112 || y<49 || y>=79)return pixel;
 unsigned rx=x-112,ry=y-49,at=ry*6+(rx/8)*2,mask=128u>>(rx&7);
 unsigned ink=!!(layer[at]&mask)+2*!!(layer[at+1]&mask);
 return ink || mode==1 || ((rx+ry+phase)&1)?ink:pixel;
}
static void rgb(FILE*f,unsigned pixel,unsigned y){
 cu_state_cpu_t*c=cu_avr_get_state();
 unsigned value=pixel==1?(captured?completed_grass[y]:c->sram[GRASS+y]):c->sram[PALETTE+pixel];
 fputc((value&7)*255/7,f);fputc(((value>>3)&7)*255/7,f);fputc(((value>>6)&3)*255/3,f);
}
static void colour_snapshot(const char*path){
 FILE*f=fopen(path,"wb");if(!f)return;fprintf(f,"P6\n%u %u\n255\n",WIDTH*2,HEIGHT*2+7);
 cu_state_cpu_t*c=cu_avr_get_state();
 for(unsigned y=0;y<7;y++)for(unsigned x=0;x<WIDTH*2;x++){
  int hx=((int)x*11-152)/12;
  unsigned ink=(x*11>=152 && hx<224)?c->crom[HUD_FONT+c->sram[HUD+hx/8]*8+y]&(128u>>(hx&7)):0;
  for(unsigned ch=0;ch<3;ch++)fputc(ink?255:0,f);
 }
 const uint8_t*p=captured?completed_buffer:c->sram+BUFFER;
 for(unsigned line=0;line<HEIGHT*2;line++)for(unsigned xx=0;xx<WIDTH*2;xx++){
  unsigned y=line/2,x=xx/2;
  unsigned byte=y*(WIDTH/8)+x/8,mask=128u>>(x&7);
  unsigned pixel=!!(p[byte]&mask)+2*!!(p[BUFFER_SIZE/2+byte]&mask);
  pixel=radar_colour(pixel,x,y,c->sram[VSYNC],captured?completed_radar:c->sram+RADAR,captured?completed_radar_mode:c->sram[RADAR_MODE]);
  rgb(f,pixel,y);
 }
 fclose(f);
 if(captured){FILE*raw=fopen("radar-state.bin","wb");if(raw){fwrite(completed_buffer,1,BUFFER_SIZE,raw);fwrite(completed_grass,1,HEIGHT,raw);fwrite(completed_radar,1,186,raw);fwrite(c->sram+PALETTE,1,4,raw);fclose(raw);}}
}
static boole observe(auint pc){
 // CUzeBox cancels an execution hook with a sentinel address during reset.
 if(pc>=32768){oracle_active=0;painting=0;last_i=0;return FALSE;}
 cu_state_cpu_t*c=cu_avr_get_state();
 goal_probe(c,pc);
 graphics_oracle(c,pc);
 uint32_t cycle=cu_avr_getcycle();
 if(painting && last_i){fore_cycles+=cycle-last_cycle;paint_hits[last_pc]+=cycle-last_cycle;}
 last_i=c->iors[0x5f]&128;last_cycle=cycle;last_pc=pc;
 if(pc==PAINT_PC){
  paint_serial++;painting=1;fore_cycles=0;paint_start=cu_avr_getcycle();
  if(c->sram[ENG_ADDR+GAMESTATE]==1){
   unsigned tick=word(c,ENG_ADDR+FRAMECOUNT);
   if(tick==21)present_total=present_missed=present_max=0;
   if(tick>21 && present_valid && tick==present_tick+1){
    unsigned fields=(cycle-present_cycle+238420u)/476840u;
    present_total++;if(fields!=2)present_missed++;if(fields>present_max)present_max=fields;
   }
   present_cycle=cycle;present_tick=tick;present_valid=1;
  }else present_valid=0;
 }
 if(pc==SCAN_PC && c->sram[RADAR_MODE]==2){
  unsigned phase=c->sram[VSYNC]&1;
  if(last_scan_valid && paint_serial==last_scan_serial && phase!=last_scan_phase)radar_pairs++;
  last_scan_serial=paint_serial;last_scan_phase=phase;last_scan_valid=1;
 }
 if(pc==SCAN_PC && painting){bad_tearing++;if(bad_tearing<8)printf("TEAR tick=%u message=%u paint=%.2f\n",word(c,ENG_ADDR+FRAMECOUNT),word(c,ENG_ADDR+RENDERER+MESSAGE_COUNT),(cycle-paint_start)*1000.0/28636360.0);}
 if(pc==ROW_PC){row_x=0;row_cycle=cycle;}
 if(pc>=PIXEL_PC && pc<PIXEL_END_PC && c->crom[pc*2]==0x08 && c->crom[pc*2+1]==0xb8){
  if(cycle-row_cycle!=31+row_x*11){if(bad_transpose<3)fprintf(stderr,"Bitmap timing: x=%u got=%u expected=%u\n",row_x,cycle-row_cycle,31+row_x*11);bad_transpose++;}
  unsigned y=(c->iors[20]-7)>>1,byte=y*(WIDTH/8)+row_x/8,mask=128u>>(row_x&7);
  unsigned pixel=!!(c->sram[BUFFER+byte]&mask)+2*!!(c->sram[BUFFER+BUFFER_SIZE/2+byte]&mask);
  if(c->sram[RADAR_MODE]==2 && row_x>=112 && y>=49 && y<79)radar_phases[c->sram[VSYNC]&1]++;
  pixel=radar_colour(pixel,row_x,y,c->sram[VSYNC],c->sram+RADAR,c->sram[RADAR_MODE]);
  if(row_x>=WIDTH || y>=HEIGHT || c->iors[0]!=c->sram[PALETTE+pixel])bad_transpose++;
  row_x++;colour_pixels++;
 }
 if(pc>=HUD_PIXEL_PC && pc<HUD_PIXEL_END_PC && c->crom[pc*2]==0x48 && c->crom[pc*2+1]==0xb8){
  const unsigned offsets[8]={0,6,12,18,24,30,37,42};
  unsigned expected_cycle=107+(row_x/8)*48+offsets[row_x&7];
  if(cycle-row_cycle!=expected_cycle){if(bad_transpose<3)fprintf(stderr,"HUD timing: x=%u got=%u expected=%u\n",row_x,cycle-row_cycle,expected_cycle);bad_transpose++;}
  unsigned y=c->iors[20];
  unsigned ink=c->crom[HUD_FONT+c->sram[HUD+row_x/8]*8+y]&(128u>>(row_x&7));
  if(row_x>=224 || y>=7 || c->iors[4]!=(ink?255:0))bad_transpose++;
  row_x++;colour_pixels++;
 }
 if(pc==DISPLAY_PC && painting){uint32_t elapsed=cu_avr_getcycle()-paint_start;if(elapsed>worst_paint)worst_paint=elapsed;if(fore_cycles>worst_fore)worst_fore=fore_cycles;painting=0;}
 if(c->sram[ENG_ADDR+GAMESTATE]==1)track_stack=1;
 if(track_stack){unsigned sp=c->iors[CU_IO_SPL]|((unsigned)c->iors[CU_IO_SPH]<<8);if(sp<min_sp)min_sp=sp;}
 if(pc==UPDATE_PC && c->sram[ENG_ADDR+GAMESTATE]!=1)cadence_valid=0;
 if(pc==UPDATE_PC && c->sram[ENG_ADDR+GAMESTATE]==1){
  unsigned tick=word(c,ENG_ADDR+FRAMECOUNT);
  if(tick==20 && target!=65535)cadence_total=cadence_missed=cadence_max=0;
  if(tick>20 && cadence_valid && tick==cadence_tick+1){
   unsigned fields=(cycle-cadence_cycle+238420u)/476840u;
   cadence_total++;if(fields!=2)cadence_missed++;if(fields>cadence_max)cadence_max=fields;
  }
  cadence_cycle=cycle;cadence_tick=tick;cadence_valid=1;
  frame_start=cu_avr_getcycle();
  if(word(c,ENG_ADDR+FRAMECOUNT)==20)pacing_start=frame_start;
  if(word(c,ENG_ADDR+FRAMECOUNT)==target)pacing_cycles=frame_start-pacing_start;
 }
 
 if(pc==DRAW_PC && stress_mode && c->sram[ENG_ADDR+GAMESTATE]==1)scene(c);
 if(pc==COMPLETE_PC && frame_start){
  uint32_t elapsed=cu_avr_getcycle()-frame_start;if(elapsed>worst_frame)worst_frame=elapsed;frame_start=0;}
 if(pc==DISPLAY_PC && c->sram[ENG_ADDR+GAMESTATE]==2 && !lobby_captured){colour_snapshot("lobby.ppm");lobby_captured=1;}
 if(pc==UPDATE_PC || pc==DISPLAY_PC){if(c->iors[1])bad_r1++;}
 if(pc==DISPLAY_PC && found && !captured){memcpy(completed_buffer,c->sram+BUFFER,BUFFER_SIZE);memcpy(completed_grass,c->sram+GRASS,HEIGHT);memcpy(completed_radar,c->sram+RADAR,186);completed_radar_mode=c->sram[RADAR_MODE];captured=1;}
 if(pc==UPDATE_PC && c->sram[ENG_ADDR+GAMESTATE]==1 && word(c,ENG_ADDR+FRAMECOUNT)==target && !found){
  digest=hash(2166136261u,c->sram+ENG_ADDR,RENDERER);
  digest=hash(digest,c->sram+ENG_ADDR+RENDERER,MENU-RENDERER);
  digest=hash(digest,c->sram+ENG_ADDR+PEOPLE,ENG_ADDR_SIZE-PEOPLE);found=1;
  digest=hash(digest,c->sram+QUEUED_ACTIONS,8);digest=hash(digest,c->sram+BASEBALL,BASEBALL_SIZE);
 }
 return FALSE;
}
static void snapshot(const char*path){colour_snapshot(path);}

int main(int argc,char**argv){
 if(argc<3)return 2;clipped_mode=!strcmp(argv[2],"clipped");stress_mode=!strcmp(argv[2],"stress")||clipped_mode;visibility_mode=!strcmp(argv[2],"visibility");int pair=argc>3&&strcmp(argv[2],"soak"),host=!strcmp(argv[2],"server");
 goal_probe_enabled=0;
 if(pair){cable_fd=open_cable(argv[2],0);if(cable_fd<0)return 2;}else cable_closed=1;
 if(pair){
  const char*drop=getenv("SOCCER_CABLE_DROP_READY_ACK");cable_drop_ready_acks=drop?atoi(drop):0;
  cable_clock_begin();
 }
 if(!load_hex(argv[1]))return 2;
 memset(&headless_esp,0,sizeof headless_esp);headless_esp.serial_route=CU_ESP_SERIAL_TCP_SERIAL;headless_esp.uart_profile=CU_UART_PROFILE_FAST;
 memset(cu_avr_get_state()->eepr,255,2048);
 cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();cu_avr_set_execution_hook(observe);
 struct timespec deadline;clock_gettime(CLOCK_MONOTONIC,&deadline);
 if(!strcmp(argv[2],"soak")){ // Long random solo play: deepest stack and cadence through every rule.
  unsigned fields=argc>3?atoi(argv[3]):18000,seed=1,buttons=0,pitches=0,plays=0,phase=0,games=0,state=0,rows;uint32_t cycles;target=65535;
  for(unsigned f=0;f<fields;f++){
   cu_state_cpu_t*c=cu_avr_get_state();
   if(f%6==0){seed=seed*1103515245u+12345u;unsigned r=seed>>16;buttons=0;
    if(c->sram[ENG_ADDR+GAMESTATE]==1){static const unsigned b[8]={CU_CTR_SNES_M_B,CU_CTR_SNES_M_X,CU_CTR_SNES_M_Y,CU_CTR_SNES_M_A,CU_CTR_SNES_M_A,CU_CTR_SNES_M_RSH,0,0};
     static const unsigned d[8]={CU_CTR_SNES_M_UP,CU_CTR_SNES_M_DOWN,CU_CTR_SNES_M_LEFT,CU_CTR_SNES_M_RIGHT,0,0,0,0};buttons=b[r&7]|d[r>>3&7];}
    else if(f>=60&&f%240<66&&f%240>=60)buttons=CU_CTR_SNES_M_B;}
   cu_ctr_setsnes(0,buttons);run_frame(&rows,&cycles);
   unsigned p=c->sram[BASEBALL+BB_PHASE],g=c->sram[ENG_ADDR+GAMESTATE];
   if(g==1){if(p!=phase){pitches+=p==1;plays+=p==2;}phase=p;}
   if(g==3&&state!=3)games++;state=g;
   if(f>60&&(rows!=262||cycles!=476840u)){fprintf(stderr,"soak timing field=%u\n",f);return 9;}
  }
  report_metrics();printf("PASS soak fields=%u pitches=%u plays=%u games finished=%u bad_r1=%u\n",fields,pitches,plays,games,bad_r1);
  return bad_r1||oracle_errors||bad_tearing||min_sp<DATA_END+128||!plays||cadence_missed||present_missed;
 }
 unsigned bad=0,last=255,restart_at=0;uint32_t first_digest=0;int played=0,restart=!strcmp(argv[2],"restart");
 for(unsigned f=0;f<4000;f++){
  cu_state_cpu_t*c=cu_avr_get_state();unsigned state=c->sram[ENG_ADDR+GAMESTATE];auint buttons=0;unsigned rows;uint32_t cycles;
  if(pair){
   if((f>=60&&f<66)||(f>=80&&f<86))buttons=CU_CTR_SNES_M_DOWN;
   if(f>=100&&f<106)buttons=CU_CTR_SNES_M_B;
   if(!host&&f>=120&&f<126)buttons=CU_CTR_SNES_M_DOWN;
   if(f>=140&&f<146)buttons=CU_CTR_SNES_M_B;
  }else if(f>=60&&f<66)buttons=CU_CTR_SNES_M_B;
  if(state==2) {
   unsigned tick=word(c,ENG_ADDR+FRAMECOUNT);
   (void)tick;
   if(host && !c->sram[ENG_ADDR+CONFIGURED]) {
    const uint8_t settings[5]={1,1,3,2,3};memcpy(c->sram+ENG_ADDR+SETTINGS,settings,5);
   }
   buttons=c->sram[ENG_ADDR+CONFIGURED] && !(c->sram[ENG_ADDR+READY]&(host?1:2)) && f%30<6?CU_CTR_SNES_M_B:0;
  }
  if(state==1) {
   unsigned tick=word(c,ENG_ADDR+FRAMECOUNT);
   buttons=CU_CTR_SNES_M_B|CU_CTR_SNES_M_UP;
   if(restart)buttons=CU_CTR_SNES_M_B; // Identical inputs each time: they feed the random state.
   if(pair && tick%120>=30 && tick%120<40)buttons=CU_CTR_SNES_M_LSH|CU_CTR_SNES_M_Y|CU_CTR_SNES_M_UP;
  }
  if(restart_at){unsigned elapsed=f-restart_at;
   if(elapsed<6)buttons=CU_CTR_SNES_M_START|CU_CTR_SNES_M_SELECT;
   else if(elapsed<14)buttons=0;
   else if(elapsed<20)buttons=CU_CTR_SNES_M_B;
  }
  if(pair && state==1)buttons=goal_buttons(c,buttons,host?0:1);
  cu_ctr_setsnes(0,buttons);run_frame(&rows,&cycles);if(pair)cable_pump();
  c=cu_avr_get_state();state=c->sram[ENG_ADDR+GAMESTATE];
  if(state!=last || (pair && !(f%240))){printf("state=%u field=%u mode=%u connecting=%u tick=%u\n",state,f,word(c,PLATFORM+MODE),c->sram[PLATFORM+CONNECTING],word(c,ENG_ADDR+FRAMECOUNT));fflush(stdout);last=state;}
  if(f>60&&(rows!=262||cycles!=476840u)){bad++;if(bad<4)printf("timing field=%u rows=%u cycles=%u\n",f,rows,cycles);}
  if(pair && f>700 && state==0 && !played){
   fprintf(stderr,"Cable lobby returned to menu before kickoff: dropped_acks=%u\n",cable_dropped_acks);return 18;
  }
  if(state==1)played=1;
  if(f==50)snapshot("menu.ppm");
  if(captured && restart && !restart_at){
   first_digest=digest;restart_at=f;found=captured=0;continue;
  }
  if(captured){goal_probe_finish(c);if(restart && digest!=first_digest){fprintf(stderr,"Restart changed initial state %08x != %08x\n",digest,first_digest);return 8;}
   if(pair && (cable_drop_ready_acks || cable_drop_bytes)){fprintf(stderr,"Cable fault injection was not fully exercised\n");return 19;}
   if(pair && cable_dropped_acks)printf("CABLE FAULT recovered %u lost READY_ACK packets\n",cable_dropped_acks);
   snapshot(clipped_mode?"clipped.ppm":stress_mode?"stress.ppm":visibility_mode?"visibility.ppm":"match.ppm");report_metrics();printf("PASS %s tick=%u hash=%08x bad_r1=%u bad_video=%u\n",argv[2],target,digest,bad_r1,bad);return !played||bad_r1||bad||bad_transpose||bad_tearing||oracle_errors||min_sp<DATA_END+128||cadence_missed||present_missed;}
  if(pair){
   cable_clock_step(f);
   deadline.tv_nsec+=16666667;if(deadline.tv_nsec>=1000000000){deadline.tv_sec++;deadline.tv_nsec-=1000000000;}
   clock_nanosleep(CLOCK_MONOTONIC,TIMER_ABSTIME,&deadline,0);
  }
 }
 fprintf(stderr,"Timed out pc=%x\n",cu_avr_get_state()->pc);
 for(unsigned i=0;i<24;i++)fprintf(stderr,"%02x ",cu_avr_get_state()->sram[PLATFORM+i]);fprintf(stderr,"\n");return 6;
}
