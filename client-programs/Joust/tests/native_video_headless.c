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
#include "cu_spir.h"
/* Recent emulator debug hooks are inactive in this isolated scanout fixture. */
boole diagnostics_gate=FALSE;
void diagnostics_event(unsigned k,unsigned d){(void)k;(void)d;}
void diagnostics_instruction(unsigned p){(void)p;}
void diagnostics_spi_complete(void){}
void diagnostics_spi_read(void){}
void diagnostics_sync(unsigned c){(void)c;}
void diagnostics_input(unsigned p,unsigned s,uint64_t v,unsigned n){(void)p;(void)s;(void)v;(void)n;}
void diagnostics_machine_changed(void){}
void diagnostics_peripheral_reset(void){}
boole diagnostics_pending(void){return FALSE;}
void cu_spir_set_access_hook(cu_spir_access_hook_t hook){(void)hook;}
boole ginput_gameplay_controller_buttons(auint slot,auint *buttons){(void)slot;(void)buttons;return FALSE;}

static cu_state_esp_t headless_esp;
cu_state_esp_t* cu_esp_get_state(void){ return &headless_esp; }
void cu_esp_reset_pin(uint8 state, auint cycle){ (void)state; (void)cycle; }
auint cu_gun_build_packet(sint32 wx, sint32 wy, auint trigger_down, auint* light_out){ (void)wx;(void)wy;(void)trigger_down; if(light_out)*light_out=0; return 0; }
sint32 cu_esp_host_serial_start(void){ return -1; }
void cu_esp_host_serial_end(void){}
void cu_esp_host_serial_write(uint8 c){ (void)c; }
uint8 cu_esp_host_serial_read(void){ return 0; }
auint cu_esp_host_serial_rx_bytes_ready(void){ return 0; }
sint32 cu_esp_tcp_serial_start(void){ return 0; }
void cu_esp_tcp_serial_end(void){}
void cu_esp_tcp_serial_write(uint8 c){(void)c;}
uint8 cu_esp_tcp_serial_read(void){return 0;}
auint cu_esp_tcp_serial_rx_bytes_ready(void){return 0;}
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

auint ginput_host_get_controller_buttons(auint i){ (void)i; return 0; }
auint ginput_host_get_keyboard_buttons(void){ return 0; }
auint ginput_host_get_mouse_buttons(void){ return 0; }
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



#include "native_symbols.h"
#include "video_config.h"
#ifndef NATIVE_STACK_GUARD
#define NATIVE_STACK_GUARD 48u
#endif
#include "joust7800_ram_layout.h"
#include "joust7800_consts.h"
#undef CTRL
#include "joust7800_ram.h"
void cu_debug_timing_reset(void){}
static uint8 saved_ram[JOUST_COMPACT_RAM_BYTES];
static unsigned stress_views;
static unsigned render_views;
static unsigned landing_target,landing_checks,landing_misses;
static uint8 frame_background[20*((NATIVE_SCREEN_LINES+7)/8)];
static uint8 frame_sram[4096];
static void write_game(unsigned address,uint8 value){
#if JOUST_NATIVE_COMPACT_HUD
  if(address>=HudDisplayStringBuffer && address<HudDisplayStringBuffer+24){
    unsigned i=address-HudDisplayStringBuffer,shift=4*(i&1);
    uint8 *p=&cu_avr_get_state()->sram[(NATIVE_RAM+JOUST_NATIVE_HUD_OFFSET+i/2)&4095];
    unsigned v=value>=12?value-11:value;
    *p=(*p&~(15<<shift))|(v<<shift);return;
  }
#endif
#if JOUST_PACKED_BIRD_FLAGS
  uint8 code=JoustPackedLocation(address);
  if(code!=255){
#ifdef JOUST_NATIVE_COMPACT_WAVE_FLAGS
    if(code<8){
      uint8 *p=&cu_avr_get_state()->sram[(NATIVE_RAM+JOUST_WAVE_FLAGS_OFFSET)&4095];
      *p=(*p&~(1u<<code))|((value&1u)<<code);return;
    }
#endif
#ifdef JOUST_NATIVE_COMPACT_FOOT_INDEX
    if(code>=175 && code<185){
      uint8 *p=&cu_avr_get_state()->sram[(NATIVE_RAM+JOUST_PACKED_FLAGS_OFFSET+(code&31))&4095];
      *p=(*p&31u)|((value&7u)<<5);return;
    }
#endif
    static const uint8 shifts[5]={0,1,2,3,5};
    unsigned type=(code>>5)-1,shift=shifts[type],mask=type<3?1:3;
    uint8 *p=&cu_avr_get_state()->sram[(NATIVE_RAM+JOUST_PACKED_FLAGS_OFFSET+(code&31))&4095];
    unsigned encoded=value==255?3:value;
    *p=(*p&~(mask<<shift))|((encoded&mask)<<shift);return;
  }
#endif
#define MAP(start,len,offset) if(address >= start && address < start+len){cu_avr_get_state()->sram[(NATIVE_RAM+offset+address-start)&4095]=value;return;}
  JOUST_COMPACT_RAM_REGIONS(MAP)
#undef MAP
  abort();
}
static uint8 read_game(unsigned address){
#if JOUST_NATIVE_COMPACT_HUD
  if(address>=HudDisplayStringBuffer && address<HudDisplayStringBuffer+24){
    unsigned i=address-HudDisplayStringBuffer;
    uint8 v=(cu_avr_get_state()->sram[(NATIVE_RAM+JOUST_NATIVE_HUD_OFFSET+i/2)&4095]>>(4*(i&1)))&15;
    return i>=13 && v?v+11:v;
  }
#endif
#if JOUST_PACKED_BIRD_FLAGS
  uint8 code=JoustPackedLocation(address);
  if(code!=255){
#ifdef JOUST_NATIVE_COMPACT_WAVE_FLAGS
    if(code<8)return (cu_avr_get_state()->sram[(NATIVE_RAM+JOUST_WAVE_FLAGS_OFFSET)&4095]>>code)&1u;
#endif
#ifdef JOUST_NATIVE_COMPACT_FOOT_INDEX
    if(code>=175 && code<185)return (cu_avr_get_state()->sram[(NATIVE_RAM+JOUST_PACKED_FLAGS_OFFSET+(code&31))&4095]>>5)&7u;
#endif
    static const uint8 shifts[5]={0,1,2,3,5};
    unsigned type=(code>>5)-1,mask=type<3?1:3;
    unsigned value=(cu_avr_get_state()->sram[(NATIVE_RAM+JOUST_PACKED_FLAGS_OFFSET+(code&31))&4095]>>shifts[type])&mask;
    return type>=3 && value==3?255:value;
  }
#endif
#define MAP(start,len,offset) if(address >= start && address < start+len)return cu_avr_get_state()->sram[(NATIVE_RAM+offset+address-start)&4095];
  JOUST_COMPACT_RAM_REGIONS(MAP)
#undef MAP
  abort();
}
static const uint8 landing_tops[8]={128,112,112,104,64,56,56,176};
static void setup_landing(unsigned phase){
  static const uint8 centers[8]={101,184,42,153,97,33,178,112};
  for(unsigned j=0;j<sizeof(saved_ram);j++)saved_ram[j]=cu_avr_get_state()->sram[(NATIVE_RAM+j)&4095];
  landing_target=phase%8;
  for(unsigned i=0;i<25;i++)write_game(GameObjectState+i,State_Dead);
  write_game(GameObjectState,State_Normal);write_game(GameObjectAlive,1);
  /* The 7800 update checks contact before applying this tick's movement. */
  write_game(GameObjectXCoordHi,centers[landing_target]);write_game(GameObjectYCoordHi,landing_tops[landing_target]-15);
  write_game(GameObjectXCoordLo,0);write_game(GameObjectYCoordLo,0);
  write_game(GameObjectInAir,1);write_game(GameObjectYVelocityHi,1);write_game(GameObjectYVelocityLo,0);
  write_game(GameObjectXVelocity,0);write_game(GameObjectSkidDirection,0);write_game(GameObjectPlatformSkipState,0);
  write_game(GameObjectDirection,Direction_Right);write_game(ObjectBirdLevelAndType,3);
  write_game(PlatformPresentBitmask,landing_target<7?0x40>>landing_target:0);write_game(BridgeBurningWidth,32);
  write_game(EnemyBirdCount,1);write_game(EggsPresentCount,0);
  /* Exercise a real update rather than the original every-other-tick gate. */
  write_game(GamePacingTimer,(uint8)(read_game(TimerLo)-2));
  stress_views++;
}
static void check_landing(void){
  landing_checks++;
  if(read_game(GameObjectInAir) || read_game(GameObjectYCoordHi)!=landing_tops[landing_target]-16){
    if(landing_misses<4)fprintf(stderr,"landing target=%u air=%u y=%u expected=%u\n",landing_target,read_game(GameObjectInAir),read_game(GameObjectYCoordHi),landing_tops[landing_target]-16);
    landing_misses++;
  }
}
static void stress_view(unsigned phase,unsigned kind){
  if(kind==11){cu_avr_get_state()->sram[NATIVE_MENU]=3;cu_avr_get_state()->sram[NATIVE_OPTION]=(phase&8)?128:0;}
  unsigned dense=kind==2 || kind==3,large=kind==4;
  for(unsigned j=0;j<sizeof(saved_ram);j++)saved_ram[j]=cu_avr_get_state()->sram[(NATIVE_RAM+j)&4095];
  for(unsigned i=0;i<25;i++){
    write_game(0xD0+i,large?(i<2?State_Normal:i<10?State_Dead:i<13?PterryState_Normal:0):i<10?State_Normal:i<13?PterryState_Normal:EggState_Egg);
    write_game(0x154+i,(dense?55+i%2:20+(i%5)*27)+phase%8);
    write_game(0x16D+i,(dense?65+i%3:45+(i/5)*27)+(kind==3?(phase/8)%8:phase%8));write_game(0x2360+i,phase%4);
    write_game(0x233A+i,(phase&1)?1:255);
    if(kind==5){
      write_game(0x2259+i,i<2?3:i%3);write_game(0x2272+i,1);
      write_game(0x22BD+i,0);write_game(0x228B+i,0);write_game(0x22A4+i,0);
    }
  }
  for(unsigned i=0;i<10;i++)write_game(0xF3+i,1);
  for(unsigned i=0;i<12;i++)write_game(0xDD+i,large?EggState_None:EggState_Egg);
  if(kind==5){
    write_game(0x72,12);write_game(0x73,8);
    write_game(GamePacingTimer,(uint8)(read_game(TimerLo)-2));
  }
  if(kind==12){
    for(unsigned i=0;i<25;i++)write_game(GameObjectState+i,State_Dead);
    for(unsigned i=0;i<10;i++){
      write_game(GameObjectState+i,i<3 || (phase&16)?State_Normal:State_Dead);
      write_game(GameObjectAlive+i,i<3);
      write_game(GameObjectXCoordHi+i,48+(i%3)*40);write_game(GameObjectYCoordHi+i,80+(i/3)*24);
    }
    write_game(PlatformPresentBitmask,0x7F);write_game(BridgeBurningWidth,60);
    write_game(ESRoutineIndex+7,(phase&32)?0:0xF8);
    write_game(LeftTopFlameGfxLo,0x20+2*(phase%14));write_game(LeftTopFlameGfxLo+3,16);
    write_game(RightTopFlameGfxLo,0x20+2*(phase%14));write_game(RightTopFlameGfxLo+3,136);
    write_game(TrollState,1);write_game(TrollXCoord,112);write_game(TrollYCoord,168);
    write_game(P0DeathState,1);
    for(unsigned i=0;i<12;i++){
      write_game(ScorePopup_ActiveTimerBase+i,5);write_game(ScorePopup_XCoordBase+i,8+i*12);
      write_game(ScorePopup_ZoneIndexBase+i,8+i%8);
    }
  }
  if(kind==14){
    static const unsigned xs[4]={0x5e,0x29,0x9d,0x5b},ys[4]={0xa7,0x67,0x5f,0x37};
    for(unsigned i=0;i<25;i++)write_game(GameObjectState+i,i<10?State_Normal:State_Dead);
    for(unsigned i=0;i<10;i++){
      write_game(GameObjectAlive+i,1);write_game(GameObjectInAir+i,1);
      write_game(GameObjectXCoordHi+i,40+(i%5)*27+phase%8);
      write_game(GameObjectYCoordHi+i,56+(i/5)*56+(phase/8)%8);
      write_game(ObjectBirdLevelAndType+i,i<2?i:i%3);
    }
    unsigned pad=(phase/8)%4;
    write_game(GameObjectState,State_Invincible);write_game(GameObjectInAir,0);
    write_game(GameObjectSpawnPlatformIndex,pad);write_game(GameObjectXCoordHi,xs[pad]);
    write_game(GameObjectYCoordHi,ys[pad]-(phase&7));
    static const unsigned pads[4]={0x1f60,0x1c8a,0x1c34,0x1a71};
    write_game(PlatformPresentBitmask,127);
    write_game(pads[pad],0xb6);write_game(pads[pad]+1,0x7c);
    static const unsigned inks[4]={0x0d,0x1e,0x15,0x0d};
    write_game(P5C2_Ram,inks[(phase/8)%4]);
    write_game(BirdObjectPaletteAndWidth,0xbe);write_game(RiderObjectPaletteAndWidth,(phase&32)?0xbe:0x7e);
  }
  if(kind==10){
    static const unsigned pads[4]={0x1F60,0x1C8A,0x1C34,0x1A71};
    write_game(PlatformPresentBitmask,0x7F);
    for(unsigned p=0;p<4;p++){
      unsigned state=(phase/8+p)%4;
      write_game(pads[p],state==1?0xB6:0xBA);
      write_game(pads[p]+1,state==0?0x5C:state==3?0x9C:0x7C);
    }
    /* Keep both protected players visible through every alignment, direction
     * and palette phase, alternating sparse and crowded backgrounds. */
    for(unsigned i=0;i<2;i++){
      write_game(GameObjectState+i,State_Invincible);write_game(GameObjectInAir+i,0);
      write_game(GameObjectXCoordHi+i,(phase&64)?26+phase%8:45+i*70+phase%8);write_game(GameObjectYCoordHi+i,80+(phase/8)%8);
      static const unsigned inks[2][4]={{0x0d,0x1e,0x15,0x0d},{0x0d,0xbc,0x0d,0x0d}};
      unsigned ink=inks[i][(phase/8)%4];
#if !JOUST_NATIVE_COMPACT_HUD
      write_game(P5C1_Ram+i*3,ink);
#endif
      write_game(P5C2_Ram+i*3,((phase/8)%4)==2?(i?0x1c:0xa9):ink);
      write_game(BirdObjectPaletteAndWidth+i,i?0xde:0xbe);
      write_game(RiderObjectPaletteAndWidth+i,(phase&32)?(i?0xde:0xbe):0x7e);
      write_game(BirdInvulnerable+i,1);
    }
    if(!(phase&16))for(unsigned i=2;i<25;i++)write_game(GameObjectState+i,State_Dead);
    /* Real respawn pads: all seven rising offsets, both facings, all inks.
     * Keep the old off-pad alignment stress on alternating phases. */
    if(!(phase&32)){
      static const unsigned xs[4]={0x5e,0x29,0x9d,0x5b},ys[4]={0xa7,0x67,0x5f,0x37};
      for(unsigned i=0;i<3;i++){
        unsigned pad=(phase/8+i)%4;
        write_game(GameObjectState+i,State_Invincible);write_game(GameObjectAlive+i,1);
        write_game(GameObjectInAir+i,0);write_game(GameObjectSpawnPlatformIndex+i,pad);
        write_game(GameObjectXCoordHi+i,xs[pad]);write_game(GameObjectYCoordHi+i,ys[pad]-(phase&7));
      }
    }
  }
  if(kind==7){
    static const unsigned levels[6]={LeftLavaLevelWave1,RightLavaLevelWave1,LeftLavaLevelWave2,RightLavaLevelWave2,LeftLavaLevelWave3,RightLavaLevelWave3};
    for(unsigned i=0;i<6;i++){
      write_game(levels[i],0xAF-phase%8);write_game(levels[i]+1,i&1?124:255);
      write_game(PlatformDissolveAnimationFlag0+i,1+phase%7);
      write_game(PlatformDissolveAnimationXCoord0+i,30+i*17);
      write_game(PlatformDissolveAnimationYCoord0+i,60+phase%32);
    }
    for(unsigned i=0;i<3;i++){unsigned a=i?0x1FC9+(i-1)*4:0x1FB2;write_game(a,0xBE + i*2+(phase&1));write_game(a+3,10+i*45+phase%8);}
    write_game(BridgeBurningWidth,32+phase%48);
    write_game(ESRoutineIndex+7,(phase&32)?0:0xF8);
    write_game(BridgeLeftGfxByte2,(253+phase%31)&255);
    write_game(BridgeRightGfxByte2,130-phase%31);
    write_game(LeftTopFlameGfxLo,0x20+2*(phase%14));write_game(LeftTopFlameGfxLo+3,phase%8?phase%48:255);
    write_game(RightTopFlameGfxLo,0x20+2*((phase+7)%14));write_game(RightTopFlameGfxLo+3,130-phase%31);
    write_game(PlatformPresentBitmask,0x38);
    write_game(ESRoutineIndex+14,0x1C+phase%8);write_game(Platform4XCoordinate,0x2e - (phase&1));write_game(SpawnPoint4XCoordinate,0x38-(phase&1));
    write_game(ESRoutineIndex+15,0x2D+phase%8);write_game(Platform5XCoordinate,(0-(phase&1))&255);write_game(Platform6XCoordinate,0x88+(phase&1));
    write_game(ESRoutineIndex+16,0x3E + phase%8);write_game(Platform0XCoordinate,0x37-(phase&1));
    write_game(TrollState,1);write_game(TrollXCoord,112);write_game(TrollYCoord,168);write_game(TrollGfxOffset,phase%8);
    /* Alternate sparse effects scenes with the crowded hazard stress case,
     * so late-priority troll and particle art also reach the compositor. */
    if((phase&31)<16){
      for(unsigned i=2;i<25;i++)write_game(GameObjectState+i,State_Dead);
      for(unsigned i=3;i<6;i++)write_game(PlatformDissolveAnimationFlag0+i,0);
    }
  }
  if(kind==8 || kind==9){
    for(unsigned i=0;i<25;i++)write_game(GameObjectState+i,i<10?State_Normal:State_Dead);
    for(unsigned i=0;i<10;i++){
      write_game(GameObjectXCoordHi+i,44+(i%5)*27+phase%8);
      write_game(GameObjectYCoordHi+i,56+(i/5)*56+(phase/8)%8);
      write_game(GameObjectInAir+i,kind==8);
      write_game(GameObjectAnimationFrame+i,(phase/64)%3);
      write_game(GameObjectFootstepAnimIndex+i,(phase/64)%5);
      write_game(GameObjectDirection+i,((phase/(kind==8?192:320))&1)?255:1);
      write_game(ObjectBirdLevelAndType+i,i<2?3:i%3);
    }
    write_game(BridgeBurningWidth,0);write_game(TrollState,0);write_game(P0DeathState,0);write_game(P1DeathState,0);
    for(unsigned i=0;i<6;i++)write_game(PlatformDissolveAnimationFlag0+i,0);
  }
  if(kind==13){
    /* Sparse, separated eggs maximize distinct destination cells per source
     * image. Keep real player birds and normal admission/replay enabled. */
    for(unsigned i=0;i<25;i++)write_game(GameObjectState+i,State_Dead);
    for(unsigned i=0;i<2;i++){
      write_game(GameObjectState+i,State_Normal);write_game(GameObjectAlive+i,1);
      write_game(GameObjectInAir+i,1);write_game(GameObjectAnimationFrame+i,(phase/64)%3);
      write_game(GameObjectDirection+i,(phase/192)&1?1:255);
      write_game(GameObjectXCoordHi+i,40+i*80+phase%8);
      write_game(GameObjectYCoordHi+i,40+(phase/8)%8);
    }
    /* A third separated bird supplies additional sprite-only coverage for
     * pools beyond sixty tiles; retain real admission and compositor limits. */
    write_game(GameObjectState+2,State_Normal);write_game(GameObjectAlive+2,1);
    write_game(GameObjectInAir+2,1);write_game(GameObjectDirection+2,1);
    write_game(GameObjectXCoordHi+2,80);write_game(GameObjectYCoordHi+2,148);
    for(unsigned i=0;i<12;i++){
      write_game(EggStateBase+i,EggState_Egg);
      write_game(EggX+i,36+(i%6)*24+phase%8);
      write_game(EggY+i,79+(i/6)*40+(phase/8)%8);
      write_game(ObjectWiggleAnimation+13+i,0);
    }
    write_game(BridgeBurningWidth,0);write_game(ESRoutineIndex+7,0);
    write_game(TrollState,0);write_game(P0DeathState,0);write_game(P1DeathState,0);
    for(unsigned i=0;i<6;i++)write_game(PlatformDissolveAnimationFlag0+i,0);
    for(unsigned i=0;i<12;i++)write_game(ScorePopup_ActiveTimerBase+i,0);
  }
  stress_views++;
}
int main(int argc,char **argv){
  if(argc<3 || !load_hex(argv[1])) return 2;
  if(argc>3 && (!strcmp(argv[3],"span") || !strcmp(argv[3],"sfx") || !strcmp(argv[3],"font") || !strcmp(argv[3],"critical"))){
    unsigned result_address=strtoul(argv[2],NULL,0)&4095;
    cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();
    unsigned marker_address=argc>5?(strtoul(argv[5],NULL,0)&4095):0,marker_phase=0;
    uint32_t marker_begin[2]={0,0},marker_max[2]={0,0};
    uint64_t marker_total[2]={0,0};unsigned marker_count[2]={0,0};
    if(marker_address){
      if(!cu_avr_memory_trace_built())return 2;
      cu_avr_memory_trace_enable(TRUE);
      cu_avr_watchpoint_set(0,TRUE,CU_AVR_WATCH_REGION_SRAM,CU_AVR_WATCH_WRITE,marker_address,marker_address);
    }
    while(cu_avr_getcycle()<1200000000u){
      cu_avr_run();unsigned result=cu_avr_get_state()->sram[result_address];
      if(marker_address){
        for(unsigned n=0;n<cu_avr_memory_trace_count();n++){
          cu_avr_memtrace_event_t e;cu_avr_memory_trace_get(cu_avr_memory_trace_first_seq()+n,&e);

          if(e.region==CU_AVR_WATCH_REGION_SRAM && e.addr==marker_address && (e.flags&CU_AVR_WATCH_WRITE)){
            if(!e.value && !marker_phase && !marker_count[0] && !marker_count[1])continue; /* startup BSS */
            if(e.value!=marker_phase+1){fprintf(stderr,"Critical marker sequence mismatch\n");return 1;}
            unsigned kind=marker_phase/2;
            if(!(marker_phase&1))marker_begin[kind]=e.abs_cycle;
            else{
              uint32_t elapsed=e.abs_cycle-marker_begin[kind];
              marker_total[kind]+=elapsed;marker_count[kind]++;
              if(elapsed>marker_max[kind])marker_max[kind]=elapsed;
            }
            marker_phase=(marker_phase+1)&3;
          }
        }
        cu_avr_memory_trace_clear();
        auint slot,region,access,addr,value,pc;
        cu_avr_watchpoint_get_last(TRUE,&slot,&region,&access,&addr,&value,&pc);
      }
      if(result==0xa5){
        if(argc>4){FILE *dump=fopen(argv[4],"wb");if(!dump)return 2;fwrite(cu_avr_get_state()->sram,1,4096,dump);fclose(dump);}
        if(marker_address){
          if(marker_phase || marker_count[0]!=marker_count[1])return 1;
          printf("AVR critical cycles {\"asm\":%llu,\"c\":%llu,\"asm_max\":%u,\"c_max\":%u,\"cases\":%u}\n",(unsigned long long)marker_total[0],(unsigned long long)marker_total[1],marker_max[0],marker_max[1],marker_count[0]);
        }
        printf(!strcmp(argv[3],"critical")?"AVR critical assembly reference checks passed (%u cycles)\n":!strcmp(argv[3],"font")?"AVR font: 95 glyphs, names, clipping, capacity and reuse passed (%u cycles)\n":!strcmp(argv[3],"sfx")?"AVR flash sound tables passed (%u cycles)\n":"AVR assembly: 147600 span cases passed (%u cycles)\n",cu_avr_getcycle());return 0;
      }
      if(result==0x5a){
        if(argc>4){FILE *dump=fopen(argv[4],"wb");if(!dump)return 2;fwrite(cu_avr_get_state()->sram,1,4096,dump);fclose(dump);}
        fprintf(stderr,"AVR %s fixture mismatch\n",argv[3]);return 1;
      }
    }
    fprintf(stderr,"AVR assembly span test timed out\n");return 1;
  }
  unsigned stress=argc>3?(strcmp(argv[3],"respawn")==0?14:strcmp(argv[3],"maxpool")==0?13:strcmp(argv[3],"priority")==0?12:strcmp(argv[3],"menu")==0?11:strcmp(argv[3],"spawn")==0?10:strcmp(argv[3],"groundbirds")==0?9:strcmp(argv[3],"tenbirds")==0?8:strcmp(argv[3],"hazards")==0?7:strcmp(argv[3],"landing")==0?6:strcmp(argv[3],"battle")==0?5:strcmp(argv[3],"large")==0?4:strcmp(argv[3],"offsets")==0?3:strcmp(argv[3],"dense")==0?2:strcmp(argv[3],"crowded")==0?1:0):0;
  unsigned chat_fixture=argc>3 && !strcmp(argv[3],"chat");
  unsigned attract_fixture=argc>3 && !strcmp(argv[3],"attract"),attract_started=0,attract_peak_normal=0,attract_peak_admitted=0;
  if(chat_fixture)stress=13;
  unsigned score_fixture=argc>3 && !strcmp(argv[3],"score"),score_views=0,score_pack_checks=0;
  unsigned require60=argc>4 && strcmp(argv[4],"60fps")==0;
  unsigned allow_deferred=argc>6 && strcmp(argv[6],"deferred")==0;
  unsigned target_fields=argc>5?atoi(argv[5]):300;
  unsigned capture_field=argc>7?atoi(argv[7]):120;
  unsigned bird_min=10,bird_max=0,bird_checks=0,bird_misses=0,bird_total=0,rejected[3]={0},time_room=0,time_plan=0,work_max=0;
  unsigned planned_tiles=0,plan_checks=0,plan_misses=0;
  unsigned full_pool_passes=0,full_pool_elapsed_max=0,full_pool_background_max=0;
  unsigned full_pool_visible=0,full_pool_lead_min=~0u;
  unsigned chat_rows=0,chat_prefixes=0;
  uint32_t composition_end=0;
  unsigned composition_lead_min=~0u,composition_lead_checks=0;
  unsigned composition_tiles=0;
  memset(&headless_esp,0,sizeof(headless_esp));
  cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();cu_avr_memory_trace_enable(TRUE);
#ifdef NATIVE_CONTROLLER_8BIT
  cu_ctr_setsnes(0,attract_fixture || (argc>3 && !strcmp(argv[3],"title"))?0:CU_CTR_SNES_M_B);
#else
  cu_ctr_setsnes(0,attract_fixture || (argc>3 && !strcmp(argv[3],"title"))?0:CU_CTR_SNES_M_A);
#endif
  for(unsigned addr=NATIVE_END;addr<0x1100;addr++)cu_avr_get_state()->sram[addr&4095]=0xa5;
#ifdef NATIVE_AUDIO_ENABLE
    /* No resident bootloader in this small runner: let the two-second sound
     * notice finish before counting stress fields, then exercise enabled ISR
     * paths against the runner's dummy SPI source. The real SD/RAM loader is
     * covered separately by check_audio_runtime.py using the full emulator. */
    while(cu_avr_getcycle()<200000000u && cu_avr_get_state()->sram[NATIVE_STAGE]!=4)cu_avr_run();
    cu_avr_memory_trace_clear();
#ifndef NATIVE_TEST_AUDIO_BACKEND
#define NATIVE_TEST_AUDIO_BACKEND 1
#endif
    cu_avr_get_state()->sram[NATIVE_AUDIO_ENABLE]=NATIVE_TEST_AUDIO_BACKEND;
    for(unsigned voice=0;voice<2;voice++){
      unsigned a=NATIVE_AUDIO_VOICES+voice*8;
      cu_avr_get_state()->sram[a+3]=255;cu_avr_get_state()->sram[a+4]=255;
      cu_avr_get_state()->sram[a+5]=1;
    }
#endif
  cu_avr_watchpoint_set(0,TRUE,0,CU_AVR_WATCH_WRITE,NATIVE_STAGE,NATIVE_STAGE);
  FILE *pixels=fopen(argv[2],"wb");if(!pixels)return 2;
#ifdef NATIVE_DIRECT_OBJECTS
  unsigned draw_command_count=0,frame_command_count=0;
  unsigned char command_bytes[4]={0},draw_commands[1024],frame_commands[1024];
#endif
  unsigned frames=0,rows=0,bad=0,overruns=0,restore_pending=0,late_min=NATIVE_RAM_TILES+1,late_max=0,passes=0,complete_min=NATIVE_RAM_TILES+1,complete_max=0,complete_passes=0;uint32_t begin=0,elapsed_min=0xffffffffu,elapsed_max=0;uint32_t start=0;
  uint32_t tick_begin=0,tick_cycles=0,view_begin=0,tick_max=0,view_max=0,prepare_max=0,background_max=0;
  unsigned previous_delta=2,visible_delta=0,hold_misses=0;
  uint32_t image_hash=2166136261u,previous_image_hash=0;
  unsigned previous_busy=0,blits_min=255,blits_max=0,cells_min=255,cells_max=0,last_visible_passes=0,pace_misses=0,paced_fields=0;
    uint32_t simulation_start=cu_avr_getcycle();
    while(frames<target_fields && cu_avr_getcycle()<simulation_start+target_fields*500000u+2000000u){
    auint flags=cu_avr_run();
    for(unsigned n=0;n<cu_avr_memory_trace_count();n++){
      cu_avr_memtrace_event_t e;cu_avr_memory_trace_get(cu_avr_memory_trace_first_seq()+n,&e);
#ifdef NATIVE_ROOM_PC
      if(frames>5 && e.region==0 && e.addr==NATIVE_REJECTED+2 && (e.flags&CU_AVR_WATCH_WRITE) && e.value){
        if(e.pc*2>=NATIVE_ROOM_PC && e.pc*2<NATIVE_ROOM_PC+64)time_room++;
        else time_plan++;
      }
#endif
#ifdef NATIVE_DIRECT_OBJECTS
      if(e.region==0 && (e.flags&CU_AVR_WATCH_WRITE) && previous_busy==128 && e.addr>=NATIVE_SPRITES && e.addr<NATIVE_SPRITES+4){
        unsigned byte=e.addr-NATIVE_SPRITES;command_bytes[byte]=e.value;
        if(byte==3){if(draw_command_count>=256)return 1;memcpy(draw_commands+4*draw_command_count++,command_bytes,4);}
      }
#endif
      if(e.region==0 && e.addr==NATIVE_STAGE && (e.flags&CU_AVR_WATCH_WRITE)){
        if(e.value==1)tick_begin=e.abs_cycle;
        if(e.value==2){tick_cycles=e.abs_cycle-tick_begin;view_begin=e.abs_cycle;if(frames>5 && tick_cycles>tick_max)tick_max=tick_cycles;}
        if(e.value==4 && frames>5){
          if(e.abs_cycle-view_begin>view_max)view_max=e.abs_cycle-view_begin;
          if(tick_cycles+e.abs_cycle-view_begin>prepare_max)prepare_max=tick_cycles+e.abs_cycle-view_begin;
        }
        if(e.value==3)view_begin=e.abs_cycle;
        if(e.value==0 && frames>5){
          if(e.abs_cycle-view_begin>background_max)background_max=e.abs_cycle-view_begin;
        }
      }
      if(e.region==0 && e.addr==NATIVE_BUSY && (e.flags&CU_AVR_WATCH_WRITE) && e.value==128){
        begin=e.abs_cycle;passes++;
#ifdef NATIVE_DIRECT_OBJECTS
        draw_command_count=0;
#endif
      }
      if(e.region==0 && e.addr==NATIVE_BUSY && (e.flags&CU_AVR_WATCH_WRITE) && !e.value && begin && frames>5){
        unsigned tiles=cu_avr_get_state()->sram[NATIVE_FREE];uint32_t elapsed=e.abs_cycle-begin;complete_passes++;
        composition_end=e.abs_cycle;composition_tiles=tiles;
        plan_checks++;if(tiles!=planned_tiles)plan_misses++;
        unsigned blits=cu_avr_get_state()->sram[NATIVE_BLITS],cells=cu_avr_get_state()->sram[NATIVE_CELLS];
        if(blits<blits_min)blits_min=blits;if(blits>blits_max)blits_max=blits;
        if(cells<cells_min)cells_min=cells;if(cells>cells_max)cells_max=cells;
        if(tiles<complete_min)complete_min=tiles;if(tiles>complete_max)complete_max=tiles;
        if(elapsed<elapsed_min)elapsed_min=elapsed;if(elapsed>elapsed_max)elapsed_max=elapsed;
        if(stress==13 && tiles==NATIVE_RAM_TILES){
          if(full_pool_passes<4)printf("full pool field=%u phase=%u cycles=%u cells=%u blits=%u\n",frames,render_views-1,elapsed,cells,blits);
          full_pool_passes++;if(elapsed>full_pool_elapsed_max)full_pool_elapsed_max=elapsed;
          unsigned background=0;
          unsigned packed=frame_background[21*20+9]>=240;
          for(unsigned n=0;n<sizeof(frame_background);n++)
            if(frame_background[n]<128 && !(packed && n>=21*20+4 && n<21*20+16))background++;
          if(background>full_pool_background_max)full_pool_background_max=background;
        }
      }
      if(e.region==0 && e.addr==NATIVE_BUSY && (e.flags&CU_AVR_WATCH_WRITE))previous_busy=e.value;
    }
    cu_avr_memory_trace_clear();
    if(flags&CU_BREAK){
      auint slot,region,access,addr,value,pc;
      if(cu_avr_watchpoint_get_last(TRUE,&slot,&region,&access,&addr,&value,&pc) && addr==NATIVE_STAGE){
        if(attract_fixture && value==1 && !attract_started){
          cu_avr_get_state()->sram[NATIVE_MENU]=6;
          write_game(TimerLo,0);write_game(MenuResetTimer,read_game(TimerHi));attract_started=1;
        }
        if(attract_fixture && value==4 && cu_avr_get_state()->sram[NATIVE_MENU]==5){
          unsigned normal=0,admitted=0,bits=cu_avr_get_state()->sram[NATIVE_BIRDS]|(cu_avr_get_state()->sram[NATIVE_BIRDS+1]<<8);
          for(unsigned n=0;n<10;n++){normal+=read_game(GameObjectState+n)==4;admitted+=(bits>>n)&1;}
          if(normal>attract_peak_normal)attract_peak_normal=normal;
          if(admitted>attract_peak_admitted)attract_peak_admitted=admitted;
        }
        /* Snapshot at the exact end of view preparation. Memory traces are
         * delivered in batches, which can already include the first blit. */
#ifdef NATIVE_BG_REMAP
        if(value==2 && score_fixture && cu_avr_get_state()->sram[NATIVE_MENU]==2){
          unsigned phase=score_pack_checks;
          write_game(PlayerCount,phase&1);
          for(unsigned i=0;i<24;i++){
            unsigned c=0;
            if(i<7)c=1+(phase+i)%10;
            else if(i<11)c=(i-7<phase%5)?11:0;
            else if(i>=13 && i<20)c=12+(phase+i)%10;
            else if(i>=20)c=(i-20<phase%5)?22:0;
            write_game(HudDisplayStringBuffer+i,c);
          }
        }
        if(value==0 && score_fixture && cu_avr_get_state()->sram[NATIVE_MENU]==2){
          uint8 *mem=cu_avr_get_state()->sram;
          for(unsigned i=0;i<24;i++){
            unsigned c=read_game(HudDisplayStringBuffer+i);
            if(c>=12)c-=11;
            if(!read_game(PlayerCount) && i>=13)c=0;
            if(i==11)c=15;
            unsigned got=(mem[NATIVE_VRAM+21*20+4+i/2]>>(4*(i&1)))&15;
            if(c!=got){fprintf(stderr,"Packed HUD mismatch at %u: %u != %u\n",i,got,c);return 1;}
          }
          score_pack_checks++;
        }
#endif
        if(value==0)memcpy(frame_background,&cu_avr_get_state()->sram[NATIVE_VRAM],sizeof(frame_background));
#ifdef NATIVE_CHAT
        if(value==0 && chat_fixture && frames>5){
          uint8 *mem=cu_avr_get_state()->sram;memset(mem+NATIVE_CHAT,0,26);
          for(unsigned n=0;n<28;n++){
            unsigned glyph=(n+render_views)%55,bit=n*6;
            mem[NATIVE_CHAT+bit/8]|=glyph<<(bit&7);
            if((bit&7)>2)mem[NATIVE_CHAT+bit/8+1]|=glyph>>(8-(bit&7));
          }
          mem[NATIVE_CHAT+21]=128|28;mem[NATIVE_CHAT+22]=render_views%26;
          mem[NATIVE_CHAT+24]=cu_avr_get_state()->crom[NATIVE_BG_REMAP+32+(mem[NATIVE_CHAT]&63)];
          mem[NATIVE_CHAT+25]=2+6*(render_views%26);
        }
#endif
#ifdef NATIVE_BG_REMAP
        if(value==5 && score_fixture){
          uint8 *mem=cu_avr_get_state()->sram,*rom=cu_avr_get_state()->crom;
          const unsigned cols[4]={0,3,16,19};
          for(unsigned n=0;n<4;n++){
            unsigned slot=40+n,tile=rom[NATIVE_BG_REMAP+0x21+(score_views+n)%10];
            memcpy(mem+NATIVE_TILES+slot*32,rom+NATIVE_BG+tile*32,32);
            /* Pair index 24 encodes white/white: force a lit final pixel. */
            if(n==3)memset(mem+NATIVE_TILES+slot*32,24,32);
            mem[NATIVE_VRAM+21*20+cols[n]]=slot;
          }
          score_views++;
        }
#endif
        if(value==5){memcpy(frame_sram,cu_avr_get_state()->sram,sizeof(frame_sram));
#ifdef NATIVE_DIRECT_OBJECTS
          frame_command_count=draw_command_count;memcpy(frame_commands,draw_commands,4*frame_command_count);
          if(frame_command_count!=frame_sram[NATIVE_CELLS]){fprintf(stderr,"Object replay command count mismatch %u != %u\n",frame_command_count,frame_sram[NATIVE_CELLS]);return 1;}
#endif
        }
        if(value==4)planned_tiles=cu_avr_get_state()->sram[NATIVE_PLANNED]&127u;
        if(value==4 && frames>5){
          uint8 *mem=cu_avr_get_state()->sram;
          unsigned bits=mem[NATIVE_BIRDS]|(mem[NATIVE_BIRDS+1]<<8),birds=0;
          if(stress==14 && !(bits&1)){fprintf(stderr,"Respawning player omitted\n");return 1;}
          if(stress==10 && (bits&3)!=3){fprintf(stderr,"Protected player bird omitted\n");return 1;}
          if(stress==13 && (bits&3)!=3){fprintf(stderr,"Full-pool fixture omitted a player\n");return 1;}
          if(stress==12 && (bits&7)!=7){fprintf(stderr,"Effects displaced an occupied bird\n");return 1;}
#ifdef NATIVE_DIRECT_OBJECTS
          if((stress==7 || stress==12) && !read_game(ESRoutineIndex+7) && (mem[NATIVE_OBJECT_PLAN+7]&0x60)){fprintf(stderr,"Fire admitted after bridge animation ended\n");return 1;}
          if(stress==11 && (bits || mem[NATIVE_OBJECT_PLAN] || (mem[NATIVE_OBJECT_PLAN+1]&31))){fprintf(stderr,"Birds/pterries admitted while menu open\n");return 1;}
#else
          if((stress==7 || stress==12) && !read_game(ESRoutineIndex+7))for(unsigned n=0;n<mem[NATIVE_CELLS];n++){
            unsigned tile=mem[NATIVE_SPRITES+4*n+2],flags=mem[NATIVE_SPRITES+4*n+3];
            if((flags&2) && !(tile>>6)){fprintf(stderr,"Fire remained after bridge animation ended\n");return 1;}
          }
          if(stress==11 && bits){fprintf(stderr,"Birds admitted while menu open\n");return 1;}
          if(stress==11)for(unsigned n=0;n<mem[NATIVE_CELLS];n++)if((mem[NATIVE_SPRITES+4*n+3]>>6)==0){fprintf(stderr,"Bird/pterry source cell while menu open\n");return 1;}
#endif
          for(unsigned j=0;j<10;j++)birds+=(bits>>j)&1;
          if(birds<bird_min)bird_min=birds;if(birds>bird_max)bird_max=birds;
          bird_checks++;bird_total+=birds;if(birds!=10)bird_misses++;
#ifdef NATIVE_WORK
          unsigned work=mem[NATIVE_WORK&4095]|(mem[(NATIVE_WORK+1)&4095]<<8);
          if(work>work_max)work_max=work;
#endif
          for(unsigned j=0;j<3;j++)rejected[j]+=mem[NATIVE_REJECTED+j];
        }
        if(value==2 && stress && frames>5){if(stress==6)check_landing();else stress_view(render_views,stress);render_views++;restore_pending=1;}
        if(value==1 && restore_pending){for(unsigned j=0;j<sizeof(saved_ram);j++)cu_avr_get_state()->sram[(NATIVE_RAM+j)&4095]=saved_ram[j];restore_pending=0;}
        if(value==1 && stress==5 && frames>5)stress_view(render_views,5);
        if(value==1 && stress==6 && frames>5)setup_landing(render_views);
      }
    }
    if(flags&CU_GET_ROW){
      const cu_row_t *row=cu_avr_get_row();rows++;
#ifdef NATIVE_CHAT
      if(chat_fixture && frames>5 && row->pno>=196 && row->pno<204){
        const uint8 *mem=cu_avr_get_state()->sram,*rom=cu_avr_get_state()->crom;
        if(mem[NATIVE_CHAT+21]&128){
          unsigned step=mem[NATIVE_CHAT+22],pad=mem[NATIVE_CHAT+25];
          chat_prefixes|=1u<<step;chat_rows++;
          for(unsigned x=0;x<160;x++){
            unsigned expected=0;
            if(x>=pad && x-pad<6*(26-step)){
              unsigned sx=x-pad,bit=(sx/6)*6;
              unsigned code=((mem[NATIVE_CHAT+bit/8]|(mem[NATIVE_CHAT+bit/8+1]<<8))>>(bit&7))&63;
              unsigned tile=rom[NATIVE_BG_REMAP+32+code];
              unsigned pair=rom[NATIVE_BG+tile*32+((row->pno-196)&7)*4+(sx%6)/2];
              expected=mem[NATIVE_PALETTE+pair+(sx&1)];
            }
            for(unsigned phase=0;phase<9;phase++)if(row->pixels[NATIVE_PIXEL_START+9*x+phase]!=expected){
              fprintf(stderr,"Chat DAC mismatch field=%u row=%u prefix=%u x=%u phase=%u\n",frames,row->pno,step,x,phase);return 1;
            }
          }
        }
      }
#endif
      /* Blank-time composition can straddle the emulator's VSYNC frame
       * boundary. Pace at the first visible line, where it must be done. */
      if(row->pno==20){
        visible_delta=passes-last_visible_passes;image_hash=2166136261u;
        if(frames>5 && visible_delta && composition_end && !cu_avr_get_state()->sram[NATIVE_BUSY]){
          unsigned lead=cu_avr_getcycle()-composition_end;
          if(lead<1820){fprintf(stderr,"Composition completed inside first visible line\n");bad++;}
          else {lead-=1820;if(lead<composition_lead_min)composition_lead_min=lead;}
          composition_lead_checks++;
        }
        if(stress==13 && frames>5 && visible_delta && composition_tiles==NATIVE_RAM_TILES){
          /* GET_ROW reports after the line. Subtract a complete line so this
           * is a conservative lower bound on lead before its first pixel. */
          unsigned lead=cu_avr_getcycle()-composition_end;
          if(lead<1820){fprintf(stderr,"Full pool completed inside visible line\n");bad++;}
          else {lead-=1820;if(lead<full_pool_lead_min)full_pool_lead_min=lead;}
          full_pool_visible++;
        }
        if(frames>5){
          paced_fields++;
          if(visible_delta>1 || visible_delta==previous_delta){pace_misses++;if(pace_misses<5)printf("pace miss visible field=%u new_updates=%u\n",frames,visible_delta);}
        }
        previous_delta=visible_delta;
        last_visible_passes=passes;
      }
      if(row->pno>=20 && row->pno<20+NATIVE_SCREEN_LINES){
        for(unsigned x=0;x<160;x++){image_hash^=row->pixels[NATIVE_PIXEL_START+NATIVE_PIXEL_CYCLES*x];image_hash*=16777619u;}
        if(row->pno==19+NATIVE_SCREEN_LINES){
          if(frames>5 && !visible_delta && image_hash!=previous_image_hash)hold_misses++;
          previous_image_hash=image_hash;
        }
      }
      if(frames>5 && row->pno==20 && cu_avr_get_state()->sram[NATIVE_BUSY]){
        unsigned count=cu_avr_get_state()->sram[NATIVE_FREE];overruns++;
        if(count<late_min)late_min=count;if(count>late_max)late_max=count;
        if(overruns<=8)printf("deadline frame=%u completed_tiles=%u sprite_cell=%u\n",frames,count,cu_avr_get_state()->sram[NATIVE_SPRITE]);
      }
      if(frames==capture_field && row->pno<262)fwrite(row->pixels,1,2032,pixels);
      if(frames==capture_field && row->pno==21){
        char name[1024];snprintf(name,sizeof(name),"%s.sram",argv[2]);FILE *mem=fopen(name,"wb");fwrite(frame_sram,1,sizeof(frame_sram),mem);fclose(mem);
        snprintf(name,sizeof(name),"%s.bg",argv[2]);mem=fopen(name,"wb");fwrite(frame_background,1,sizeof(frame_background),mem);fclose(mem);
#ifdef NATIVE_DIRECT_OBJECTS
        snprintf(name,sizeof(name),"%s.commands",argv[2]);mem=fopen(name,"wb");fwrite(frame_commands,4,frame_command_count,mem);fclose(mem);
#endif
      }
    }
    if(flags&CU_GET_FRAME){
      if(frames==3)cu_ctr_setsnes(0,0);
      const cu_frameinfo_t *info=cu_avr_get_frameinfo();
      int minfall=0,maxfall=0,minrise=0,maxrise=0;
      for(unsigned i=0;i<271;i++){
        int fall=(int)info->pulse[i].fall,rise=(int)info->pulse[i].rise;
        if(fall<minfall)minfall=fall;if(fall>maxfall)maxfall=fall;
        if(rise<minrise)minrise=rise;if(rise>maxrise)maxrise=rise;
      }
      uint32_t cycle=cu_avr_getcycle();
      /* Interrupt-entry compensation permits three cycles of edge jitter. */
      if(frames>5 && (rows!=262 || cycle-start!=476840 || minfall < -3 || maxfall > 3 || minrise < -3 || maxrise > 3))bad++;
      if(frames<4 || frames%60==0)printf("frame=%u rows=%u cycles=%u fall=%d..%d rise=%d..%d\n",frames,rows,cycle-start,minfall,maxfall,minrise,maxrise);
      frames++;rows=0;start=cycle;
    }
  }
  printf("completed passes=%u tiles=%u..%u elapsed_cycles=%u..%u\n",complete_passes,complete_min,complete_max,elapsed_min,elapsed_max);
  if(stress==13){
    printf("full pool passes=%u capacity=%u compositor_max_cycles=%u background_cells_max=%u visible_checks=%u lead_cycles_min=%u\n",full_pool_passes,NATIVE_RAM_TILES,full_pool_elapsed_max,full_pool_background_max,full_pool_visible,full_pool_lead_min);
    if(!full_pool_passes || full_pool_visible!=full_pool_passes){fprintf(stderr,"Full RAM tile pool was not verified at scanout\n");bad++;}
    if(stress_views<384){fprintf(stderr,"Full-pool test missed part of its alignment/frame/direction sweep\n");bad++;}
  }
  printf("prepare cycles max=%u tick=%u commands=%u background=%u\n",prepare_max,tick_max,view_max,background_max);
  printf("cells=%u..%u actual_tile_blits=%u..%u paced_fields=%u pace_misses=%u\n",cells_min,cells_max,blits_min,blits_max,paced_fields,pace_misses);
  printf("logic-field image-hold failures=%u\n",hold_misses);
  printf("exact tile admission checks=%u mismatches=%u\n",plan_checks,plan_misses);
  printf("admission detail: total_birds=%u time_room=%u time_plan=%u max_work=%u\n",bird_total,time_room,time_plan,work_max);
  printf("admitted birds=%u..%u views=%u partial_bird_views=%u rejected commands=%u tiles=%u time=%u\n",bird_min,bird_max,bird_checks,bird_misses,rejected[0],rejected[1],rejected[2]);
  unsigned first_used=0x1100;
  for(unsigned addr=NATIVE_END;addr<0x1100;addr++)if(cu_avr_get_state()->sram[addr&4095]!=0xa5){first_used=addr;break;}
  printf("stack high-water=%u bytes available=%u untouched_guard=%u\n",0x1100-first_used,0x1100-NATIVE_END,first_used-NATIVE_END);
  if(first_used<NATIVE_END+NATIVE_STACK_GUARD){fprintf(stderr,"Stack guard below %u bytes\n",(unsigned)NATIVE_STACK_GUARD);bad++;}
  printf("late blitted tiles=%u..%u compositor_passes=%u\n",overruns?late_min:0,late_max,passes);
  if(score_fixture)printf("score raster fixture views=%u glyphs=12 RAM-edge-cells=4 packed-rows=%u\n",score_views,score_pack_checks);
  if(attract_fixture){
    printf("attract wave20 peak_normal_birds=%u peak_admitted_birds=%u\n",attract_peak_normal,attract_peak_admitted);
    if(attract_peak_normal<6 || attract_peak_admitted<6){fprintf(stderr,"Attract did not demonstrate a crowded mounted-bird scene\n");bad++;}
  }
  if(chat_fixture){
    printf("chat raster rows=%u prefix_mask=%08x pixel_hold_phases=9 mismatches=0\n",chat_rows,chat_prefixes);
    if(chat_prefixes!=0x3ffffffu){fprintf(stderr,"Chat prefix sweep incomplete\n");bad++;}
  }
  printf("composition lead checks=%u min_cycles_before_visible=%u\n",composition_lead_checks,composition_lead_checks?composition_lead_min:0);
  fclose(pixels);printf("frames=%u bad_sync_frames=%u compositor_overruns=%u stress_views=%u\n",frames,bad,overruns,stress_views);
  if(require60 && pace_misses)fprintf(stderr,"30 Hz composition / 60 Hz scanout cadence missed in %u fields\n",pace_misses);
  if(stress==6)printf("AVR platform landings=%u misses=%u\n",landing_checks,landing_misses);
  /* Keep a margin for paths the finite stress suite has not exercised. */
  return frames==target_fields && !bad && !overruns && !landing_misses && !hold_misses && !plan_misses && (stress!=8 || !bird_misses || allow_deferred) && first_used>=NATIVE_END+NATIVE_STACK_GUARD && (!stress || stress_views>=target_fields/2-10) && (!require60 || (paced_fields==target_fields-6 && !pace_misses))?0:1;
}
int cu_debug_source_step_active=FALSE;
int cu_debug_source_step_first=FALSE;
void cu_debug_source_step_clear(void){}
void cu_debug_source_step_irq_enter(void){}
int cu_debug_source_step_tick(uint32_t pc,unsigned op){(void)pc;(void)op;return FALSE;}



