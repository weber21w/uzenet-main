"""Execute original controller-driven taunts/air throws and retain CPU/PPU evidence.

Research only. The game build consumes the subsequently exported resources.
"""
import argparse
import concurrent.futures
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'build/missing-mechanics/reference'
ROSTER = [('ryu',0),('ken',1),('sagat',11),('charlie',3),('chun-li',4),
          ('guy',7),('dan',12),('m-bison',10),('birdie',8),('akuma',2),
          ('zangief',16),('dhalsim',15),('adon',5),('sakura',13)]

def build():
    OUT.mkdir(parents=True, exist_ok=True)
    core = ROOT/'build/voice-restoration/snes9x'
    source = (ROOT/'tools/capture_voice_reference.cpp').read_text()
    source = source.replace('Memory.RAM[0x7be]=144;', 'Memory.RAM[0x7be]=getenv("SFA2_MECHANICS_METER")?atoi(getenv("SFA2_MECHANICS_METER")):144;')
    source = source.replace('#include <cstdio>', '#include <cstdio>\n#include <cstring>\n#include <set>')
    source = source.replace('#include "memmap.h"', '#include "memmap.h"\n#include "ppu.h"')
    source = source.replace('void sfa_instruction_cpp(){', '''
static std::string mechanics_folder;
static unsigned origin[2][4],visible_origin[2][4],mechanics_period;
static FILE *motion_code;
static unsigned mechanics_updates,mechanics_dispatch,mechanics_gates;
static unsigned mechanics_camera,mechanics_return_stack;
static bool mechanics_return_pending,generic_return_pending;
static unsigned generic_return_stack,generic_camera;
static unsigned char generic_before[256],generic_after[256],generic_details[60],mechanics_drift[20];
static unsigned char generic_extended_before[384],generic_extended_after[384];
static unsigned drift_return_stack;
static bool drift_return_pending;
static unsigned generic_drift_included;
static FILE *drift_trace;
static FILE *position_trace;
static unsigned previous_position,previous_pc;
static unsigned char mechanics_actor_before[256],mechanics_actor_after[256];
static std::set<unsigned>code_seen;
static unsigned word(unsigned a){return Memory.RAM[a]+256*Memory.RAM[a+1];}
void sfa_instruction_cpp(){
    unsigned here=Registers.PBPC;
    unsigned position=Memory.RAM[0x708]+256*word(0x709);
    if(position_trace&&position!=previous_position&&Memory.RAM[0x7a2]==10&&Memory.RAM[0x706]==14&&Memory.RAM[0x7b6]==6&&Memory.RAM[0x727]){
        fprintf(position_trace,"%u,%06x,%u,%u,%u,%u\\n",capture_tick,previous_pc,previous_position,position,word(0x1589),Memory.RAM[0x713]);
    }
    previous_position=position;previous_pc=here;
    if(drift_return_pending&&Registers.S.W>drift_return_stack){
        memcpy(mechanics_drift+3,Memory.RAM+0x708,3);drift_return_pending=false;
        int delta=(int)(mechanics_drift[3]+256*mechanics_drift[4]+65536*mechanics_drift[5])-(int)(mechanics_drift[0]+256*mechanics_drift[1]+65536*mechanics_drift[2]);
        unsigned total=mechanics_drift[18]+256*mechanics_drift[19]+delta;
        mechanics_drift[18]=total;mechanics_drift[19]=total>>8;
        if(generic_return_pending)generic_drift_included+=delta;
        if(drift_trace){fprintf(drift_trace,"%u,%d,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\\n",capture_tick,delta,mechanics_drift[6],mechanics_drift[7],mechanics_drift[8],mechanics_drift[9],mechanics_drift[10],mechanics_drift[11],mechanics_drift[12],mechanics_drift[13],mechanics_drift[14],mechanics_drift[15]);}

    }
    if(here==0xc1bc75&&Registers.X.W==0x700){
        memcpy(mechanics_drift,Memory.RAM+0x708,3);
        mechanics_drift[6]=Memory.RAM[0x75c];mechanics_drift[7]=Memory.RAM[0x768];mechanics_drift[8]=Memory.RAM[0x69];
        mechanics_drift[9]=Memory.RAM[0x72e];mechanics_drift[10]=Memory.RAM[0x706];mechanics_drift[11]=Memory.RAM[0x707];
        memcpy(mechanics_drift+12,Memory.RAM+0x775,3);mechanics_drift[16]=Memory.RAM[0x713];mechanics_drift[17]++;
        unsigned bank=Memory.RAM[0x7ee];mechanics_drift[15]=(bank==126||bank==127)?Memory.RAM[(bank-126)*65536+word(0x71c)+15]:0;
        drift_return_stack=Registers.S.W;drift_return_pending=true;
    }
    if(word(0x28)==0x700&&Memory.RAM[0x727]&&!Memory.RAM[0x75e]){
        if(here==0xc1108c)mechanics_gates|=1;
        if(here==0xc10e37)mechanics_gates|=2;
        if(here==0xc10e58)mechanics_gates|=4;
        if(here==0xc6dd9c)mechanics_gates|=8;
    }
    if(generic_return_pending&&Registers.S.W>generic_return_stack){
        memcpy(generic_after,Memory.RAM+0x700,256);memcpy(generic_extended_after,Memory.RAM+0x800,384);generic_return_pending=false;
        unsigned a=0x700,bank=(Memory.RAM[a+0xee]-126)*65536,desc=bank+word(a+0x1c);
        memset(generic_details,0,60);memcpy(generic_details,Memory.RAM+desc,16);
        for(unsigned slot=0;slot<4;slot++)if(Memory.RAM[desc+slot]){
            unsigned at=bank+word(a+0xd6+slot*2)+Memory.RAM[desc+slot]*(slot==3?28:4);
            memcpy(generic_details+16+slot*4,Memory.RAM+at,4);
            if(slot==3)memcpy(generic_details+32,Memory.RAM+at,28);
        }
    }
    if(here==0xc1c02f&&Registers.X.W==0x700){
        memcpy(generic_before,Memory.RAM+0x700,256);memcpy(generic_extended_before,Memory.RAM+0x800,384);generic_camera=word(0x1589);generic_drift_included=0;generic_return_pending=true;generic_return_stack=Registers.S.W;
    }
    
    if(mechanics_return_pending&&Registers.S.W>mechanics_return_stack){memcpy(mechanics_actor_after,Memory.RAM+0x700,256);mechanics_return_pending=false;}
    if(here==0xc1f98a&&Registers.X.W==0x980)mechanics_camera=word(0x1589);
    if(here==0xc1c02f&&(Registers.X.W==0x700||Registers.X.W==0x980))mechanics_updates|=Registers.X.W==0x700?1:2;
    if((here==0xc12853||here==0xc14848||here==0xc15390||here==0xc170e2||here==0xc17e06)&&Registers.X.W==0x700){mechanics_dispatch|=1;mechanics_return_stack=Registers.S.W;mechanics_return_pending=true;memcpy(mechanics_actor_before,Memory.RAM+0x700,256);}
    if(getenv("SFA2_MECHANICS_CODE")&&std::string(capture_stage)=="combat"&&capture_tick%mechanics_period>=120&&capture_tick%mechanics_period<280&&
       ((here>=0xc10000&&here<0xc20000)||(here>=0xc60000&&here<0xc70000)||(getenv("SFA2_MECHANICS_ALL_CODE")&&here>=0xc00000&&here<0xc80000))&&code_seen.insert(here).second){
        if(!motion_code)motion_code=fopen((mechanics_folder+"/code.csv").c_str(),"w");
        fprintf(motion_code,"%u,%06x,%02x,%02x,%04x,%04x,%04x,%04x\\n",capture_tick,here,Registers.P.B.l,Registers.DB,Registers.A.W,Registers.X.W,Registers.Y.W,Registers.D.W);fflush(motion_code);
    }
    if((here==0xc05b5a||here==0xc05c7b)&&(Registers.X.W==0x700||Registers.X.W==0x980)){
        unsigned a=Registers.X.W;auto &o=origin[a==0x980];
        o[0]=word(a+9)-word(0x1589);o[1]=word(a+12)+word(0x158c)-47;
        o[2]=Memory.RAM[a+0x21];o[3]=Memory.RAM[a+0x13];
    }
''')
    source = source.replace('void sfa_capture_begin_cpp(){}', '''
static unsigned char visible_ram[131072],visible_vram[65536];
static SPPU visible_ppu;
void sfa_capture_begin_cpp(){
    memcpy(visible_ram,Memory.RAM,sizeof(visible_ram));memcpy(visible_vram,Memory.VRAM,sizeof(visible_vram));
    visible_ppu=PPU;memcpy(visible_origin,origin,sizeof(origin));
}
static std::set<unsigned>art_seen,ram_seen;
static void dump(const std::string&p,const void*d,size_t n){
    FILE*f=fopen(p.c_str(),"wb");if(!f)abort();fwrite(d,1,n,f);fclose(f);
}
''')
    source = source.replace('static void video(const void*,unsigned,unsigned,size_t){}', '''
static void video(const void*,unsigned width,unsigned height,size_t){
    if(std::string(capture_stage)!="combat"||capture_tick%mechanics_period<120)return;
    unsigned pose=visible_origin[0][2],key=pose+(visible_ram[0x705]<<8)+(visible_ram[0x706]<<16);
    if(!art_seen.insert(key).second)return;
    char suffix[80];snprintf(suffix,sizeof(suffix),"/art-%06u-%03u",capture_tick,pose);
    std::string base=mechanics_folder+suffix;
    dump(base+".wram",visible_ram,sizeof(visible_ram));dump(base+".vram",visible_vram,sizeof(visible_vram));
    dump(base+".cgram",visible_ppu.CGDATA,512);dump(base+".oam",visible_ppu.OAMData,544);
    FILE*f=fopen((base+".json").c_str(),"w");
    fprintf(f,"{\\"field\\":%u,\\"width\\":%u,\\"height\\":%u,\\"obj_base\\":%u,\\"obj_select\\":%u,\\"obj_size\\":%u,\\"draw_origins\\":[[%u,%u,%u,%u],[%u,%u,%u,%u]]}\\n",
        capture_tick,width,height,visible_ppu.OBJNameBase,visible_ppu.OBJNameSelect,visible_ppu.OBJSizeSelect,
        visible_origin[0][0],visible_origin[0][1],visible_origin[0][2],visible_origin[0][3],
        visible_origin[1][0],visible_origin[1][1],visible_origin[1][2],visible_origin[1][3]);fclose(f);
}
''')
    source = source.replace('int main(int argc,char**argv){', '''int main(int argc,char**argv){
    mechanics_folder=argv[2];mechanics_period=atoi(argv[5]);
''')
    source = source.replace('    f=fopen((std::string(argv[2])+"/dsp.csv").c_str(),"w");if(!f)return 6;', '''
    f=fopen((std::string(argv[2])+"/dsp.csv").c_str(),"w");if(!f)return 6;
    FILE*frames=fopen((mechanics_folder+"/frames.bin").c_str(),"wb");if(!frames)return 6;
    FILE*globals=fopen((mechanics_folder+"/globals.bin").c_str(),"wb");if(!globals)return 6;
    FILE*eligibility=fopen((mechanics_folder+"/eligibility.bin").c_str(),"wb");if(!eligibility)return 6;
    FILE*update_drift=fopen((mechanics_folder+"/update-drift.bin").c_str(),"wb");if(!update_drift)return 6;
    FILE*update_camera=fopen((mechanics_folder+"/update-camera.bin").c_str(),"wb");if(!update_camera)return 6;
    drift_trace=fopen((mechanics_folder+"/drift-calls.csv").c_str(),"w");if(!drift_trace)return 6;
    position_trace=fopen((mechanics_folder+"/position-writes.csv").c_str(),"w");if(!position_trace)return 6;
    FILE*drift=fopen((mechanics_folder+"/drift.bin").c_str(),"wb");if(!drift)return 6;
    FILE*gate_bits=fopen((mechanics_folder+"/gate-bits.bin").c_str(),"wb");if(!gate_bits)return 6;
    FILE*extended_actor=fopen((mechanics_folder+"/actor-extended.bin").c_str(),"wb");if(!extended_actor)return 6;
    FILE*actor_updates=fopen((mechanics_folder+"/actor-updates.bin").c_str(),"wb");if(!actor_updates)return 6;
    FILE*handler=fopen((mechanics_folder+"/handler.bin").c_str(),"wb");if(!handler)return 6;
    FILE*viewport=fopen((mechanics_folder+"/viewport.bin").c_str(),"wb");if(!viewport)return 6;
''')
    source = source.replace('        observe(events,argv[2],"combat",t);', '''
        observe(events,argv[2],"combat",t);
        unsigned char g[]={Memory.RAM[0xef],Memory.RAM[0x1d7f],Memory.RAM[0x1b87],Memory.RAM[0xf4]};fwrite(g,1,4,globals);
        unsigned char eligible[]={(unsigned char)mechanics_updates,(unsigned char)mechanics_dispatch};fwrite(eligible,1,2,eligibility);
        unsigned short included=generic_drift_included;fwrite(&included,2,1,update_drift);
        unsigned short actor_camera=generic_camera;fwrite(&actor_camera,2,1,update_camera);
        fwrite(mechanics_drift,1,20,drift);
        fputc(mechanics_gates,gate_bits);
        fwrite(generic_extended_before,1,384,extended_actor);fwrite(generic_extended_after,1,384,extended_actor);
        fwrite(&t,4,1,actor_updates);fwrite(generic_before,1,256,actor_updates);fwrite(generic_after,1,256,actor_updates);fwrite(generic_details,1,60,actor_updates);
        fwrite(mechanics_actor_before,1,256,handler);fwrite(mechanics_actor_after,1,256,handler);
        unsigned short view=mechanics_camera;fwrite(&view,2,1,viewport);
        fwrite(&t,4,1,frames);fwrite(Memory.RAM+0x700,1,256,frames);fwrite(Memory.RAM+0x980,1,256,frames);
        unsigned a=0x700,bank=(Memory.RAM[a+0xee]-126)*65536,desc=bank+word(a+0x1c);
        unsigned char boxes[16]={},attack[28]={};
        for(unsigned slot=0;slot<4;slot++)if(Memory.RAM[desc+slot]){
            unsigned p=bank+word(a+0xd6+slot*2)+Memory.RAM[desc+slot]*(slot==3?28:4);
            memcpy(boxes+slot*4,Memory.RAM+p,4);if(slot==3)memcpy(attack,Memory.RAM+p,28);
        }
        fwrite(Memory.RAM+desc,1,16,frames);fwrite(boxes,1,16,frames);fwrite(attack,1,28,frames);
        unsigned script=bank+word(a+0x1a);
        if(t%period>=120&&ram_seen.insert(script).second){
            char name[64];snprintf(name,sizeof(name),"/script-%06u-%06x.wram",t,script);
            dump(mechanics_folder+name,Memory.RAM,131072);
        }
''')
    source = source.replace('    fclose(f);fclose(events);', '    fclose(frames);fclose(globals);fclose(eligibility);fclose(viewport);fclose(handler);fclose(actor_updates);fclose(extended_actor);fclose(gate_bits);fclose(drift);fclose(update_drift);fclose(update_camera);fclose(drift_trace);fclose(position_trace);if(motion_code)fclose(motion_code);fclose(f);fclose(events);')
    source = source.replace('pads[1]=inputs[t]>>16;retro_run();', 'pads[1]=inputs[t]>>16;mechanics_updates=mechanics_dispatch=mechanics_gates=0;memset(mechanics_drift,0,20);mechanics_camera=word(0x1589);retro_run();')
    source = source.replace('        Memory.RAM[0xf4]=0;pads[0]=', '''
        if(getenv("SFA2_MECHANICS_INVULN"))Memory.RAM[0x7c3+0x280]=255;
        if(getenv("SFA2_MECHANICS_NEAR_ENTRY")&&(inputs[t]&(512|1024))){
            unsigned table=0x1fa522+Memory.RAM[0x7a2]*4;
            int dx=(int8_t)Memory.ROM[table],dy=(int8_t)Memory.ROM[table+2];
            if(Memory.RAM[0x713]&64)dx=-dx;
            unsigned x=word(0x709)+dx;
            Memory.RAM[0x989]=x;Memory.RAM[0x98a]=x>>8;
            memcpy(Memory.RAM+0x98b,Memory.RAM+0x70b,3);
            unsigned y=word(0x70c)-dy;Memory.RAM[0x98c]=y;Memory.RAM[0x98d]=y>>8;
        }
        if(getenv("SFA2_MECHANICS_FREE_POSITION")&&t%period==100){
            Memory.RAM[0x709]=64;Memory.RAM[0x70a]=0;Memory.RAM[0x989]=184;Memory.RAM[0x98a]=1;
        }
        Memory.RAM[0xf4]=0;pads[0]=''')
    (OUT/'capture.cpp').write_text(source)
    includes = [core/p for p in ('','libretro','libretro/libretro-common/include','apu','apu/bapu')]
    with (OUT/'build.log').open('w') as log:
        subprocess.run(['g++','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+str(p) for p in includes],
                        str(OUT/'capture.cpp'),*[str(p) for p in core.rglob('*.o')],'-lz','-lpthread',
                        '-o',str(OUT/'capture.new')],stdout=log,stderr=log,check=True)
    os.replace(OUT/'capture.new',OUT/'capture')

def capture(item, mode, distance=None, tag='', delays=(6,10,14,18),jump_direction=0,near_entry=False,buttons=(512,1024,256,2048),tech_delay=0,victim=None,jump_start=108):
    name, identity = item
    folder = OUT/(mode+'-'+name+tag)
    folder.mkdir(exist_ok=True)
    period = 400 if mode=='custom-expiry' else 320 if mode in ('custom','custom-controls','custom-cancel','custom-charge','custom-contact','custom-air','custom-air-normals','custom-air-chain','jumps') else 600
    cases = []
    if mode=='custom-contact':
        resource=json.loads((ROOT/'assets/resources/combat/custom-playback.json').read_text())
        active=resource['fighters'][name]['profiles']['99']['source'][-1][0]
        calibrated=OUT/('custom-contact-'+name+'-v1')/'frames.bin'
        if calibrated.exists():
            data=calibrated.read_bytes()
            active=next(t for t in range(320)if data[t*576+4+92])
        for label,owner,victim in [('early-jab',2,0),('receive-early',0,2),('receive-late',0,2),('jab-block',2,128),('heavy-contact',1024,0)]:
            first=active+(12 if label=='receive-late'else 2)
            inputs={t:515 for t in range(126,130)}
            if label=='jab-block':inputs.update({t:128<<16 for t in range(active,active+70)})
            for t in range(first,first+3):inputs[t]=inputs.get(t,0)|owner|((victim if label!='jab-block'else 0)<<16)
            cases.append(dict(name=label,active=active,attack=first,inputs=inputs))
    elif mode=='custom-controls':
        for custom in (False,True):
            activation={t:515 for t in range(126,130)} if custom else {}
            for label,direction in [('neutral',0),('forward',128),('backward',64),('crouch',32),('jump',16),('taunt',4)]:
                inputs=dict(activation)
                inputs.update({t:direction for t in range(174,221)})
                cases.append(dict(name=label,custom=custom,inputs=inputs))
            inputs=dict(activation)
            inputs.update({174:32,175:32,176:160,177:160,178:128,179:128,
                           180:32,181:32,182:160,183:160})
            inputs.update({t:130 for t in range(184,188)})
            cases.append(dict(name='double-qcf-p',custom=custom,inputs=inputs))
            for back in (False,True):
                inputs=dict(activation)
                inputs.update({t:64 if back else 0 for t in range(174,231)})
                for t in range(186,189):inputs[t]=inputs.get(t,0)|(2<<16)
                cases.append(dict(name='defense-back-'+str(back),custom=custom,inputs=inputs))
    elif mode=='custom-expiry':
        from custom_move_inputs import motion,P,K,D,B,F
        for label,first,next_input in (
            ('idle-normal',{}, {250:P[2]}),
            ('normal-normal',{236:P[2]}, {250:K[2]}),
            ('normal-special',{236:P[2]},motion([D,D|F,F],P[0],start=246)),
            ('special-normal',motion([D,D|F,F],P[0],start=226),{250:K[2]}),
            ('special-special',motion([D,D|F,F],P[0],start=226),motion([F,D,D|F],P[1],start=246)),
            ('tatsu-normal',motion([D,D|B,B],K[1],start=226),{250:P[2]})):
            inputs={t:515 for t in range(126,130)};inputs.update(first);inputs.update(next_input)
            cases.append(dict(name=label,custom=True,inputs=inputs))
    elif mode=='custom-charge':
        from custom_move_inputs import P,K,B,D,F,U
        held,release,button=(D,U,K[0]) if name=='chun-li' else (B,F,P[0])
        for length in (1,2,3,4,5,6,12,59,60,61):
            inputs={t:515 for t in range(126,130)}
            inputs.update({t:held for t in range(186,186+length)})
            inputs.update({t:release|(button if t>=188+length else 0) for t in range(186+length,192+length)})
            cases.append(dict(name='new-charge-'+str(length),length=length,custom=True,inputs=inputs))
        inputs={t:held for t in range(70,190)}
        inputs.update({t:515 for t in range(126,130)})
        inputs.update({t:release|(button if t>=192 else 0) for t in range(190,196)})
        cases.append(dict(name='old-incomplete-charge',custom=True,inputs=inputs))
    elif mode=='custom-cancel':
        for custom in (False,True):
            for first,second,crouch in ((2,2048,False),(2048,2,False),(2048,1024,True)):
                for delay in (2,6):
                    inputs={t:515 for t in range(126,130)} if custom else {}
                    if crouch:inputs.update({t:32 for t in range(180,186+delay+1)})
                    inputs[186]=inputs.get(186,0)|first
                    inputs[186+delay]=inputs.get(186+delay,0)|second
                    cases.append(dict(name=f'normal-{first}-{second}-{crouch}-{delay}',custom=custom,first=first,second=second,crouch=crouch,delay=delay,inputs=inputs))
            from custom_move_inputs import plans
            original=next(v for v in plans(name) if v['profile']==30)
            inputs={int(t)+60:int(v) for t,v in original['inputs'].items()}
            if custom:inputs.update({t:515 for t in range(126,130)})
            inputs.update({t:1 for t in range(212,215)})
            cases.append(dict(name='special-to-normal',custom=custom,inputs=inputs))
            for crouch in (False,True):
                inputs={t:515 for t in range(126,130)} if custom else {}
                if crouch:inputs.update({t:32 for t in range(180,203)})
                inputs[186]=inputs.get(186,0)|1024
                inputs.update({int(t)+72:int(v) for t,v in original['inputs'].items() if int(t)>=126})
                cases.append(dict(name='normal-to-special-'+str(crouch),custom=custom,inputs=inputs))

    elif mode=='custom-air-chain':
        raw=(OUT/('custom-air-'+name)/'frames.bin').read_bytes()
        for case,direction in enumerate((0,128)):
            active=next(t for t in range(320)if raw[(case*320+t)*576+4+92])
            first=active+2
            for first_button,second_button in((2,1024),(2048,2)):
                for delay in delays:
                    inputs={t:16|direction for t in range(108,112)}
                    inputs.update({t:515 for t in range(126,130)})
                    inputs[first]=first_button;inputs[first+delay]=second_button
                    cases.append(dict(name=f'chain-{direction}-{first_button}-{second_button}-{delay}',
                        direction=direction,first_attack=first,second_attack=first+delay,
                        first_button=first_button,second_button=second_button,delay=delay,inputs=inputs))
    elif mode=='custom-air-normals':
        prior=OUT/('custom-air-'+name+tag)
        raw=(prior/'frames.bin').read_bytes()
        for case,direction in enumerate((0,128,64)):
            active=next(t for t in range(320) if raw[(case*320+t)*576+4+92])
            for button in (2,512,1024,1,256,2048):
                inputs={t:16|direction for t in range(jump_start,jump_start+4)}
                inputs.update({t:515 for t in range(126,130)})
                inputs.update({t:button for t in range(active+2,active+5)})
                cases.append(dict(name=f'air-{direction}-{button}',custom=True,direction=direction,button=button,attack=active+2,inputs=inputs))
    elif mode=='custom-air':
        for direction in (0,128,64):
            inputs={t:16|direction for t in range(jump_start,jump_start+4)}
            inputs.update({t:515 for t in range(126,130)})
            cases.append(dict(name='air-activation-'+str(direction),custom=True,direction=direction,inputs=inputs))
    elif mode=='custom-specials':
        from custom_move_inputs import custom_plans
        cases=custom_plans(name)
    elif mode == 'taunt':
        for attacks in ([],[130],[140],[160],[200]):
            inputs = {t:4 for t in (126,300,420)}
            inputs.update({t:2 for t in attacks})
            cases.append(dict(name='taunt-repeat' if not attacks else 'cancel-'+str(attacks[0]),inputs=inputs))
    elif mode=='air':
        for button in buttons:
            for delay in delays:
                inputs={t:(16|jump_direction|(16<<16)) for t in range(126,129)}
                inputs[126+delay]=128|button
                if tech_delay:inputs[126+delay+tech_delay]=(64|512)<<16
                cases.append(dict(name=f'air-{button}-{delay}',button=button,delay=delay,inputs=inputs))
    elif mode=='jumps':
        for direction in (0,128,64):
            cases.append(dict(name=f'jump-{direction}',inputs={t:16|direction for t in range(174,178)}))
    else:
        for custom in (False,True):
            activation={t:515 for t in range(126,130)} if custom else {}
            cases.append(dict(name='activation' if custom else 'idle',custom=custom,inputs=dict(activation)))
            for stance in ('standing','crouching','jump-neutral','jump-forward'):
                for button in (2,512,1024,1,256,2048):
                    inputs=dict(activation)
                    if stance=='crouching':inputs.update({t:32 for t in range(180,300)})
                    if stance.startswith('jump'):
                        inputs.update({t:16|(128 if stance.endswith('forward') else 0) for t in range(174,178)})
                    for t in range(186,189):inputs[t]=inputs.get(t,0)|button
                    cases.append(dict(name=f'{stance}-{button}',stance=stance,button=button,custom=custom,inputs=inputs))
    (folder/'plan.json').write_text(json.dumps(dict(original_id=identity,mode=mode,period=period,cases=cases,victim_original_id=victim,meter=int(os.environ.get('SFA2_MECHANICS_METER',144))),indent=2)+'\n')
    (folder/'inputs.txt').write_text(' '.join(str(c['inputs'].get(t,0)) for c in cases for t in range(period)))
    with (folder/'capture.log').open('w') as log:
        environment=dict(os.environ,SFA2_VOICE_DISTANCE=str(distance if distance is not None else 40 if mode=='air' else 180),
                         SFA2_VOICE_COMMANDS='1')
        if mode in ('custom','custom-controls','custom-cancel','custom-charge','custom-expiry','custom-air','custom-air-normals','custom-air-chain','custom-specials'):
            environment.update(SFA2_MECHANICS_INVULN='1',SFA2_MECHANICS_CODE='1')
            if mode!='custom-controls' or distance is None:environment['SFA2_MECHANICS_FREE_POSITION']='1'
        if near_entry:environment.update(SFA2_MECHANICS_NEAR_ENTRY='1')
        if mode=='custom-contact':environment['SFA2_MECHANICS_CODE']='1'
        subprocess.run([str(OUT/'capture'),str(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc'),str(folder),
                        str(identity),str(folder/'inputs.txt'),str(period),'0',str(victim if victim is not None else 0 if identity else 1)],
                       env=environment,stdout=log,stderr=log,check=True)
    print('Captured',mode,name,flush=True)

if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--mode',choices=['taunt','air','custom','custom-controls','custom-specials','custom-air','custom-air-normals','custom-air-chain','custom-contact','custom-cancel','custom-charge','custom-expiry','jumps'],default='taunt')
    p.add_argument('--fighters',nargs='*')
    p.add_argument('--skip-build',action='store_true')
    p.add_argument('--distance',type=int)
    p.add_argument('--tag',default='')
    p.add_argument('--meter',type=int,default=144)
    p.add_argument('--jump-start',type=int,default=108)
    p.add_argument('--delays',type=int,nargs='+',default=[6,10,14,18])
    p.add_argument('--jump-direction',type=int,choices=[0,64,128],default=0)
    p.add_argument('--near-entry',action='store_true')
    p.add_argument('--buttons',type=int,nargs='+',default=[512,1024,256,2048])
    p.add_argument('--tech-delay',type=int,default=0)
    p.add_argument('--victim',type=int)
    args=p.parse_args()
    assert 0<=args.meter<=144
    os.environ['SFA2_MECHANICS_METER']=str(args.meter)
    if not args.skip_build:build()
    roster=[v for v in ROSTER if not args.fighters or v[0] in args.fighters]
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(lambda v:capture(v,args.mode,args.distance,args.tag,args.delays,args.jump_direction,args.near_entry,args.buttons,args.tech_delay,args.victim,args.jump_start),roster))
