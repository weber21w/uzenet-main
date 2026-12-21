// Controller-driven Custom Combo reference; no frame/video/audio recordings.
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <string>
#include <cstdint>
#include "libretro.h"
#include "snes9x.h"
#include "memmap.h"
static unsigned pads[2],field,prior_pc;
static bool active;
static FILE *changes,*updates,*calls,*code,*recognition;
static FILE *moves,*gates,*selections;
static bool detailed,invulnerable_victim;
static std::vector<unsigned char> rom_bytes;
struct PendingGate {unsigned pc,field,base;unsigned char owner[256],other[64],globals[3];};
static PendingGate gate_pending[2];
static bool seen[0x20000];
static unsigned word(unsigned a){return Memory.RAM[a]+256*Memory.RAM[a+1];}
static unsigned previous[2][6];
static unsigned busbyte(unsigned address){
    unsigned bank=address>>16,low=address&65535;
    if(bank==0x7e||bank==0x7f)return Memory.RAM[address&0x1ffff];
    if((bank&0x7f)<0x40&&low<0x2000)return Memory.RAM[low];
    if(bank>=0xc0)return rom_bytes[address&0x3fffff];
    if(low>=0x8000)return rom_bytes[((bank&63)<<15)|(low&32767)];
    fprintf(stderr,"Unsupported reference bus address %06x\n",address);abort();
}
#ifdef SFA2_CUSTOM_IMPACTS
#include "capture_custom_impact_hooks.h"
#endif
static void move_snapshot(unsigned base,unsigned phase){
    if(base!=0x700)return;
    uint32_t f=field;uint16_t b=base;uint8_t tag[2]={(uint8_t)phase,0};
    fwrite(&f,4,1,moves);fwrite(&b,2,1,moves);fwrite(tag,1,2,moves);
    fwrite(Memory.RAM+base,1,640,moves);
    unsigned bank=Memory.RAM[base+0xee]<<16,ptr=bank|word(base+0x1c);
    unsigned char desc[16],boxes[16]={},attack[28]={};
    for(unsigned i=0;i<16;i++)desc[i]=busbyte(ptr+i);
    for(unsigned slot=0;slot<4;slot++)if(desc[slot]){
        unsigned p=bank|(word(base+0xd6+slot*2)+desc[slot]*(slot==3?28:4));
        for(unsigned n=0;n<4;n++)boxes[slot*4+n]=busbyte(p+n);
        if(slot==3)for(unsigned n=0;n<28;n++)attack[n]=busbyte(p+n);
    }
    fwrite(desc,1,16,moves);fwrite(boxes,1,16,moves);fwrite(attack,1,28,moves);
}
void sfa_capture_begin_cpp(){}
void sfa_instruction_cpp(){
    unsigned pc=Registers.PBPC;
    if(active){
        unsigned x=Registers.X.W;
#ifdef SFA2_CUSTOM_IMPACTS
        custom_impact_instruction(pc);
#endif
        if(detailed){
            unsigned base=word(0x28);
            if(pc==0xc1c02f)move_snapshot(x,0);
            if(pc==0xc1bd9d||pc==0xc1bdb6||pc==0xc1bdd4||pc==0xc1bded||
               pc==0xc1bf7c||pc==0xc1bf8a||pc==0xc1bf9b||pc==0xc1bfa9)move_snapshot(base,1);
            if((pc==0xc1ecf7||pc==0xc1ecd5||pc==0xc1ed13)&&base==0x700)
                fprintf(selections,"%u,%06x,%u,%u,%u,%u,%u,%u\n",field,pc,base,word(0),Memory.RAM[base+0x27],Memory.RAM[base+0x5c],Memory.RAM[base+0xb6],Memory.RAM[base+0x77]);
            int gate=pc==0xc1108c?0:pc==0xc10e37?1:-1;
            if(gate>=0&&base==0x700){
                auto &g=gate_pending[gate];if(g.pc)abort();g.pc=pc;g.field=field;g.base=base;
                for(unsigned n=0;n<256;n++)g.owner[n]=Memory.RAM[base+n];
                unsigned other=word(base+0x2a);for(unsigned n=0;n<64;n++)g.other[n]=Memory.RAM[other+n];
                g.globals[0]=Memory.RAM[0x1b87];g.globals[1]=Memory.RAM[0x1aab];g.globals[2]=Memory.RAM[0x1ab0];
            }
            gate=(pc==0xc110a2||pc==0xc110a5)?0:(pc==0xc10ee4||pc==0xc10ee7)?1:-1;
            if(gate>=0&&gate_pending[gate].pc){
                auto &g=gate_pending[gate];if(g.field!=field||base!=g.base)abort();
                unsigned accepted=gate==0?(pc==0xc110a2):Registers.A.B.l;
                fprintf(gates,"%u,%u,%06x,%06x,%u,",field,base,g.pc,pc,accepted);
                for(unsigned n:g.owner)fprintf(gates,"%02x",n);fprintf(gates,",");
                for(unsigned n:g.other)fprintf(gates,"%02x",n);fprintf(gates,",");
                for(unsigned n:g.globals)fprintf(gates,"%02x",n);fprintf(gates,"\n");g.pc=0;
            }
        }
        if(pc==0xc6111b||pc==0xc6115f||pc==0xc61162){
            unsigned base=word(0x28);
            if(base==0x700||base==0x980)fprintf(recognition,"%u,%06x,%u,%u,%u,%u\n",field,pc,base,Registers.A.B.l,Memory.RAM[base+0x7d],Memory.RAM[0x1d81]);
        }
        if(code&&(detailed?(field%600>=175&&field%600<400):(field%600>=124&&field%600<=130))&&
           ((pc>=0xc10000&&pc<0xc20000)||(pc>=0xc60000&&pc<0xc70000))){
            unsigned key=(pc&65535)+(pc>=0xc60000?65536:0);
            if(!seen[key]){
                seen[key]=true;
                fprintf(code,"%u,%06x,%02x,%02x,%04x,%04x,%04x,",field,pc,Registers.P.B.l,Registers.DB,Registers.A.W,x,Registers.Y.W);
                for(unsigned j=1;j<=16;j++)fprintf(code,"%02x",Memory.RAM[(Registers.S.W+j)&65535]);
                fprintf(code,"\n");
            }
        }
        if((x==0x700||x==0x980)&&(pc==0xc1c1b0||pc==0xc1c1bf||pc==0xc1c388||pc==0xc1c396||
           pc==0xc112de||pc==0xc11362||pc==0xc11129||pc==0xc111b6||pc==0xc1d888||pc==0xc1d8b0||pc==0xc1d924||pc==0xc1d956)){
            fprintf(calls,"%u,%06x,%u,%04x,",field,pc,x,Registers.A.W);
            const unsigned offsets[]={4,5,6,7,0x2c,0x2d,0x2e,0x30,0x59,0x5c,0x6a,0x70,0x71,0x74,0x8f,0xbe,0xbf,0xd2,0xe3,0xed};
            for(unsigned offset:offsets)fprintf(calls,"%02x",Memory.RAM[x+offset]);
            fprintf(calls,",%u,%u,%u,%u,%u,%u\n",Memory.RAM[0xef],Memory.RAM[0x1b87],Memory.RAM[0x1aab],Memory.RAM[0x1ab0],Memory.RAM[0x1d7f],Memory.RAM[0x69]);
        }
        for(unsigned slot=0;slot<2;slot++){
            unsigned base=slot?0x980:0x700;
            unsigned values[]={Memory.RAM[base+0x59],Memory.RAM[base+0x71],Memory.RAM[base+0x74],Memory.RAM[base+0xed],word(base+0xbe),word(base+4)};
            bool changed=false;
            for(unsigned j=0;j<6;j++){changed|=values[j]!=previous[slot][j];previous[slot][j]=values[j];}
            if(changed)fprintf(changes,"%u,%u,%06x,%06x,%u,%u,%u,%u,%u,%u,%04x,%04x,%04x,%02x,%02x,%04x\n",
                field,slot,prior_pc,pc,values[0],values[1],values[2],values[3],values[4],values[5],
                Registers.A.W,Registers.X.W,Registers.Y.W,Registers.P.B.l,Registers.DB,Registers.D.W);
        }
        if(pc==0xc1c02f&&(Registers.X.W==0x700||Registers.X.W==0x980)){
            unsigned b=Registers.X.W;
            fprintf(updates,"%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",field,b,
                word(b+4),Memory.RAM[b+6],Memory.RAM[b+7],Memory.RAM[b+0x21],
                Memory.RAM[b+0x59],Memory.RAM[b+0x71],Memory.RAM[b+0x74],Memory.RAM[b+0xed],
                word(b+0xbe),Memory.RAM[b+0x2e],Memory.RAM[0x1d7f],Memory.RAM[0xf4]);
        }
    }
    prior_pc=pc;
}
static bool environment(unsigned cmd,void *p){
    switch(cmd){
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:*(bool*)p=true;return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:case RETRO_ENVIRONMENT_SET_VARIABLES:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
    case RETRO_ENVIRONMENT_SET_GEOMETRY:return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:*(bool*)p=false;return true;
    default:return false;
    }
}
static void video(const void*,unsigned,unsigned,size_t){}
static void audio(int16_t,int16_t){}
static size_t batch(const int16_t*,size_t n){return n;}
static void poll(){}
static int16_t input(unsigned p,unsigned,unsigned,unsigned n){return p<2&&n<16?(pads[p]>>n)&1:0;}
int main(int argc,char **argv){
    if(argc!=8)return 2; // ROM, directory, inputs, period, meter, gap, fighter
    FILE *f=fopen(argv[1],"rb");if(!f)return 3;
    fseek(f,0,SEEK_END);std::vector<unsigned char>rom(ftell(f));rewind(f);fread(rom.data(),1,rom.size(),f);fclose(f);rom_bytes=rom;
    retro_set_environment(environment);retro_set_video_refresh(video);retro_set_audio_sample(audio);retro_set_audio_sample_batch(batch);
    retro_set_input_poll(poll);retro_set_input_state(input);retro_init();
    retro_game_info info={};info.path=argv[1];info.data=rom.data();info.size=rom.size();if(!retro_load_game(&info))return 4;
    unsigned period=atoi(argv[4]),meter=atoi(argv[5]),gap=atoi(argv[6]),fighter=atoi(argv[7]);
    std::vector<unsigned>stream;f=fopen(argv[3],"r");if(!f)return 5;unsigned value;
    while(fscanf(f,"%u",&value)==1)stream.push_back(value);fclose(f);
    for(unsigned t=0;t<2400;t++){
        Memory.RAM[0x7a2]=fighter;Memory.RAM[0xa22]=fighter?0:1;pads[0]=pads[1]=0;
        if(t<1800){if(t%60<8)pads[0]|=8;if(t%40<12)pads[0]|=2;pads[1]=pads[0];}
        retro_run();
    }
    std::vector<unsigned char>initial(retro_serialize_size());retro_serialize(initial.data(),initial.size());
    std::string dir=argv[2];changes=fopen((dir+"/changes.csv").c_str(),"w");updates=fopen((dir+"/updates.csv").c_str(),"w");
    calls=fopen((dir+"/calls.csv").c_str(),"w");
    recognition=fopen((dir+"/recognition.csv").c_str(),"w");
#ifdef SFA2_CUSTOM_IMPACTS
    custom_impact_open(dir);
#endif
    detailed=getenv("SFA2_CUSTOM_MOVES")!=nullptr;invulnerable_victim=getenv("SFA2_CUSTOM_INVULN")!=nullptr;
    if(detailed){moves=fopen((dir+"/moves.bin").c_str(),"wb");gates=fopen((dir+"/gates.csv").c_str(),"w");selections=fopen((dir+"/selections.csv").c_str(),"w");if(!moves||!gates||!selections)return 6;}
    code=getenv("SFA2_CUSTOM_CODE")?fopen((dir+"/code.csv").c_str(),"w"):nullptr;
    FILE *journal=fopen((dir+"/actors.journal").c_str(),"wb");if(!changes||!updates||!calls||!recognition||!journal)return 6;
    unsigned char prior[1280]={},now[1280];
    for(field=0;field<stream.size();field++){
        unsigned t=field%period;active=false;
        if(!t){retro_unserialize(initial.data(),initial.size());Memory.RAM[0x7be]=meter;Memory.RAM[0x7bf]=0;
            for(auto &a:previous)for(unsigned &v:a)v=99999;}
        if(t==40){unsigned x=word(0x709)+gap;Memory.RAM[0x989]=x;Memory.RAM[0x98a]=x>>8;}
        if(invulnerable_victim)Memory.RAM[0x980+0xc3]=255;
#ifdef SFA2_CUSTOM_IMPACTS
        custom_impact_field(t,period);
#endif
        Memory.RAM[0xf4]=0;pads[0]=stream[field]&65535;pads[1]=stream[field]>>16;active=true;retro_run();active=false;
        for(unsigned i=0;i<640;i++){now[i]=Memory.RAM[0x700+i];now[640+i]=Memory.RAM[0x980+i];}
        std::vector<unsigned char>delta;
        for(unsigned i=0;i<1280;i++)if(!t||now[i]!=prior[i]){delta.push_back(i);delta.push_back(i>>8);delta.push_back(now[i]);}
        uint16_t count=delta.size()/3;fwrite(&field,4,1,journal);fwrite(&count,2,1,journal);fwrite(delta.data(),1,delta.size(),journal);
        for(unsigned i=0;i<1280;i++)prior[i]=now[i];
    }
    if(detailed){fclose(moves);fclose(gates);fclose(selections);if(gate_pending[0].pc||gate_pending[1].pc)return 7;}
#ifdef SFA2_CUSTOM_IMPACTS
    custom_impact_close();
#endif
    fclose(journal);fclose(changes);fclose(updates);fclose(calls);fclose(recognition);if(code)fclose(code);retro_unload_game();retro_deinit();return 0;
}
