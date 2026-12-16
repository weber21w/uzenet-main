#include "avr8.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern unsigned char worm_spi_ram[131072];
int main(int argc,char**argv){
 if(argc<4)return 2;
 static avr8 cpu;
 FILE*f=fopen(argv[1],"rb"); if(!f)return 2;
 if(!fread(cpu.progmem,1,65536,f))return 2;fclose(f);cpu.decodeFlash();
 cpu.enableSound=false;cpu.sdl_flags=SDL_RENDERER_SOFTWARE;cpu.orientation=-1;cpu.mirror=SDL_FLIP_NONE;
 if(argc>4&&strcmp(argv[4],"-")){cpu.SDpath=argv[4];if(!cpu.init_sd())return 2;}
 if(argc>5){FILE*ram=fopen(argv[5],"rb");if(!ram||!fread(worm_spi_ram,1,131072,ram))return 2;fclose(ram);}
 cpu.scanline_count=-999;cpu.surface=SDL_CreateRGBSurface(0,720,224,32,0,0,0,0);
 unsigned end=strtoul(argv[2],0,0)/2,low=4351,lowpc=0; unsigned long long steps=0;
 for(;steps<2000000000ULL;steps++){
  if(cpu.pc==end){printf("PASS: reached 0x%x; minimum SP=0x%x; stack=%u bytes; lowpc=0x%x; steps=%llu\n",end*2,low,4351-low,lowpc,steps);break;}
  cpu.exec();unsigned sp=cpu.io[ports::SPL]+256u*cpu.io[ports::SPH];
  if(sp>=256&&sp<low){low=sp;lowpc=cpu.pc*2;}
 }
 FILE*o=fopen(argv[3],"wb");fwrite(cpu.sram,1,4096,o);fclose(o);
 if(steps==2000000000ULL){printf("TIMEOUT pc=0x%x SP=0x%x\n",cpu.pc*2,low);return 1;}
 return 0;
}
