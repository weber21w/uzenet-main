// NHL94 reference-only capture, adapted from the local SuperSmashTV tool.
// No SNES emulator is linked into the Uzebox game.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "libretro.h"
#include "snes9x.h"
#include "memmap.h"
#include "ppu.h"
#include "cpuexec.h"

static unsigned frame, mask, total, interval;
static std::string output;
static FILE *stats;
static unsigned long instructions;
static SPPU visible_ppu;
static unsigned char visible_vram[65536], visible_main_layers;
static FILE *accel_trace;
static unsigned trace_return, trace_object;
static unsigned trace_before[19];
static unsigned rw(unsigned a){return Memory.RAM[a]|(Memory.RAM[a+1]<<8);}
static unsigned energy(unsigned o){return rw(0x17ea+(rw(0x12a3+o)&255)*2+(rw(0x1503+o)?0x34:0));}
void sfa_instruction_cpp() {
    ++instructions;
    if(!accel_trace)return;
    unsigned pc=Registers.PBPC;
    if(trace_return && pc==trace_return){
        for(unsigned i=0;i<19;i++)fprintf(accel_trace,"%u,",trace_before[i]);
        fprintf(accel_trace,"%u,%u,%u\n",rw(0xec3+trace_object),rw(0xee3+trace_object),energy(trace_object));
        trace_return=0;
    }
    if(pc==0x9ea719){
        unsigned o=rw(0xe4);trace_object=o;
        unsigned values[]={frame,o,rw(0xad),rw(0xc1),rw(0x12c3+o),rw(0x12e3+o),rw(0x1303+o),
          rw(0xf43+o),rw(0x19d4+o),rw(0xad9),rw(0xd07),rw(0x1123+o),rw(0x1103+o),
          energy(o),rw(0x34c6),rw(0x792),rw(0xb05+o),rw(0xec3+o),rw(0xee3+o)};
        memcpy(trace_before,values,sizeof(values));
        unsigned sp=Registers.S.W;
        trace_return=(rw(sp+1)|(unsigned(Memory.RAM[sp+3])<<16))+1;
    }
}
void sfa_capture_begin_cpp() {
    visible_ppu=PPU;
    memcpy(visible_vram,Memory.VRAM,sizeof(visible_vram));
    visible_main_layers=Memory.FillRAM[0x212c];
}
static bool environment(unsigned cmd, void *data) {
    switch(cmd) {
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        return *(retro_pixel_format*)data == RETRO_PIXEL_FORMAT_RGB565;
    case RETRO_ENVIRONMENT_GET_VARIABLE: ((retro_variable*)data)->value=nullptr; return false;
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool*)data=false; return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool*)data=true; return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char**)data=output.c_str(); return true;
    default: return false;
    }
}
static void dump(const char *suffix, const void *p, size_t n) {
    char name[96]; snprintf(name,sizeof(name),"/%06u.%s",frame,suffix);
    FILE *f=fopen((output+name).c_str(),"wb"); if(!f)std::exit(4);
    fwrite(p,1,n,f); fclose(f);
}
static void video(const void *data,unsigned w,unsigned h,size_t pitch) {
    if(!data) return;
    const SPPU &PPU=visible_ppu;
    // Count visible OAM entries, not gameplay entities: one actor may use several.
    const unsigned sizes[8][4]={{8,8,16,16},{8,8,32,32},{8,8,64,64},
        {16,16,32,32},{16,16,64,64},{32,32,64,64},{16,32,32,64},{16,32,32,32}};
    unsigned visible=0, area=0, small=0, large=0;
    for(unsigned i=0;i<128;i++) {
        auto &o=PPU.OBJ[i]; auto s=sizes[PPU.OBJSizeSelect&7];
        unsigned sw=s[o.Size?2:0],sh=s[o.Size?3:1];
        int x=o.HPos,y=o.VPos;if(y>=224)y-=256;
        if(x>=int(w)||x+int(sw)<=0||y>=int(h)||y+int(sh)<=0)continue;
        visible++;area+=sw*sh;if(o.Size)large++;else small++;
    }
    fprintf(stats,"%u,%u,%u,%u,%u,%u,%u,%u,%u,%lu\n",frame,w,h,PPU.BGMode,
        visible,small,large,area,mask,instructions);
    if(frame%interval) return;
    std::vector<unsigned char> rgb(w*h*3);
    for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++) {
        unsigned v=((const unsigned short*)((const char*)data+y*pitch))[x];
        rgb[(y*w+x)*3]=(v>>11)*255/31;
        rgb[(y*w+x)*3+1]=((v>>5)&63)*255/63;
        rgb[(y*w+x)*3+2]=(v&31)*255/31;
    }
    char name[96];snprintf(name,sizeof(name),"/%06u.ppm",frame);
    FILE *f=fopen((output+name).c_str(),"wb");fprintf(f,"P6\n%u %u\n255\n",w,h);
    fwrite(rgb.data(),1,rgb.size(),f);fclose(f);
    dump("vram",visible_vram,65536);dump("cgram",PPU.CGDATA,512);
    dump("oam",PPU.OAMData,544);dump("wram",Memory.RAM,131072);
    char meta[2048];int n=snprintf(meta,sizeof(meta),
        "{\"frame\":%u,\"width\":%u,\"height\":%u,\"bg_mode\":%u,\"obj_base\":%u,\"obj_select\":%u,\"obj_size\":%u,\"main_layers\":%u,\"backgrounds\":[",
        frame,w,h,PPU.BGMode,PPU.OBJNameBase,PPU.OBJNameSelect,PPU.OBJSizeSelect,visible_main_layers);
    for(unsigned i=0;i<4;i++)n+=snprintf(meta+n,sizeof(meta)-n,
        "%s{\"map\":%u,\"tiles\":%u,\"x\":%u,\"y\":%u,\"size\":%u,\"tile_size\":%u}",
        i?",":"",PPU.BG[i].SCBase,PPU.BG[i].NameBase,PPU.BG[i].HOffset,
        PPU.BG[i].VOffset,PPU.BG[i].SCSize,PPU.BG[i].BGSize);
    n+=snprintf(meta+n,sizeof(meta)-n,"]}\n");dump("json",meta,n);
}
static void audio(int16_t,int16_t) {}
static size_t batch(const int16_t*,size_t n) {return n;}
static void poll() {}
static int16_t input(unsigned port,unsigned device,unsigned,unsigned id) {
    if(port||device!=RETRO_DEVICE_JOYPAD)return 0;
    return id<16?((mask>>id)&1):0;
}
int main(int argc,char **argv) {
    if(argc!=6){fprintf(stderr,"ROM output frames interval input.csv\n");return 2;}
    if(const char *trace=getenv("NHL_ACCEL_TRACE")){
        accel_trace=fopen(trace,"w");
        if(!accel_trace)return 5;
        fprintf(accel_trace,"frame,obj,dir,dt,weight,strength,speed,role,pad,carrier,receiver,wall_sin,wall_cos,energy,line,seed,goalie_flags,vx0,vy0,vx1,vy1,energy1\n");
    }
    output=argv[2];total=std::stoul(argv[3]);interval=std::stoul(argv[4]);
    std::ifstream rom_file(argv[1],std::ios::binary);
    std::vector<char> rom((std::istreambuf_iterator<char>(rom_file)),{});
    std::vector<unsigned> masks(total);
    FILE *plan=fopen(argv[5],"r");unsigned first,last,value;
    while(fscanf(plan,"%u,%u,%u\n",&first,&last,&value)==3)
        for(unsigned t=first;t<last&&t<total;t++)masks[t]|=value;
    fclose(plan);
    stats=fopen((output+"/frames.csv").c_str(),"w");
    fprintf(stats,"frame,width,height,bg_mode,visible_oam,small_oam,large_oam,oam_area,input,instructions\n");
    retro_set_environment(environment);retro_set_video_refresh(video);
    retro_set_audio_sample(audio);retro_set_audio_sample_batch(batch);
    retro_set_input_poll(poll);retro_set_input_state(input);retro_init();
    retro_game_info info={};info.path=argv[1];info.data=rom.data();info.size=rom.size();
    if(!retro_load_game(&info))return 3;
    for(frame=0;frame<total;frame++){
        mask=masks[frame];instructions=0;retro_run();
        if(frame%interval==0){std::vector<unsigned char> state(retro_serialize_size());
            if(retro_serialize(state.data(),state.size()))dump("state",state.data(),state.size());}
    }
    retro_unload_game();retro_deinit();fclose(stats);if(accel_trace)fclose(accel_trace);return 0;
}
