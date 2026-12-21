#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include "libretro.h"
#include "snes9x.h"
#include "memmap.h"
#include "ppu.h"
#include "cpuexec.h"

static bool super_capture,sagat_capture,presentation_capture,presentation_art;
static std::vector<unsigned> presentation_poses;
static unsigned presentation_idle;
static unsigned tick, masks[2], width, height;
static std::vector<unsigned short> pixels;
static std::string output_dir;
static unsigned capture_start;
static bool reference_capture;
static bool combat_capture;
static bool collision_check;
static bool scheduler_check;
static bool normals_capture;
static bool impact_capture;
static bool cancel_capture;
static bool motion_capture;
static bool motion_visual;
static bool special_capture;
static bool air_capture;
static bool reaction_capture;
static FILE *reaction_physics,*meter_events;
static bool reaction_pose_seen[256];
static unsigned reaction_last_pose=256,reaction_pose_age;
static unsigned air_delay;
static unsigned special_fixture;
static FILE *special_steps;
static FILE *special_projectiles;
static FILE *special_attacks;
static FILE *motion_steps,*motion_code,*motion_frames,*motion_gates;
static unsigned motion_gate_base,motion_gate_table,motion_timeout;
static unsigned char motion_seen[0x80000];
static unsigned cancel_offset=8;
static FILE *cancel_steps,*cancel_code;
static FILE *cancel_gates;
static unsigned cancel_dispatch,cancel_gate_pc;
static unsigned char cancel_seen[0x70000];
static unsigned impact_variant;
static FILE *impact_trace,*impact_steps,*impact_changes;
static unsigned impact_previous_pc;
static unsigned impact_dispatch;
static unsigned char impact_previous[128];
static int scheduler_override=-1;
static FILE *scheduler_trace;
static FILE *clock_trace;
static FILE *origin_trace;
static FILE *normal_trace;
static unsigned draw_origin[2][4],visible_origin[2][4];
static FILE *collision_trace;
static FILE *timer_trace;
static unsigned timer_values[8];
static bool timer_pending;
static unsigned collision_values[17];
static unsigned ramword(unsigned p){return Memory.RAM[p]|(Memory.RAM[p+1]<<8);}
static FILE *instruction_trace;
void sfa_instruction_cpp(){
    if(!reference_capture||tick<capture_start)return;
    unsigned pc=Registers.PBPC;
    if(impact_capture&&(pc==0xc11129||pc==0xc111b6)){
        if(!meter_events)meter_events=fopen((output_dir+"/meter-events.csv").c_str(),"w");
        unsigned b=Registers.X.W;
        fprintf(meter_events,"%u,%06x,%u,%u,%u,%04x,",tick,pc,b,Memory.RAM[0],ramword(b+0xbe),ramword(Registers.S.W+1));
        for(unsigned n=0;n<256;n++)fprintf(meter_events,"%02x",Memory.RAM[b+n]);
        fputc('\n',meter_events);
    }
    if((reaction_capture||super_capture)&&Registers.X.W==0x980&&
       (pc==0xc1fb54||pc==0xc1fb98||pc==0xc1fbd6||pc==0xc1fc0c||pc==0xc1ef44||pc==0xc1f293)){
        if(!reaction_physics)reaction_physics=fopen((output_dir+"/reaction-physics.csv").c_str(),"w");
        fprintf(reaction_physics,"%u,%06x,",tick,pc);
        for(unsigned n=0;n<256;n++)fprintf(reaction_physics,"%02x",Memory.RAM[0x980+n]);
        fputc('\n',reaction_physics);
    }
    if(special_capture&&pc==0xc0af00){
        if(!special_projectiles)special_projectiles=fopen((output_dir+"/projectiles.csv").c_str(),"w");
        unsigned a=ramword(0x28),address=ramword(0x1c)|(Memory.RAM[0x1e]<<16);
        fprintf(special_projectiles,"%u,%u,%06x,",tick,a,address);
        for(unsigned n=0;n<64;n++)fprintf(special_projectiles,"%02x",Memory.RAM[a+n]);
        fputc(',',special_projectiles);
        for(unsigned n=0;n<24;n++)fprintf(special_projectiles,"%02x",Memory.ROM[(address&0x3fffff)+n]);
        fputc('\n',special_projectiles);
    }
    if(motion_capture){
        if(((pc&0xffff)==0x5b5a||(pc&0xffff)==0x5c7b)&&(Registers.X.W==0x700||Registers.X.W==0x980)){
            unsigned b=Registers.X.W;unsigned *o=draw_origin[b==0x980];
            o[0]=ramword(b+9)-ramword(0x1589);o[1]=ramword(b+12)+ramword(0x158c)-47;
            o[2]=Memory.RAM[b+0x21];o[3]=Memory.RAM[b+0x13];
        }
        if(!motion_steps)motion_steps=fopen((output_dir+"/motion-steps.csv").c_str(),"w");
        if(!motion_code)motion_code=fopen((output_dir+"/motion-code.csv").c_str(),"w");
        if(!motion_frames)motion_frames=fopen((output_dir+"/motion-frames.csv").c_str(),"w");
        if(!motion_gates)motion_gates=fopen((output_dir+"/motion-gates.csv").c_str(),"w");
        if(pc==0xc6095e&&ramword(0x28)==0x700&&(ramword(0x1c)==0xf150||ramword(0x1c)==0xf170||ramword(0x1c)==0xf168)){
            motion_gate_base=0x700+Registers.Y.W;motion_gate_table=ramword(0x1c);motion_timeout=0;
            fprintf(motion_gates,"%u,%u,%u,%u,",tick,motion_gate_table,Memory.RAM[0x79c]&15,ramword(0x77c)|ramword(0x77e));
            for(unsigned n=0;n<8;n++)fprintf(motion_gates,"%02x",Memory.RAM[motion_gate_base+n]);
        }
        if(pc==0xc61020&&motion_gate_base)motion_timeout=Registers.A.B.l;
        if(motion_gate_base&&(pc==0xc61057||pc==0xc6106c)&&ramword(Registers.S.W+1)!=0x09c0&&ramword(Registers.S.W+1)!=0x0a05){
            fprintf(motion_gates,",%u,%u,",motion_timeout,Registers.A.B.l);
            for(unsigned n=0;n<8;n++)fprintf(motion_gates,"%02x",Memory.RAM[motion_gate_base+n]);
            fputc('\n',motion_gates);motion_gate_base=0;
        }
        if(pc==0xc1c363&&Registers.X.W==0x700){
            fprintf(motion_frames,"%u,",tick);
            for(unsigned n=0;n<0x280;n++)fprintf(motion_frames,"%02x",Memory.RAM[0x700+n]);
            fputc('\n',motion_frames);
        }
        if(pc==0xc02b10){
            if(special_capture){
                if(!special_steps)special_steps=fopen((output_dir+"/special-steps.bin").c_str(),"wb");
                fwrite(&tick,4,1,special_steps);fwrite(Memory.RAM,1,0x2000,special_steps);
                if(!special_attacks)special_attacks=fopen((output_dir+"/special-attacks.csv").c_str(),"w");
                unsigned descriptor=ramword(0x71c),index=Memory.RAM[descriptor+3],attack=ramword(0x7dc)+index*28;
                fprintf(special_attacks,"%u,",tick);
                for(unsigned n=0;n<16;n++)fprintf(special_attacks,"%02x",Memory.RAM[descriptor+n]);
                fputc(',',special_attacks);
                if(index)for(unsigned n=0;n<28;n++)fprintf(special_attacks,"%02x",Memory.RAM[attack+n]);
                fputc('\n',special_attacks);
            }
            fprintf(motion_steps,"%u,%u,",tick,masks[0]);
            for(unsigned n=0;n<0x280;n++)fprintf(motion_steps,"%02x",Memory.RAM[0x700+n]);
            unsigned ptr=ramword(0x71a);
            fprintf(motion_steps,",%02x%02x%02x%02x\n",Memory.RAM[ptr],Memory.RAM[ptr+1],Memory.RAM[ptr+2],Memory.RAM[ptr+3]);
        }
        if(pc>=0xc00000&&pc<0xc80000&&!motion_seen[pc-0xc00000]){
            motion_seen[pc-0xc00000]=1;
            fprintf(motion_code,"%u,%06x,%u,%u,%u,%u,%u,%u\n",tick,pc,Registers.P.B.l,Registers.DB,Registers.D.W,Registers.A.W,Registers.X.W,Registers.Y.W);
        }
        if(!special_capture)return;
    }
    if(cancel_capture){
        if(!cancel_steps)cancel_steps=fopen((output_dir+"/cancel-steps.csv").c_str(),"w");
        if(!cancel_code)cancel_code=fopen((output_dir+"/cancel-code.csv").c_str(),"w");
        if(!cancel_gates)cancel_gates=fopen((output_dir+"/cancel-gates.csv").c_str(),"w");
        if(pc==0xc02b10){
            cancel_dispatch++;
            fprintf(cancel_steps,"%u,%u,%u,",tick,masks[0],masks[1]);
            for(unsigned n=0;n<0x280;n++)fprintf(cancel_steps,"%02x",Memory.RAM[0x700+n]);
            fputc('\n',cancel_steps);
        }
        if((pc==0xc10e37||pc==0xc10de6||pc==0xc10cd6)&&ramword(0x28)==0x700){
            cancel_gate_pc=pc;
            fprintf(cancel_gates,"%u,%u,%06x,",tick,cancel_dispatch,pc);
            for(unsigned n=0;n<0x100;n++)fprintf(cancel_gates,"%02x",Memory.RAM[0x700+n]);
            fputc('\n',cancel_gates);
        }
        if(cancel_gate_pc&&(pc==0xc10ee4||pc==0xc10ee7||pc==0xc10e20||pc==0xc10e25||pc==0xc10d29||pc==0xc10d2c)){
            fprintf(cancel_gates,"%u,%u,%06x,%u\n",tick,cancel_dispatch,pc,Registers.A.B.l);cancel_gate_pc=0;
        }
        if(pc>=0xc00000&&pc<0xc70000&&!cancel_seen[pc-0xc00000]&&Memory.RAM[0x706]==10){
            cancel_seen[pc-0xc00000]=1;
            fprintf(cancel_code,"%u,%06x,%u,%u,%u,%u,%u,%u\n",tick,pc,Registers.P.B.l,Registers.DB,Registers.D.W,Registers.A.W,Registers.X.W,Registers.Y.W);
        }
        return;
    }
    if(impact_capture){
        if(pc==0xc0a646&&impact_variant){
            unsigned a=ramword(0x28),b=ramword(0x14);
            Memory.RAM[b+0x4f]=impact_variant==1?2:10;
            if(impact_variant==1){Memory.RAM[a+0x3e]=32;Memory.RAM[a+0x3f]=0;Memory.RAM[b+0x3e]=32;Memory.RAM[b+0x3f]=0;}
        }
        if(!impact_steps)impact_steps=fopen((output_dir+"/impact-steps.csv").c_str(),"w");
        if(!impact_trace)impact_trace=fopen((output_dir+"/impact-code.csv").c_str(),"w");
        if(!impact_changes)impact_changes=fopen((output_dir+"/impact-changes.csv").c_str(),"w");
        if(pc==0xc02b10){
            impact_dispatch++;
            fprintf(impact_steps,"%u",tick);
            for(unsigned b: {0x700u,0x980u}){
                fputc(',',impact_steps);
                for(unsigned n=0;n<0x100;n++)fprintf(impact_steps,"%02x",Memory.RAM[b+n]);
            }
            fputc('\n',impact_steps);
        }
        for(unsigned n: {5u,6u,7u,0x2eu,0x30u,0x31u,0x3au,0x3eu,0x3fu,0x43u,0x45u,0x4eu,0x4fu,0x6cu,0x8fu,0xc3u}){
            unsigned v=Memory.RAM[0x980+n];
            if(v!=impact_previous[n])fprintf(impact_changes,"%u,%06x,%u,%u,%u,%u\n",tick,impact_previous_pc,n,impact_previous[n],v,impact_dispatch);
            impact_previous[n]=v;
        }
        // Executed instructions retain actual M/X widths; first contact fixture
        // includes the complete reaction path, later fixtures the damage path.
        if(pc==0xc0a356||pc==0xc0a646||pc==0xc0a917){
            char name[80];snprintf(name,sizeof(name),"/%06u-%06x.wram",tick,pc);
            FILE *f=fopen((output_dir+name).c_str(),"wb");fwrite(Memory.RAM,1,131072,f);fclose(f);
        }
        if((pc>=0xc0a356&&pc<=0xc0abcf)||
           ((tick<2520||(tick>=5280&&tick<5400)||(Memory.RAM[0x9c3]==255&&Memory.RAM[0x9b0]))&&Registers.X.W==0x980&&Memory.RAM[0x985]==2)){
            fprintf(impact_trace,"%u,%06x,%u,%u,%u,%u,%u,%u,",tick,pc,Registers.P.B.l,Registers.DB,Registers.D.W,Registers.A.W,Registers.X.W,Registers.Y.W);
            for(unsigned n=0;n<0x30;n++)fprintf(impact_trace,"%02x",Memory.RAM[n]);
            fprintf(impact_trace,",%u\n",impact_dispatch);
        }
        impact_previous_pc=pc;
        return;
    }
    if(normals_capture&&pc==0xc09f43){
        if(!normal_trace)normal_trace=fopen((output_dir+"/normal-dispatch.csv").c_str(),"w");
        unsigned ptr=ramword(0x71a),desc=ramword(0x71c);
        fprintf(normal_trace,"%u,%u,%u,%u,%u,%u,%u,%u,",tick,Memory.RAM[0x706],Memory.RAM[0x707],ptr,Memory.RAM[0x71e],Memory.RAM[0x71f],desc,Memory.RAM[0x72e]);
        for(unsigned n=0;n<4;n++)fprintf(normal_trace,"%02x",Memory.RAM[ptr+n]);
        fputc(',',normal_trace);
        for(unsigned n=0;n<16;n++)fprintf(normal_trace,"%02x",Memory.RAM[desc+n]);
        fprintf(normal_trace,"\n");
    }
    if(((pc&0xffff)==0x5b5a||(pc&0xffff)==0x5c7b) && (Registers.X.W==0x700||Registers.X.W==0x980)){
        if(!origin_trace)origin_trace=fopen((output_dir+"/origins.csv").c_str(),"w");
        unsigned b=Registers.X.W;
        unsigned *o=draw_origin[b==0x980];
        o[0]=ramword(b+9)-ramword(0x1589);o[1]=ramword(b+12)+ramword(0x158c)-47;
        o[2]=Memory.RAM[b+0x21];o[3]=Memory.RAM[b+0x13];
        fprintf(origin_trace,"%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",tick,b,ramword(0),ramword(2),Memory.RAM[b+0x21],Memory.RAM[b+0x13],ramword(b+9),ramword(b+12),ramword(0x1589),ramword(0x158c),Memory.RAM[b+1]);
    }
    if(scheduler_check){
        if(pc==0xc00102||pc==0xc0014d||pc==0xc00163||pc==0xc02a2f||pc==0xc02a32||pc==0xc02b10||pc==0xc06362){
            if(!clock_trace)clock_trace=fopen((output_dir+"/clock.csv").c_str(),"w");
            fprintf(clock_trace,"%u,%06x,%u,%d,%u,%u,%u,%u,%u,%u,%u,%u\n",tick,pc,CPU.V_Counter,CPU.Cycles,Memory.RAM[0xa1],Registers.A.W,Memory.RAM[0x1a99],Memory.RAM[0x1a96],Memory.RAM[0x1a9a],Memory.RAM[0x1ba1],Memory.RAM[0x1ba2],Registers.S.W);
        }
        if(pc==0xc1c02f||pc==0xc06362||pc==0xc06371||pc==0xc0638c||pc==0xc06393||pc==0xc02b10||pc==0xc02b45){
            if(!scheduler_trace)scheduler_trace=fopen((output_dir+"/scheduler.csv").c_str(),"w");
            fprintf(scheduler_trace,"%u,%06x,%02x,%u,%u,%u,%u,%u,%u,%u,%u,%u",tick,pc,Registers.DB,
                    Memory.RAM[0xf4],Memory.RAM[0x1ba1],Memory.RAM[0x1ba2],Memory.RAM[0x1a97],
                    Memory.RAM[0x1a98],Memory.RAM[0x1a9a],Memory.RAM[0x1b9c],Memory.RAM[0x1d78],Registers.X.W);
            fprintf(scheduler_trace,",%u",Registers.A.W);
            fprintf(scheduler_trace,"\n");
        }
        return;
    }
    if(collision_check){
        if(pc==0xc1ed3f){
            unsigned b=ramword(0x28);
            unsigned v[]={tick,b,Memory.RAM[b+0xee],ramword(b+0xf6),
                          ramword(b+0x1a),Memory.RAM[b+0x1e],Memory.RAM[b+0x1f],0};
            unsigned ptr=ramword(b+0x1a)+4+(Memory.RAM[b+0xee]-0x7e)*65536;
            v[7]=ramword(ptr);memcpy(timer_values,v,sizeof(v));timer_pending=true;
        }
        if(pc==0xc1ed81&&timer_pending){
            if(!timer_trace)timer_trace=fopen((output_dir+"/timer-check.csv").c_str(),"w");
            for(unsigned i=0;i<8;i++)fprintf(timer_trace,"%u,",timer_values[i]);
            unsigned b=timer_values[1],ptr=ramword(b+0x1a)+(Memory.RAM[b+0xee]-0x7e)*65536;
            fprintf(timer_trace,"%u,%u,%u,%u,%u\n",ramword(b+0x1a),Memory.RAM[b+0x1e],Memory.RAM[b+0x1f],Memory.RAM[ptr],Memory.RAM[ptr+1]);
            timer_pending=false;
        }
        if(pc==0xc0abd1){
            unsigned a=ramword(0x28),d=ramword(0x14);
            unsigned ap=ramword(0x1c)+(Memory.RAM[0x1e]-0x7e)*65536;
            unsigned dp=ramword(0x18)+(Memory.RAM[0x1a]-0x7e)*65536;
            if(ap+4>131072||dp+4>131072){fprintf(stderr,"Unexpected collision bank\n");exit(4);}
            unsigned v[]={tick,a,d,ramword(a+9),ramword(a+12),Memory.RAM[a+0x13],
                         ramword(d+9),ramword(d+12),Memory.RAM[d+0x13]};
            memcpy(collision_values,v,sizeof(v));
            for(unsigned i=0;i<4;i++){collision_values[9+i]=Memory.RAM[ap+i];collision_values[13+i]=Memory.RAM[dp+i];}
        }
        if(pc==0xc0acd3){
            if(!collision_trace)collision_trace=fopen((output_dir+"/collision-check.csv").c_str(),"w");
            for(unsigned i=0;i<17;i++)fprintf(collision_trace,"%u,",collision_values[i]);
            fprintf(collision_trace,"%u\n",!!(ICPU._Negative&128));
        }
        return;
    }
    if(pc!=0xc1ed3f&&pc!=0xc1edb2&&pc!=0xc0abd1&&pc!=0xc0acd3)return;
    if(!instruction_trace)instruction_trace=fopen((output_dir+"/instructions.csv").c_str(),"w");
    fprintf(instruction_trace,"%u,%06x,%02x,%04x,%04x,%04x,%04x,%02x",tick,
            pc,Registers.DB,Registers.D.W,Registers.X.W,Registers.Y.W,Registers.A.W,ICPU._Negative);
    for(unsigned i=0x10;i<0x2c;i++)fprintf(instruction_trace,",%02x",Memory.RAM[i]);
    fprintf(instruction_trace,"\n");
}
static SPPU visible_ppu;
static unsigned char visible_vram[65536],visible_wram[131072];
void sfa_capture_begin_cpp(){
    visible_ppu=PPU;memcpy(visible_vram,Memory.VRAM,65536);memcpy(visible_wram,Memory.RAM,sizeof(visible_wram));
    memcpy(visible_origin,draw_origin,sizeof(visible_origin));
}
static void capture(const std::string& base);
static bool environment(unsigned cmd, void *data) {
    switch(cmd) {
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char**)data="."; return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
    case RETRO_ENVIRONMENT_SET_VARIABLES:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
    case RETRO_ENVIRONMENT_SET_GEOMETRY: return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool*)data=false; return true;
    default:return false;
    }
}
static void video(const void* data,unsigned w,unsigned h,size_t pitch) {
    if(!data)return;
    width=w;height=h;pixels.resize(w*h);
    for(unsigned y=0;y<h;y++) memcpy(&pixels[y*w],(const char*)data+y*pitch,w*2);
    if((tick<capture_start&&tick%300==299)||tick>=capture_start){char name[64];snprintf(name,sizeof(name),"/%06u",tick);capture(output_dir+name);}
}
static void audio(int16_t,int16_t){}
static size_t audio_batch(const int16_t*,size_t n){return n;}
static void poll(){}
static int16_t input(unsigned port,unsigned,unsigned,unsigned id){return port<2&&id<16?((masks[port]>>id)&1):0;}
static void write(const std::string& path,const void* data,size_t n){FILE*f=fopen(path.c_str(),"wb");if(!f){perror(path.c_str());exit(2);}fwrite(data,1,n,f);fclose(f);}
static void capture(const std::string& base){
    if(presentation_art&&(tick<2400||(tick-2400)%30!=12))return;
    if(presentation_capture&&!presentation_art){
        unsigned pose=visible_origin[0][2]+visible_origin[1][2]*256;
        static unsigned last=65535,age;
        age=pose==last?age+1:1;last=pose;
        if(age!=3&&tick%120)return;
    }
    if(sagat_capture){
        unsigned pose=visible_origin[0][2]+visible_origin[0][3]*256;
        static unsigned last=65535,age;
        age=pose==last?age+1:1;last=pose;
        if(special_fixture==10){if(tick<9600||tick>9690)return;}else if(age!=1&&age!=3)return;
    }
    if(reaction_capture&&special_fixture==9){
        unsigned age=(tick-2400)%40;if(tick<2400||age<8||age>10)return;
    }else if(reaction_capture||(super_capture&&special_fixture==8)){
        unsigned pose=visible_origin[1][2];
        reaction_pose_age=pose==reaction_last_pose?reaction_pose_age+1:1;
        reaction_last_pose=pose;
        // The OAM/tile transfer trails the logical draw request. Only export
        // a stable pose; one-field transition captures can show the old tiles.
        unsigned reaction=visible_wram[0x9c3];
        if(visible_wram[0x985]!=2||reaction_pose_age<3||reaction_pose_seen[pose]||
           reaction==12||reaction==13||(reaction>=20&&reaction<=23))return;
        reaction_pose_seen[pose]=true;
    }
    if(collision_check&&!motion_visual)return;
    if(motion_visual&&(tick<2400||(!special_capture&&!(((tick-2400)/150)<9||((tick-2400)/150>=18&&(tick-2400)/150<=20)))))return;
    if(normals_capture && (tick<2400 || (tick-2400)%90>=70))return;
    const SPPU &PPU=visible_ppu;
    if(!combat_capture||motion_visual){
    write(base+".vram",visible_vram,65536);
    write(base+".cgram",PPU.CGDATA,512);
    write(base+".oam",PPU.OAMData,544);
    write(base+".rgb565",pixels.data(),pixels.size()*2);
    }
    write(base+".wram",visible_wram,reference_capture?sizeof(visible_wram):8192);
    FILE*f=fopen((base+".json").c_str(),"w");
    fprintf(f,"{\"frame\":%u,\"width\":%u,\"height\":%u,\"mode\":%u,\"obj_base\":%u,\"obj_select\":%u,\"obj_size\":%u,\"main\":%u,\"bg\":[",tick,width,height,PPU.BGMode,PPU.OBJNameBase,PPU.OBJNameSelect,PPU.OBJSizeSelect,Memory.FillRAM[0x212c]);
    for(int i=0;i<4;i++)fprintf(f,"%s{\"map\":%u,\"tiles\":%u,\"size\":%u,\"tile_size\":%u,\"x\":%u,\"y\":%u}",i?",":"",PPU.BG[i].SCBase,PPU.BG[i].NameBase,PPU.BG[i].SCSize,PPU.BG[i].BGSize,PPU.BG[i].HOffset,PPU.BG[i].VOffset);
    fprintf(f,"],\"input_p1\":%u,\"input_p2\":%u,\"reference_capture\":%s,\"draw_origins\":[[%u,%u,%u,%u],[%u,%u,%u,%u]]}\n",masks[0],masks[1],reference_capture?"true":"false",visible_origin[0][0],visible_origin[0][1],visible_origin[0][2],visible_origin[0][3],visible_origin[1][0],visible_origin[1][1],visible_origin[1][2],visible_origin[1][3]);fclose(f);
}
int main(int argc,char**argv){
    if(argc<4){fprintf(stderr,"capture ROM output_dir frames [capture_start] [p1_id] [p2_id] [--walk|--timing|--combat|--collision-check|--scheduler] [raw_speed_override]\n");return 2;}
    FILE*f=fopen(argv[1],"rb");if(!f)return 2;fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);std::vector<unsigned char>rom(n);fread(rom.data(),1,n,f);fclose(f);
    retro_set_environment(environment);retro_set_video_refresh(video);retro_set_audio_sample(audio);retro_set_audio_sample_batch(audio_batch);retro_set_input_poll(poll);retro_set_input_state(input);retro_init();
    retro_game_info info={};info.path=argv[1];info.data=rom.data();info.size=rom.size();if(!retro_load_game(&info))return 3;
    unsigned total=atoi(argv[3]),start=argc>4?atoi(argv[4]):1800;
    output_dir=argv[2];capture_start=start;
    int p1=argc>5?atoi(argv[5]):0,p2=argc>6?atoi(argv[6]):5;
    sagat_capture=argc>7&&std::string(argv[7])=="--sagat";
    super_capture=argc>7&&std::string(argv[7])=="--supers";
    bool walk=argc>7&&std::string(argv[7])=="--walk";
    air_capture=argc>7&&std::string(argv[7])=="--air-specials";
    reaction_capture=argc>7&&std::string(argv[7])=="--reactions";
    special_capture=sagat_capture||super_capture||reaction_capture||air_capture||(argc>7&&std::string(argv[7])=="--specials");
    special_fixture=special_capture&&argc>8?atoi(argv[8]):0;
    if(air_capture&&argc>9)air_delay=atoi(argv[9]);
    motion_capture=special_capture||(argc>7&&std::string(argv[7])=="--motions");
    motion_visual=sagat_capture||(super_capture&&special_fixture==8)||reaction_capture||(motion_capture&&argc>8&&(std::string(argv[8])=="visual"||special_capture&&special_fixture==0));
    cancel_capture=argc>7&&std::string(argv[7])=="--cancels";
    if(cancel_capture&&argc>8)cancel_offset=atoi(argv[8]);
    impact_capture=special_capture||(argc>7&&std::string(argv[7])=="--impacts");
    if(impact_capture&&!special_capture&&argc>8)impact_variant=atoi(argv[8]);
    if(special_capture&&!air_capture&&special_fixture>=3&&special_fixture<=4)impact_variant=special_fixture-2;
    normals_capture=argc>7&&(std::string(argv[7])=="--normals"||std::string(argv[7])=="--normals-trace");
    scheduler_check=argc>7&&std::string(argv[7])=="--scheduler";
    if(scheduler_check&&argc>8)scheduler_override=atoi(argv[8]);
    collision_check=motion_capture||cancel_capture||impact_capture||scheduler_check||(argc>7&&(std::string(argv[7])=="--collision-check"||std::string(argv[7])=="--normals-trace"));
    combat_capture=collision_check||(argc>7&&std::string(argv[7])=="--combat");
    reference_capture=normals_capture||combat_capture||(argc>7&&std::string(argv[7])=="--timing");
    presentation_art=argc>7&&std::string(argv[7])=="--presentation-art";
    presentation_capture=presentation_art||(argc>7&&std::string(argv[7])=="--presentation");
    if(presentation_art){FILE*f=fopen(argv[8],"r");unsigned p;while(fscanf(f,"%u",&p)==1)presentation_poses.push_back(p);fclose(f);}
    if(presentation_capture){reference_capture=motion_capture=true;combat_capture=collision_check=false;}
    const unsigned attacks[]={1,9,10,0,8,11};
    std::vector<unsigned char> initial;
    for(tick=0;tick<total;tick++){
        Memory.RAM[0x7a2]=p1;Memory.RAM[0xa22]=p2;
        masks[0]=masks[1]=0;
        if(tick<1800){if(tick%60<8)masks[0]|=1<<3;if(tick%40<12)masks[0]|=1<<1;if(walk||reference_capture)masks[1]=masks[0];}
        else if(tick<2400){}
        else if(presentation_capture){
            if(presentation_art){
                if(tick==2400){unsigned p=ramword(0x71a);while(!(Memory.RAM[p+1]&128))p+=4;presentation_idle=ramword(0x7f6)+ramword(p+4);}
                unsigned phase=(tick-2400)/30;
                if(phase<presentation_poses.size()){
                    for(unsigned p=presentation_idle;;p+=4){Memory.RAM[p+2]=presentation_poses[phase];if(Memory.RAM[p+1]&128)break;}
                    Memory.RAM[0x71e]=1;
                }
            }else{
                if(tick==2400){Memory.RAM[0x9be]=1;Memory.RAM[0x9bf]=0;unsigned x=ramword(0x709)+32;Memory.RAM[0x989]=x;Memory.RAM[0x98a]=x>>8;}
                if(tick>=2420&&tick<2600&&(tick%40)<2)masks[0]=1<<9;
            }
        }
        else if(reference_capture){
            if(tick==2400){initial.resize(retro_serialize_size());retro_serialize(initial.data(),initial.size());}
            if(sagat_capture){
                unsigned phase=(tick-2400)/360,s=(tick-2400)%360;
                if(special_fixture==12)phase+=30;
                if(special_fixture==13)phase+=42;
                if(s==0)retro_unserialize(initial.data(),initial.size());
                Memory.RAM[0xf4]=0;
                if(tick==2400){FILE*f=fopen((output_dir+"/initial.wram").c_str(),"wb");fwrite(Memory.RAM,1,131072,f);fclose(f);}
                if(phase==1&&s>=10&&s<100)masks[0]=1<<7;
                if(phase==2&&s>=10&&s<100)masks[0]=1<<6;
                if(phase==3&&s>=10)masks[0]=1<<5;
                if((phase==4||phase==5)&&s==10)masks[0]=(1<<4)|(phase==5?1<<7:0);
                if(phase>=6&&phase<30){
                    unsigned kind=(phase-6)/6,button=attacks[(phase-6)%6];
                    if(kind==1)masks[0]=1<<5;
                    if(kind>=2&&s==10)masks[0]=(1<<4)|(kind==3?1<<7:0);
                    if(s==(kind>=2?22u:10u))masks[0]|=1<<button;
                }
                if(phase>=30){
                    unsigned kind=(phase-30)/3,strength=(phase-30)%3;
                    unsigned punch=attacks[strength],kick=attacks[3+strength];
                    if(phase>=42&&s==0){Memory.RAM[0x7be]=144;Memory.RAM[0x7bf]=0;}
                    if(p1==12){
                        if(kind==1){
                            if(s==126)masks[0]=1<<7;
                            if(s==128)masks[0]=1<<5;
                            if(s>=130&&s<=132)masks[0]=(1<<5)|(1<<7);
                            if(s==132)masks[0]|=1<<punch;
                        }else{
                            unsigned dir=kind==2?6:7;
                            if(s==126||(kind>=4&&s==132))masks[0]=1<<5;
                            if(s==128||(kind>=4&&s==134))masks[0]=(1<<5)|(1<<dir);
                            if(s==130||(kind>=4&&s==136))masks[0]=1<<dir;
                            if(kind<4&&s==130)masks[0]|=1<<(kind==2?kick:punch);
                            if(kind>=4&&s==136)for(unsigned n=0;n<=strength;n++)masks[0]|=1<<attacks[(kind==5?3:0)+n];
                        }
                    }else if(p1==17||p1==7||p1==10){
                        unsigned button=kind==1||kind==3||kind==5?kick:punch;
                        if(p1==10){
                            bool vertical=kind==2||kind==3;
                            unsigned back=1<<(vertical?5:6),forward=1<<(vertical?4:7);
                            if(s>=10&&s<130)masks[0]=back;
                            if(s>=130&&s<=138)masks[0]=forward;
                            if(kind>=4){
                                if(s>=132&&s<134)masks[0]=back;
                                if(s==136)for(unsigned n=0;n<=strength;n++)masks[0]|=1<<attacks[(kind==4?0:3)+n];
                            }else if(s==132)masks[0]|=1<<(kind==2?kick:kind==3?punch:button);
                            if(kind==3&&s==160)masks[0]=1<<punch;
                        }else if(p1==17&&kind==0){
                            if(s>=80&&s<=104&&!(s%2))masks[0]=1<<punch;
                        }else if(p1==17&&kind==1){
                            if(s==126)masks[0]=1<<7;
                            if(s==128)masks[0]=1<<5;
                            if(s>=130&&s<=134)masks[0]=(1<<5)|(1<<7);
                            if(s==132)masks[0]|=1<<kick;
                            if(s>=150&&s<=190&&s%6==0)masks[0]=1<<kick;
                        }else{
                            unsigned dir=(p1==17?kind==5:kind==2||kind==3)?6:7;
                            if(s==126||(kind>=4&&s==132))masks[0]=1<<5;
                            if(s==128||(kind>=4&&s==134))masks[0]=(1<<5)|(1<<dir);
                            if(s==130||(kind>=4&&s==136))masks[0]=1<<dir;
                            if(kind<4&&s==130)masks[0]|=1<<button;
                            if(kind>=4&&s==136)for(unsigned n=0;n<=strength;n++)masks[0]|=1<<attacks[(p1==17||kind==4?0:3)+n];
                            if(p1==7&&kind==1&&s==160)masks[0]=1<<kick;
                        }
                    }else if(p1==3){
                        bool vertical=kind==2||kind==3||kind==5;
                        unsigned charge=vertical?5:6,release=vertical?4:7;
                        if(s>=10&&s<130)masks[0]=1<<charge;
                        if(s>=130&&s<=134)masks[0]=1<<release;
                        if(kind>=4){
                            if(s==132)masks[0]=1<<charge;
                            if(s==134){masks[0]=1<<release;for(unsigned n=0;n<=strength;n++)masks[0]|=1<<attacks[(kind==4?0:3)+n];}
                        }else if(s==132)masks[0]|=1<<(kind<2?punch:kick);
                    }else if(p1==4){
                        if(kind==0){
                            if(s==126)masks[0]=1<<7;
                            if(s==127)masks[0]=(1<<7)|(1<<5);
                            if(s==128)masks[0]=1<<5;
                            if(s==129)masks[0]=(1<<5)|(1<<6);
                            if(s==130)masks[0]=(1<<6)|(1<<punch);
                        }else if(kind==1){if(s>=80&&s<=100&&!(s%2))masks[0]=1<<kick;}
                        else if(kind==2){if(s>=10&&s<130)masks[0]=1<<5;if(s>=130&&s<=134)masks[0]=1<<4;if(s==132)masks[0]|=1<<kick;}
                        else if(kind==3){
                            if(s==126)masks[0]=1<<7;
                            if(s==127)masks[0]=(1<<7)|(1<<5);
                            if(s==128)masks[0]=1<<5;
                            if(s==129)masks[0]=(1<<5)|(1<<6);
                            if(s==130)masks[0]=(1<<6)|(1<<kick);
                        }else if(kind==5){
                            if(s>=10&&s<130)masks[0]=1<<6;
                            if(s==130||s==134)masks[0]=1<<7;
                            if(s==132)masks[0]=1<<6;
                            if(s==134)for(unsigned n=0;n<=strength;n++)masks[0]|=1<<attacks[3+n];
                        }else if(kind==6){
                            if(s>=10&&s<130)masks[0]=(1<<5)|(1<<6);
                            if(s==130)masks[0]=(1<<5)|(1<<7);
                            if(s==132)masks[0]=(1<<5)|(1<<6);
                            if(s==134){masks[0]=(1<<4)|(1<<7);for(unsigned n=0;n<=strength;n++)masks[0]|=1<<attacks[3+n];}
                        }else{
                            if(s==126||s==130)masks[0]=1<<5;
                            if(s==127||s==132)masks[0]=(1<<5)|(1<<7);
                            if(s==128||s==134)masks[0]=1<<7;
                            if(s==134)for(unsigned n=0;n<=strength;n++)masks[0]|=1<<attacks[(kind==4?0:3)+n];
                        }
                    }
                    if(phase>=42&&(p1==3||p1==4)){
                        bool vertical=(p1==3?kind==5:kind==6);
                        bool charged=p1==3||kind!=4;
                        if(charged){
                            masks[0]=0;
                            unsigned back=vertical?(1<<5)|(1<<6):1<<6;
                            unsigned forward=vertical?(1<<5)|(1<<7):1<<7;
                            unsigned finish=vertical?(1<<4)|(1<<7):1<<7;
                            if(s>=10&&s<130)masks[0]=back;
                            if(s>=130&&s<132)masks[0]=forward;
                            if(s>=132&&s<134)masks[0]=back;
                            if(s>=134&&s<=138)masks[0]=finish;
                            if(s==136)for(unsigned n=0;n<=strength;n++)masks[0]|=1<<attacks[(p1==3&&kind==4?0:3)+n];
                        }
                    }
                }
            }else if(motion_capture){
                unsigned period=super_capture?360:reaction_capture?220:150;
                unsigned phase=(tick-2400)/period,s=(tick-2400)%period;
                if(s==0)retro_unserialize(initial.data(),initial.size());
                Memory.RAM[0xf4]=0;
                if(special_capture){
                    if(s==0&&(special_fixture||reaction_capture)){unsigned x=ramword(0x709)+(special_fixture==7?16:32);Memory.RAM[0x989]=x;Memory.RAM[0x98a]=x>>8;Memory.RAM[0x988]=0;}
                    if(special_fixture==2)masks[1]=1<<7;
                }
                if(phase==0&&s==0){FILE *f=fopen((output_dir+"/initial.wram").c_str(),"wb");fwrite(Memory.RAM,1,131072,f);fclose(f);}
                if(super_capture&&phase>=6){
                    if(s==10){Memory.RAM[0x985]=2;Memory.RAM[0x986]=Memory.RAM[0x987]=0;Memory.RAM[0x9c3]=11;Memory.RAM[0x9c4]=2;Memory.RAM[0x9c5]=Memory.RAM[0x9b7]=Memory.RAM[0x9ae]=0;}
                }else if(super_capture){
                    unsigned kind=phase/3,button=attacks[(kind?3:0)+phase%3],back=kind&&p1==0?6:7;
                    if(s==0){Memory.RAM[0x7be]=144;Memory.RAM[0x7bf]=0;}
                    if(s==10||s==14)masks[0]=1<<5;
                    if(s==11||s==15)masks[0]=(1<<5)|(1<<back);
                    if(s==12||s==16)masks[0]=1<<back;
                    if(s==16)for(unsigned n=0;n<=phase%3;n++)masks[0]|=1<<attacks[(kind?3:0)+n];
                }else if(reaction_capture){
                    unsigned move=phase%22;
                    if(special_fixture==5)masks[1]=s==4?1<<4:1<<7;
                    if(special_fixture==6)masks[1]=1<<5;
                    if(special_fixture==2&&move>=15&&move<21)masks[1]|=1<<5;
                    if(phase>=22&&s==4)masks[1]=1<<4;
                    if(move<9){
                        unsigned kind=move/3,button=attacks[(kind==2?3:0)+move%3];
                        if(s==10)masks[0]=kind==1?1<<7:1<<5;
                        if(s==11)masks[0]=kind==1?1<<5:(1<<5)|(1<<(kind==2?6:7));
                        if(s==12)masks[0]=(kind==1?(1<<5)|(1<<7):1<<(kind==2?6:7))|(1<<button);
                    }else if(move<21){
                        if(move>=15)masks[0]=1<<5;
                        if(s==10)masks[0]|=1<<attacks[(move-9)%6];
                    }else{
                        if(s==1)masks[0]=(1<<4)|(1<<7);
                        if(s==18)masks[0]=1<<9;
                    }
                }else if(air_capture){
                    unsigned dir=(phase/3)%3,start=18+(phase/9)*12+air_delay;
                    if(s==10)masks[0]=(1<<4)|(dir==1?1<<7:dir==2?1<<6:0);
                    if(s==start)masks[0]=1<<5;
                    if(s==start+1)masks[0]=(1<<5)|(1<<6);
                    if(s==start+2)masks[0]=(1<<6)|(1<<attacks[3+phase%3]);
                }else if(phase<18||phase>=24){
                    unsigned kind=phase<18?phase/6:(phase-24)/3;
                    unsigned button=attacks[phase<18?phase%6:(phase-24)%3];
                    unsigned start=phase<18?10:60;
                    if(s==start)masks[0]=kind==1?1<<7:1<<5;
                    if(s==start+1)masks[0]=kind==1?1<<5:(1<<5)|(1<<(kind==2?6:7));
                    if(s==start+2)masks[0]=kind==1?(1<<5)|(1<<7):1<<(kind==2?6:7);
                    if(phase<18){if(s==12)masks[0]|=1<<button;}
                    else if(s>=3&&s<start+2)masks[0]|=1<<button;
                }else{
                    unsigned dir=(phase-18)%3;
                    if(s==10||(phase>=21&&s>=10))masks[0]=(1<<4)|(dir==1?1<<7:dir==2?1<<6:0);
                }
            }else if(cancel_capture){
                unsigned phase=(tick-2400)/100,s=(tick-2400)%100;
                unsigned move=phase%12,contact=(phase/12)%3,command=phase/36;
                if(s==0)retro_unserialize(initial.data(),initial.size());
                Memory.RAM[0xf4]=0;
                if(move>=6)masks[0]=1<<5;
                if(s==10)masks[0]|=1<<attacks[move%6];
                unsigned start=10+cancel_offset;
                if(command<2&&s>=start&&s<=start+2){
                    masks[0]=command==0?(s==start?1<<5:s==start+1?(1<<5)|(1<<7):1<<7):
                        (s==start?1<<7:s==start+1?1<<5:(1<<5)|(1<<7));
                    if(s==start+2)masks[0]|=1<<1;
                }
                if(command>=2&&s==start+2)masks[0]=(move<6?1<<5:0)|(1<<attacks[(move%3+(command==3))%3]);
                if(contact==2)masks[1]=(1<<7)|(move>=6?1<<5:0);
                if(contact&&s<=40&&Memory.RAM[0x985]!=2){
                    unsigned x=ramword(0x709)+(special_fixture==7?16:32);Memory.RAM[0x989]=x;Memory.RAM[0x98a]=x>>8;Memory.RAM[0x988]=0;
                }
            }else if(impact_capture){
                unsigned phase=(tick-2400)/120,s=(tick-2400)%120;
                unsigned move=phase%24,group=move/6;bool guard=phase>=24;
                if(s==0)retro_unserialize(initial.data(),initial.size());
                Memory.RAM[0xf4]=0;
                if(group==1)masks[0]=1<<5;
                if(group>=2&&s<2)masks[0]=(1<<4)|(group==3?1<<7:0);
                if(s==(group>=2?(impact_variant?38u:30u):10u))masks[0]|=1<<attacks[move%6];
                if(guard)masks[1]=(1<<7)|(group==1?1<<5:0);
                // Keep the defender within reach before contact; release on hit.
                if(s<=40&&Memory.RAM[0x985]!=2){
                    unsigned x=ramword(0x709)+(special_fixture==7?16:32);
                    Memory.RAM[0x989]=x;Memory.RAM[0x98a]=x>>8;Memory.RAM[0x988]=0;
                }
            }else if(normals_capture){
                unsigned phase=(tick-2400)/90,s=(tick-2400)%90,group=phase/6;
                if(s==0)retro_unserialize(initial.data(),initial.size());
                if(group==1)masks[0]=1<<5;
                if(group>=2&&s<2)masks[0]=(1<<4)|(group==3?1<<7:0);
                if(s==10)masks[0]|=1<<attacks[phase%6];
                Memory.RAM[0xf4]=0; // original zero-extra-update setting
            }else{
            unsigned phase=(tick-2400)/150,s=(tick-2400)%150;
            if(s==0)retro_unserialize(initial.data(),initial.size());
            // Libretro button IDs, not inferred move names or frame data.
            if(phase==1&&s==0)masks[0]=1<<1;
            if(phase==2&&s==0)masks[0]=1<<10;
            if(phase==3){if(s<30)masks[0]=1<<5;if(s==8)masks[0]|=1<<1;}
            if(phase==4&&s==0)masks[0]=1<<4;
            if(phase==5&&s==0)masks[0]=(1<<4)|(1<<7);
            if(phase==6&&s<30)masks[0]=1<<7;
            if(phase==7&&s<30)masks[0]=1<<6;
            if(phase>=8&&phase<32){
                unsigned group=(phase-8)/6,button=attacks[(phase-8)%6];
                // Explicit controlled spacing fixtures; original ROM is unchanged.
                if(s==0&&group>=1&&group<=2){
                    Memory.RAM[0x989]=241;Memory.RAM[0x98a]=0;
                    Memory.RAM[0x988]=0;
                }
                if(group==2)masks[1]=1<<7; // P2 away from P1 at this fixture's initial facing.
                if(group==3)masks[0]=1<<5;
                if(s==10)masks[0]|=1<<button;
            }
            }
        }
        else if(walk){masks[0]=1<<(((tick-2400)/60)%2?6:7);}
        else {
            if(tick==2400){initial.resize(retro_serialize_size());retro_serialize(initial.data(),initial.size());}
            unsigned t=tick-2400,phase=t/150,s=t%150;
            if(s==0)retro_unserialize(initial.data(),initial.size());
            if(phase<6&&s<8)masks[0]=1<<attacks[phase];
            else if(phase<12){masks[0]=1<<5;if(s<8)masks[0]|=1<<attacks[phase-6];}
            else if(phase<18){if(s<8)masks[0]=1<<4;if(s>=15&&s<23)masks[0]|=1<<attacks[phase-12];}
            else if(phase==18&&s<40)masks[0]=1<<7;
            else if(phase==19&&s<40)masks[0]=1<<6;
            else if(phase>=20&&phase<26){
                if(s<4)masks[0]=1<<5;else if(s<8)masks[0]=(1<<5)|(1<<7);else if(s<14)masks[0]=(1<<7)|(1<<attacks[phase-20]);
            }
            else if(phase>=26&&phase<32){
                if(s<4)masks[0]=1<<7;else if(s<8)masks[0]=1<<5;else if(s<14)masks[0]=(1<<7)|(1<<5)|(1<<attacks[phase-26]);
            }
            else if(phase>=32&&phase<38){
                if(s<4)masks[0]=1<<5;else if(s<8)masks[0]=(1<<5)|(1<<6);else if(s<14)masks[0]=(1<<6)|(1<<attacks[phase-32]);
            }
            else if(phase>=38&&phase<44){
                if(s<35)masks[0]=1<<7;else if(s>=40&&s<48)masks[0]=(1<<7)|(1<<attacks[phase-38]);
            }
            else if(phase>=44&&phase<50){
                if(s<8)masks[0]=(1<<7)|(1<<4);if(s>=15&&s<23)masks[0]|=1<<attacks[phase-44];
            }
        }
        if(scheduler_check&&tick>=2400&&scheduler_override>=0)Memory.RAM[0xf4]=(unsigned char)scheduler_override;
        if(sagat_capture&&special_fixture==9){
            static unsigned held[256]={};unsigned pose=Memory.RAM[0x721];
            if((pose==86||pose==91||pose==93)&&held[pose]++<8)Memory.RAM[0x71e]=8;
        }
        if(reaction_capture&&special_fixture==9&&tick>=2400){
            const unsigned poses[]={25,29,30,35,36,37,38,115,116};
            unsigned phase=(tick-2400)/40;
            if(phase<9){masks[0]=masks[1]=0;Memory.RAM[0x985]=0;Memory.RAM[0x986]=0;Memory.RAM[0x987]=2;for(unsigned q=0x1818e;q<=0x1819a;q+=4)Memory.RAM[q+2]=poses[phase];Memory.RAM[0x99e]=1;Memory.RAM[0x993]=0;}
        }
        retro_run();
    }
    retro_unload_game();retro_deinit();return 0;
}


