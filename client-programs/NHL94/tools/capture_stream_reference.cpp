#include "input_reference_offsets.h"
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
static FILE *pad_nmi_trace;static unsigned pad_nmi_return;
static FILE *input_trace,*resource_trace;
static unsigned input_sequence,input_return,input_stage_count,phase_index;
static unsigned short input_samples[20][6];

static std::string output;
static FILE *boundary_trace;static FILE *clock_trace;static unsigned nmi_curobj,nmi_x,nmi_origin,phase_frame,phase_return,queue_ordinal;
static FILE *stats,*idle_stats;static bool idle_live;static unsigned idle_phases;
static void ww(unsigned a,unsigned v){Memory.RAM[a]=v;Memory.RAM[a+1]=v>>8;}
static unsigned long instructions;
static SPPU visible_ppu;
static unsigned char visible_vram[65536], visible_main_layers;
static FILE *oracle;
static unsigned oracle_pc,oracle_return;
static unsigned char oracle_before[0x3600];
static unsigned oracle_meta[8];
static FILE *accel_trace;
static unsigned trace_return, trace_object;
static unsigned trace_before[19];
static unsigned rw(unsigned a){return Memory.RAM[a]|(Memory.RAM[a+1]<<8);}
static unsigned energy(unsigned o){return rw(0x17ea+(rw(0x12a3+o)&255)*2+(rw(0x1503+o)?0x34:0));}
void sfa_instruction_cpp() {
    ++instructions;
    unsigned pc=Registers.PBPC;
    if(pc==0x9f833c && getenv("NHL_ORACLE_RULES")){
        unsigned pen=0,line=0,goalie=0;
        if(sscanf(getenv("NHL_ORACLE_RULES"),"%u,%u,%u",&pen,&line,&goalie)==3){
            Memory.RAM[0x34c4]=pen;Memory.RAM[0x34c5]=0;
            Memory.RAM[0x34c6]=line;Memory.RAM[0x34c7]=0;
            Memory.RAM[0x34c8]=goalie;Memory.RAM[0x34c9]=0;
        }
    }
    if(pad_nmi_trace){
        if((pc&0x7fffff)==0x8147){unsigned sp=Registers.S.W;pad_nmi_return=rw(sp+2)|(unsigned(Memory.RAM[sp+4])<<16);}
        else if(pad_nmi_return&&pc==pad_nmi_return){
            unsigned h[]={frame,rw(0x83),pc,(Memory.FillRAM[0x213f]>>7)&1};fwrite(h,4,4,pad_nmi_trace);
            unsigned short pads[5];for(unsigned i=0;i<5;i++)pads[i]=rw(0x776+2*i);fwrite(pads,2,5,pad_nmi_trace);pad_nmi_return=0;
        }
    }
    if(input_trace){
        if(pc==0x9b8017){input_sequence++;input_stage_count=0;unsigned sp=Registers.S.W;input_return=(rw(sp+1)|(unsigned(Memory.RAM[sp+3])<<16))+1;}
        unsigned stage=99;
        for(unsigned i=0;i<5;i++){
            if(pc==0x9b8017+18*i)stage=i;
            if(pc==0x9b8472+15*i)stage=5+2*i;
            if(pc==0x9b847b+15*i)stage=6+2*i;
            if(pc==0x9b84bd+6*i)stage=15+i;
        }
        if(input_return&&stage<20){
            if(stage!=input_stage_count){fprintf(stderr,"input stages out of order\n");exit(6);}
            input_stage_count++;
            input_samples[stage][0]=rw(0x83);
            for(unsigned i=0;i<5;i++)input_samples[stage][i+1]=rw(0x776+i*2);
        }
        if(input_return&&pc==input_return){
            if(input_stage_count!=20){fprintf(stderr,"input stage count wrong\n");exit(6);}
            input_return=0;
        }
        if(pc==0x9f8625){
            unsigned h[]={phase_index++,frame,input_sequence,input_stage_count};fwrite(h,4,4,input_trace);
            fwrite(input_samples,sizeof(input_samples),1,input_trace);
        }
    }
    if(clock_trace){
        if(phase_return&&pc==phase_return)phase_return=0;
        if(pc==0x9f8625){phase_frame=frame;queue_ordinal=0;unsigned sp=Registers.S.W;phase_return=(rw(sp+1)|(unsigned(Memory.RAM[sp+3])<<16))+1;}
        if(pc==0x80a17d){queue_ordinal++;
            if(resource_trace)fprintf(resource_trace,"%u,%u,%u,%u,%u,%u,%u\n",phase_frame,phase_return?1:0,queue_ordinal,rw(0x83),Registers.A.W,frame,pad_nmi_return?1:0);
        }
        if((pc&0x7fffff)==0x8147){unsigned sp=Registers.S.W;nmi_origin=rw(sp+2)|(unsigned(Memory.RAM[sp+4])<<16);nmi_curobj=rw(RAM_OFF_curobj);nmi_x=Registers.X.W;}
        if(pc==0x80AD9D)fprintf(clock_trace,"%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",frame,rw(0x83),Memory.RAM[0x7e5],rw(0x7f3),Memory.RAM[0x7f5],nmi_origin,rw(0x35e8),phase_frame,phase_return?1:0,queue_ordinal,rw(RAM_OFF_brightness),rw(RAM_OFF_fadestep),(Memory.FillRAM[0x213f]>>7)&1,rw(RAM_OFF_FrameCount),nmi_curobj,nmi_x);
    }
    if(boundary_trace&&phase_return){
      unsigned kind=99;
      if(pc==0x9f96f7)kind=0;
      if(pc==0x9f96e6)kind=1;
      if(pc==0x80a2e0)kind=2;
      if(pc==10263167)kind=0x300+Registers.A.W;
      if(kind<3||kind>=0x300)fprintf(boundary_trace,"%u,%u,%u,%u\n",phase_frame,kind,rw(RAM_OFF_vcount),(Memory.FillRAM[0x213f]>>7)&1);
    }
    if(oracle){
        if(oracle_return&&pc==oracle_return){
            oracle_meta[7]=Registers.Y.W;
            fwrite(oracle_meta,4,8,oracle);fwrite(oracle_before,1,sizeof(oracle_before),oracle);
            fwrite(Memory.RAM,1,sizeof(oracle_before),oracle);
            unsigned carry=ICPU._Carry;fwrite(&carry,4,1,oracle);oracle_return=0;
        }
        if(pc==oracle_pc){
            if(getenv("NHL_ORACLE_PASS_WRAP")){
                Memory.RAM[0x15d6]=1;Memory.RAM[0x15d7]=0;
                unsigned alias=(0xb9d+Registers.Y.W)&0x1ffff;
                Memory.RAM[alias]=0xf5;Memory.RAM[(alias+1)&0x1ffff]=0xff;
            }
            unsigned sp=Registers.S.W;
            oracle_return=(rw(sp+1)|(unsigned(Memory.RAM[sp+3])<<16))+1;
            unsigned m[]={frame,Registers.X.W,Registers.Y.W,Registers.A.W,Registers.DB,ICPU._Carry,oracle_return,0};
            memcpy(oracle_meta,m,sizeof(m));memcpy(oracle_before,Memory.RAM,sizeof(oracle_before));
        }
    }
    if(!accel_trace)return;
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
    if(idle_stats && frame%60==0){fprintf(idle_stats,"%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",frame,idle_phases,rw(RAM_OFF_gsp),rw(RAM_OFF_gameclock),rw(RAM_OFF_gmclock),rw(RAM_OFF_tmscore),rw(RAM_OFF_tmscore+2),rw(RAM_OFF_tmPerShots+16),rw(RAM_OFF_tmPerShots+18),rw(RAM_OFF_puckc),rw(RAM_OFF_HomeTeam),rw(RAM_OFF_VisTeam));fflush(idle_stats);}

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
    if(const char *path=getenv("NHL_RESOURCE_TRACE")){resource_trace=fopen(path,"w");if(!resource_trace)return 5;fprintf(resource_trace,"phase_frame,phase_active,queue_ordinal,vcount,id,frame,nmi\n");}
    if(const char *path=getenv("NHL_PAD_NMI_TRACE")){pad_nmi_trace=fopen(path,"wb");if(!pad_nmi_trace)return 5;fwrite("NH94PE45",1,8,pad_nmi_trace);}
    if(const char *path=getenv("NHL_INPUT_TRACE")){input_trace=fopen(path,"wb");if(!input_trace)return 5;fwrite("NH94IP45",1,8,input_trace);}

    if(const char *path=getenv("NHL_CLOCK_TRACE")){clock_trace=fopen(path,"w");fprintf(clock_trace,"frame,vcount,locked,music_on,music_clock,origin_pc,crowdframe,phase_frame,phase_active,queue_ordinal,brightness,fade,field_bit,frame_count,curobj,x\n");}
    if(const char *path=getenv("NHL_BOUNDARY_TRACE")){boundary_trace=fopen(path,"w");fprintf(boundary_trace,"phase_frame,kind,vcount,field_bit\n");}
    if(argc!=6){fprintf(stderr,"ROM output frames interval input.csv\n");return 2;}
    if(const char *path=getenv("NHL_ORACLE_TRACE")){
        oracle=fopen(path,"wb");if(!oracle)return 5;
        oracle_pc=(unsigned)strtoul(getenv("NHL_ORACLE_PC"),nullptr,16);
        fwrite("NH94OR01",1,8,oracle);unsigned h[]={sizeof(oracle_before),oracle_pc};fwrite(h,4,2,oracle);
    }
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
    idle_stats=fopen((output+"/idle.csv").c_str(),"w");fprintf(idle_stats,"frame,phases,period,clock,stopped,home_score,away_score,home_shots,away_shots,carrier,home_team,away_team\n");
    retro_set_environment(environment);retro_set_video_refresh(video);
    retro_set_audio_sample(audio);retro_set_audio_sample_batch(batch);
    retro_set_input_poll(poll);retro_set_input_state(input);retro_init();
    retro_game_info info={};info.path=argv[1];info.data=rom.data();info.size=rom.size();
    if(!retro_load_game(&info))return 3;
    for(frame=0;frame<total;frame++){
        mask=masks[frame];instructions=0;retro_run();if(idle_live&&rw(RAM_OFF_gsp)==4){fprintf(stderr,"IDLE game complete frame=%u score%u:%u shots%u:%u\n",frame,rw(RAM_OFF_tmscore),rw(RAM_OFF_tmscore+2),rw(RAM_OFF_tmPerShots+16),rw(RAM_OFF_tmPerShots+18));break;}
        if(frame%interval==0){std::vector<unsigned char> state(retro_serialize_size());
            if(retro_serialize(state.data(),state.size()))dump("state",state.data(),state.size());}
    }
    retro_unload_game();retro_deinit();fclose(stats);if(idle_stats)fclose(idle_stats);if(clock_trace)fclose(clock_trace);if(boundary_trace)fclose(boundary_trace);if(input_trace)fclose(input_trace);if(resource_trace)fclose(resource_trace);if(pad_nmi_trace)fclose(pad_nmi_trace);if(accel_trace)fclose(accel_trace);if(oracle)fclose(oracle);return 0;
}
