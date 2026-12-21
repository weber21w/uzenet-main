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
static void video(const void*,unsigned,unsigned,size_t){}
static void audio(int16_t,int16_t){}
static size_t audio_batch(const int16_t*,size_t n){return n;}
static void poll(){}
static int16_t input(unsigned p,unsigned,unsigned,unsigned id){return p<2&&id<16?((pads[p]>>id)&1):0;}
static unsigned previous_src[8]={999,999,999,999,999,999,999,999},previous_env[8],snapshot_number;
static uint64_t previous_sample[8];
static std::map<std::pair<uint64_t,unsigned>,std::string> snapshots;
// Content matters: the driver can replace BRR data without changing SRCN.
// Return zero for an incomplete or unterminated BRR upload.
static uint64_t sample_hash(const unsigned char *spc,unsigned src){
    const unsigned char *ram=spc+256,*dsp=spc+65792;
    unsigned entry=dsp[93]*256+src*4;
    if(entry+1>=65536)return 0;
    unsigned a=ram[entry]+256*ram[entry+1];
    uint64_t h=14695981039346656037ULL;
    for(unsigned n=0;n<6000&&a+9<=65536;n++,a+=9){
        for(unsigned j=0;j<9;j++){h^=ram[a+j];h*=1099511628211ULL;}
        if(ram[a]&1)return h;
    }
    return 0;
}
static void observe(FILE*f,const std::string&folder,const char*stage,unsigned t){
    const bool all=getenv("SFA2_VOICE_ALL_CHANNELS")!=NULL;
    unsigned char spc[SPC_FILE_SIZE];SNES::smp.save_spc(spc);
    for(unsigned c=all?0:6;c<8;c++){
        unsigned src=SNES::dsp.spc_dsp.read(c*16+4),env=SNES::dsp.spc_dsp.read(c*16+8);
        uint64_t hash=env?sample_hash(spc,src):0;
        if(env&&hash&&(src!=previous_src[c]||!previous_env[c]||hash!=previous_sample[c])){
            // A single snapshot can explain repeated triggers of identical data.
            // Include SRCN: the auditor resolves the directory slot from the SPC.
            std::pair<uint64_t,unsigned> key(hash,src);
            auto found=snapshots.find(key);
            std::string name;
            if(found==snapshots.end()){
                char file[64];snprintf(file,sizeof(file),"voice-%05u.spc",snapshot_number++);name=file;
                FILE*s=fopen((folder+"/"+name).c_str(),"wb");fwrite(spc,1,sizeof(spc),s);fclose(s);
                snapshots[key]=name;
            }else name=found->second;
            fprintf(f,"%s,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%s\n",stage,t,c,src,
                SNES::dsp.spc_dsp.read(c*16+2)+256*SNES::dsp.spc_dsp.read(c*16+3),
                Memory.RAM[0x73e]+256*Memory.RAM[0x73f],Memory.RAM[0x9be]+256*Memory.RAM[0x9bf],
                Memory.RAM[0x705],Memory.RAM[0x985],Memory.RAM[0x721],Memory.RAM[0x9a1],name.c_str());
        }
        previous_src[c]=src;previous_env[c]=env;previous_sample[c]=hash;
    }
}
int main(int argc,char**argv){
    if(argc<6||argc>8)return 2; // KO selector, then optional distinct P2 fighter ID.
    FILE*f=fopen(argv[1],"rb");if(!f)return 3;
    fseek(f,0,SEEK_END);std::vector<unsigned char>rom(ftell(f));rewind(f);fread(rom.data(),1,rom.size(),f);fclose(f);
    retro_set_environment(environment);retro_set_video_refresh(video);retro_set_audio_sample(audio);
    retro_set_audio_sample_batch(audio_batch);retro_set_input_poll(poll);retro_set_input_state(input);retro_init();
    retro_game_info info={};info.path=argv[1];info.data=rom.data();info.size=rom.size();if(!retro_load_game(&info))return 4;
    unsigned id=atoi(argv[3]),period=atoi(argv[5]);std::vector<unsigned>inputs;
    f=fopen(argv[4],"r");if(!f)return 5;unsigned v;while(fscanf(f,"%u",&v)==1)inputs.push_back(v);fclose(f);
    FILE*events=fopen((std::string(argv[2])+"/events.csv").c_str(),"w");
    if(getenv("SFA2_VOICE_COMMANDS"))commands=fopen((std::string(argv[2])+"/commands.csv").c_str(),"w");
    unsigned boot_start=getenv("SFA2_VOICE_BOOT_START")?atoi(getenv("SFA2_VOICE_BOOT_START")):1750;
    unsigned boot_stop=getenv("SFA2_VOICE_BOOT_STOP")?atoi(getenv("SFA2_VOICE_BOOT_STOP")):1800;
    unsigned distance=getenv("SFA2_VOICE_DISTANCE")?atoi(getenv("SFA2_VOICE_DISTANCE")):16;
    FILE*steps=getenv("SFA2_VOICE_STEPS")?fopen((std::string(argv[2])+"/steps.csv").c_str(),"w"):NULL;
    FILE*boot_steps=getenv("SFA2_VOICE_BOOT_STEPS")?fopen((std::string(argv[2])+"/boot-steps.csv").c_str(),"w"):NULL;
    FILE*status=getenv("SFA2_VOICE_STATUS")?fopen((std::string(argv[2])+"/status.csv").c_str(),"w"):NULL;
    if(status)status_calls=fopen((std::string(argv[2])+"/status-calls.csv").c_str(),"w");
    for(unsigned t=0;t<2400;t++){
        capture_tick=t;
        Memory.RAM[0x7a2]=id;Memory.RAM[0xa22]=argc==8?atoi(argv[7]):id;pads[0]=pads[1]=0;
        if(t<boot_stop){if(t%60<8)pads[0]|=1<<3;if(t%40<12)pads[0]|=1<<1;pads[1]=pads[0];}retro_run();
        if(t>=boot_start)observe(events,argv[2],"intro",t);
        if(boot_steps&&t>=boot_start){
            fprintf(boot_steps,"%u,",t);
            for(unsigned base=0x700;base<=0x980;base+=0x280){
                for(unsigned n=0;n<256;n++)fprintf(boot_steps,"%02x",Memory.RAM[base+n]);
                fputc(base==0x700?',':'\n',boot_steps);
            }
        }
    }
    std::vector<unsigned char>initial(retro_serialize_size());retro_serialize(initial.data(),initial.size());
    f=fopen((std::string(argv[2])+"/dsp.csv").c_str(),"w");if(!f)return 6;
    for(unsigned t=0;t<inputs.size();t++){
        capture_tick=t;capture_stage="combat";
        if(t%period==0){retro_unserialize(initial.data(),initial.size());Memory.RAM[0x7be]=144;Memory.RAM[0x7bf]=0;}
        if(t%period==40){unsigned x=Memory.RAM[0x709]+256*Memory.RAM[0x70a]+distance;Memory.RAM[0x989]=x;Memory.RAM[0x98a]=x>>8;}
        if(t%period==100&&argc>=7&&atoi(argv[6])){unsigned hp=atoi(argv[6])==1?0x73e:0x9be;Memory.RAM[hp]=1;Memory.RAM[hp+1]=0;}
        Memory.RAM[0xf4]=0;pads[0]=inputs[t]&65535;pads[1]=inputs[t]>>16;retro_run();
        observe(events,argv[2],"combat",t);
        if(steps){
            fprintf(steps,"%u,",t);
            for(unsigned base=0x700;base<=0x980;base+=0x280){
                for(unsigned n=0;n<256;n++)fprintf(steps,"%02x",Memory.RAM[base+n]);
                fputc(base==0x700?',':'\n',steps);
            }
        }
        if(status){
            fprintf(status,"%u,",t);
            for(unsigned base=0x700;base<=0x980;base+=0x280){
                for(unsigned n=0x170;n<=0x17a;n++)fprintf(status,"%02x",Memory.RAM[base+n]);
                fputc(',',status);
            }
            fprintf(status,"%u,%u,%u,%u,%u,%u,%u,%u\n",Memory.RAM[0x1b87],Memory.RAM[0x1aab],Memory.RAM[0x1ab0],Memory.RAM[0x1d7f],
                Memory.RAM[0x7d2],Memory.RAM[0xa52],Memory.RAM[0x704]+256*Memory.RAM[0x705],Memory.RAM[0x984]+256*Memory.RAM[0x985]);
        }
        fprintf(f,"%u,%u,%u,%u",t,Memory.RAM[0x705],Memory.RAM[0x706],Memory.RAM[0x721]);
        for(unsigned j=0;j<128;j++)fprintf(f,",%u",SNES::dsp.spc_dsp.read(j));fputc('\n',f);
        if(t%period==100){
            unsigned char spc[SPC_FILE_SIZE];SNES::smp.save_spc(spc);
            char name[64];snprintf(name,sizeof(name),"/action-%03u.spc",t/period);
            FILE*s=fopen((std::string(argv[2])+name).c_str(),"wb");fwrite(spc,1,sizeof(spc),s);fclose(s);
        }
    }
    fclose(f);fclose(events);if(commands)fclose(commands);if(steps)fclose(steps);if(boot_steps)fclose(boot_steps);if(status)fclose(status);if(status_calls)fclose(status_calls);retro_unload_game();retro_deinit();return 0;
}
