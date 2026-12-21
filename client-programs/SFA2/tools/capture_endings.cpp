// Read-only ROM fixture: controlled inputs, DSP sample identities and SPC RAM.
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <string>
#include <map>
#include <cstdint>
#include "libretro.h"
#include "snes9x.h"
#include "memmap.h"
#include "apu/apu.h"
#include "apu/bapu/snes/snes.hpp"
static unsigned pads[2];
static FILE *commands;
static FILE *status_calls;
static unsigned capture_tick;
static const char *capture_stage="boot";
static unsigned identity;static bool forced;static FILE *events,*sound;static unsigned pending=0,page=0;static bool done;
void sfa_instruction_cpp(){
 if(forced&&identity==12&&Registers.PBPC==0xd2cbcb)Memory.RAM[0x1c0a]=12;
 if(forced && Registers.PBPC==0xdaeed3){
  unsigned ptr=Memory.RAM[0x1494]+(Memory.RAM[0x1495]<<8)+(Memory.RAM[0x1496]<<16);
  fprintf(events,"%u,%u,%06x,",page,capture_tick,ptr);
  for(unsigned n=0;n<200;n++){unsigned char v=Memory.ROM[(ptr-0xc00000+n)&0x3fffff];if(v==255)break;fprintf(events,"%02x",v);}fputc('\n',events);fflush(events);
  pending=capture_tick+30;
 }
 if(forced && Registers.PBPC==0xd2ccbf)done=true;
 if(Registers.PBPC==0xc02a40&&!forced&&capture_tick>1000){
 forced=true;Memory.RAM[0x7a2]=identity==12?0:identity;Memory.RAM[0xa22]=2;
 Memory.RAM[0x1b12]=1;Memory.RAM[0x1b47]=0;Memory.RAM[0xf6]=0;
 Memory.RAM[0x1b68]=0;Memory.RAM[0x1b69]=0;Memory.RAM[0xc9]=10;Memory.RAM[0xca]=Memory.RAM[0xcb]=Memory.RAM[0xcc]=0;Memory.RAM[0x1d75]=1;Memory.RAM[0x1b10]=8;Memory.RAM[0x1b6b]=0;
 }
}
void sfa_capture_begin_cpp(){}
static bool environment(unsigned cmd,void *data){
    switch(cmd){
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:*(bool*)data=true;return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
    case RETRO_ENVIRONMENT_SET_VARIABLES:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
    case RETRO_ENVIRONMENT_SET_GEOMETRY:return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:*(bool*)data=false;return true;
    default:return false;
    }
}
static std::string output;
static void video(const void *data,unsigned w,unsigned h,size_t pitch){
 if(!data||capture_tick!=pending)return;pending=0;
 char name[64];snprintf(name,sizeof name,"/page-%03u.ppm",page++);
 FILE *f=fopen((output+name).c_str(),"wb");fprintf(f,"P6\n%u %u\n255\n",w,h);
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
  unsigned v=((const uint16_t*)((const uint8_t*)data+y*pitch))[x];
  uint8_t rgb[3]={(uint8_t)(((v>>11)&31)*255/31),(uint8_t)(((v>>5)&63)*255/63),(uint8_t)((v&31)*255/31)};
  fwrite(rgb,1,3,f);
 }
 fclose(f);
}
static void audio(int16_t,int16_t){}
static size_t audio_batch(const int16_t*p,size_t n){if(forced)fwrite(p,4,n,sound);return n;}
static void poll(){}
static int16_t input(unsigned p,unsigned,unsigned,unsigned id){return p<2&&id<16?((pads[p]>>id)&1):0;}

int main(int argc,char **argv){
 if(argc!=5)return 2;
 FILE *f=fopen(argv[1],"rb");fseek(f,0,SEEK_END);std::vector<uint8_t>rom(ftell(f));rewind(f);fread(rom.data(),1,rom.size(),f);fclose(f);
 output=argv[2];identity=atoi(argv[3]);unsigned total=atoi(argv[4]);
 events=fopen((output+"/pages.csv").c_str(),"w");sound=fopen((output+"/audio.s16le").c_str(),"wb");retro_set_environment(environment);retro_set_video_refresh(video);retro_set_audio_sample(audio);retro_set_audio_sample_batch(audio_batch);retro_set_input_poll(poll);retro_set_input_state(input);retro_init();
 retro_game_info info={};info.path=argv[1];info.data=rom.data();info.size=rom.size();if(!retro_load_game(&info))return 4;
 f=fopen((output+"/states.csv").c_str(),"w");
 for(capture_tick=0;capture_tick<total;capture_tick++){
  pads[0]=pads[1]=0;
  if(!forced){Memory.RAM[0x7a2]=identity==12?0:identity;if(capture_tick%60<8)pads[0]|=1<<3;if(capture_tick%40<12)pads[0]|=1<<1;}
  if(false&&capture_tick>=2400&&Memory.RAM[0x705]==0&&Memory.RAM[0x985]==0&&Memory.RAM[0x73e]&&Memory.RAM[0x9be]){
   Memory.RAM[0x9be]=1;Memory.RAM[0x9bf]=0;
   unsigned x=Memory.RAM[0x709]+256*Memory.RAM[0x70a]+24;Memory.RAM[0x989]=x;Memory.RAM[0x98a]=x>>8;
   pads[0]=capture_tick%24<4?1<<10:0;
  }
  retro_run();if(done)break;
  if(capture_tick%60==0){fprintf(f,"%u,%06x,",capture_tick,Registers.PBPC);for(unsigned n=0;n<0x2000;n++)fprintf(f,"%02x",Memory.RAM[n]);fputc('\n',f);}
  if(capture_tick%120==0){char name[64];snprintf(name,sizeof name,"/%06u.wram",capture_tick);FILE *g=fopen((output+name).c_str(),"wb");fwrite(Memory.RAM,1,0x20000,g);fclose(g);}
 }
 fclose(events);fclose(sound);fclose(f);retro_unload_game();retro_deinit();return 0;
}
