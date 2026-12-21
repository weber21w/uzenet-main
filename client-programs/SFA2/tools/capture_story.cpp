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
void sfa_instruction_cpp(){
    unsigned pc=Registers.PBPC;
    if(status_calls&&(pc==0xc6dbad||pc==0xc6dc14||pc==0xc6dc21||pc==0xc6dca4||pc==0xc6dcb0||pc==0xc6dce8)){
        unsigned base=pc==0xc6dbad?Memory.RAM[0x28]+256*Memory.RAM[0x29]:Registers.X.W;
        if(base==0x700||base==0x980){
            fprintf(status_calls,"%s,%u,%06x,%u,%u,%u,%u,%u,%u,%u,%u,",capture_stage,capture_tick,pc,base,
                Memory.RAM[base+0x3e]+256*Memory.RAM[base+0x3f],Memory.RAM[base+4]+256*Memory.RAM[base+5],
                Memory.RAM[0x1b87],Memory.RAM[0x1aab],Memory.RAM[0x1ab0],Memory.RAM[0x1d7f],Memory.RAM[base+0xd2]);
            for(unsigned n=0x170;n<=0x17a;n++)fprintf(status_calls,"%02x",Memory.RAM[base+n]);
            fputc('\n',status_calls);
        }
    }
    if(!commands)return;
    if(pc!=0xc06309&&pc!=0xc062f2&&pc!=0xc061ae&&pc!=0xc061b7&&pc!=0xc061c6&&pc!=0xc061cf)return;
    fprintf(commands,"%s,%u,%06x,%04x,%04x,%04x,%02x,%04x,%u,%u,%u,%u,%u,%u,",
        capture_stage,capture_tick,pc,Registers.A.W,Registers.X.W,Registers.Y.W,Registers.DB,Registers.D.W,
        Memory.RAM[0x73e]+256*Memory.RAM[0x73f],Memory.RAM[0x9be]+256*Memory.RAM[0x9bf],
        Memory.RAM[0x705],Memory.RAM[0x985],Memory.RAM[0x721],Memory.RAM[0x9a1]);
    for(unsigned n=1;n<=12;n++)fprintf(commands,"%02x",Memory.RAM[(Registers.S.W+n)&65535]);
    fputc('\n',commands);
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
 if(!data||capture_tick<1600||capture_tick%60)return;
 char name[64];snprintf(name,sizeof name,"/%06u.ppm",capture_tick);
 FILE *f=fopen((output+name).c_str(),"wb");fprintf(f,"P6\n%u %u\n255\n",w,h);
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
  unsigned v=((const uint16_t*)((const uint8_t*)data+y*pitch))[x];
  uint8_t rgb[3]={(uint8_t)(((v>>11)&31)*255/31),(uint8_t)(((v>>5)&63)*255/63),(uint8_t)((v&31)*255/31)};
  fwrite(rgb,1,3,f);
 }
 fclose(f);
}
static void audio(int16_t,int16_t){}
static size_t audio_batch(const int16_t*,size_t n){return n;}
static void poll(){}
static int16_t input(unsigned p,unsigned,unsigned,unsigned id){return p<2&&id<16?((pads[p]>>id)&1):0;}

int main(int argc,char **argv){
 if(argc!=5)return 2;
 FILE *f=fopen(argv[1],"rb");fseek(f,0,SEEK_END);std::vector<uint8_t>rom(ftell(f));rewind(f);fread(rom.data(),1,rom.size(),f);fclose(f);
 output=argv[2];unsigned identity=atoi(argv[3]),total=atoi(argv[4]);
 retro_set_environment(environment);retro_set_video_refresh(video);retro_set_audio_sample(audio);retro_set_audio_sample_batch(audio_batch);retro_set_input_poll(poll);retro_set_input_state(input);retro_init();
 retro_game_info info={};info.path=argv[1];info.data=rom.data();info.size=rom.size();if(!retro_load_game(&info))return 4;
 f=fopen((output+"/states.csv").c_str(),"w");
 for(capture_tick=0;capture_tick<total;capture_tick++){
  pads[0]=pads[1]=0;
  if(capture_tick<1700){Memory.RAM[0x7a2]=identity;if(capture_tick%60<8)pads[0]|=1<<3;if(capture_tick%40<12)pads[0]|=1<<1;}
  if(capture_tick>=2400&&Memory.RAM[0x705]==0&&Memory.RAM[0x985]==0&&Memory.RAM[0x73e]&&Memory.RAM[0x9be]){
   Memory.RAM[0x9be]=1;Memory.RAM[0x9bf]=0;
   unsigned x=Memory.RAM[0x709]+256*Memory.RAM[0x70a]+24;Memory.RAM[0x989]=x;Memory.RAM[0x98a]=x>>8;
   pads[0]=capture_tick%24<4?1<<10:0;
  }
  retro_run();
  fprintf(f,"%u,",capture_tick);for(unsigned n=0;n<0x2000;n++)fprintf(f,"%02x",Memory.RAM[n]);fputc('\n',f);
  if(capture_tick%120==0){char name[64];snprintf(name,sizeof name,"/%06u.wram",capture_tick);FILE *g=fopen((output+name).c_str(),"wb");fwrite(Memory.RAM,1,0x20000,g);fclose(g);}
 }
 fclose(f);retro_unload_game();retro_deinit();return 0;
}
