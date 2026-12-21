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
#include "ppu.h"
#include "apu/apu.h"
#include "apu/bapu/snes/snes.hpp"
static unsigned pads[2];
static FILE *commands;
static FILE *status_calls;
static unsigned capture_tick;
static const char *capture_stage="boot";
static std::string output;
static unsigned player,opponent,phase;
static bool forced=false;
static FILE *scene_audio;static bool recording;
static unsigned page_index,completed;
static void save_page(unsigned);
void sfa_instruction_cpp(){
 unsigned pc=Registers.PBPC;
 if(pc==0xc02d80&&!forced&&capture_tick>1000){
  forced=true;
  Memory.RAM[0x7a2]=player;Memory.RAM[0xa22]=opponent;
  Memory.RAM[0x1b12]=1;Memory.RAM[0x1b47]=0;Memory.RAM[0xf6]=0;
  Memory.RAM[0x1b68]=phase==0;Memory.RAM[0x1b69]=0;Memory.RAM[0x1b10]=phase==1?7:0;Memory.RAM[0x1b6b]=0;
 }
 if(forced&&pc==0xc0173a){page_index=Registers.Y.W;if(!page_index)recording=true;}
 if(forced&&pc==0xc017ae){save_page(page_index);completed++;}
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
static std::vector<uint16_t>pixels;static unsigned width,height;
static void video(const void *data,unsigned w,unsigned h,size_t pitch){
 if(!data)return;width=w;height=h;pixels.resize(w*h);
 for(unsigned y=0;y<h;y++)memcpy(&pixels[y*w],(const uint8_t*)data+y*pitch,w*2);
}
static void save_page(unsigned page){
 char name[64];snprintf(name,sizeof name,"/page-%u.ppm",page);FILE*f=fopen((output+name).c_str(),"wb");fprintf(f,"P6\n%u %u\n255\n",width,height);
 for(unsigned v:pixels){uint8_t rgb[3]={(uint8_t)(((v>>11)&31)*255/31),(uint8_t)(((v>>5)&63)*255/63),(uint8_t)((v&31)*255/31)};fwrite(rgb,1,3,f);}fclose(f);
 snprintf(name,sizeof name,"/page-%u.wram",page);f=fopen((output+name).c_str(),"wb");fwrite(Memory.RAM,1,0x20000,f);fclose(f);
}
static void audio(int16_t,int16_t){}
static size_t audio_batch(const int16_t *p,size_t n){if(scene_audio&&recording)fwrite(p,4,n,scene_audio);return n;}
static void poll(){}
static int16_t input(unsigned p,unsigned,unsigned,unsigned id){return p<2&&id<16?((pads[p]>>id)&1):0;}
int main(int argc,char**argv){
 if(argc!=6)return 2;output=argv[2];
 if(getenv("SFA2_DIALOGUE_AUDIO"))scene_audio=fopen((output+"/scene.s16le").c_str(),"wb");player=atoi(argv[3]);phase=atoi(argv[4]);opponent=atoi(argv[5]);
 FILE*f=fopen(argv[1],"rb");fseek(f,0,SEEK_END);std::vector<uint8_t>rom(ftell(f));rewind(f);fread(rom.data(),1,rom.size(),f);fclose(f);
 retro_set_environment(environment);retro_set_video_refresh(video);retro_set_audio_sample(audio);retro_set_audio_sample_batch(audio_batch);retro_set_input_poll(poll);retro_set_input_state(input);retro_init();
 retro_game_info info={};info.path=argv[1];info.data=rom.data();info.size=rom.size();if(!retro_load_game(&info))return 4;
 for(capture_tick=0;capture_tick<8000;capture_tick++){
  pads[0]=pads[1]=0;
  if(!forced){Memory.RAM[0x7a2]=player;Memory.RAM[0xa22]=opponent;if(capture_tick%60<8)pads[0]|=1<<3;if(capture_tick%40<12)pads[0]|=1<<1;}
  if(forced&&getenv("SFA2_DIALOGUE_MASK")){Settings.BG_Forced=3;S9xSetPPU(0,0x2121);S9xSetPPU(31,0x2122);S9xSetPPU(124,0x2122);}
  retro_run();
  if(completed>=4||(completed==3&&player==2&&phase==0))break;
 }
 retro_system_av_info av;retro_get_system_av_info(&av);printf("sample_rate %.8f\n",av.timing.sample_rate);if(scene_audio)fclose(scene_audio);
 printf("player %u phase %u opponent %u forced %u pages %u field %u\n",player,phase,opponent,forced,completed,capture_tick);
 retro_unload_game();retro_deinit();return completed?0:5;
}
