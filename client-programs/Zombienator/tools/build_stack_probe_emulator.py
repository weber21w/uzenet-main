"""Build a private Linux CUzeBox with instruction-level SP telemetry (WSL).

Copies only emulator sources into build/network-stack/emulator. The user's
emulator source/binary and game instructions are untouched. Sampling is host
code and adds no emulated AVR cycles. SPH/SPL pairs are observed when committed,
not at the temporary half-written pointer between GCC's two OUT instructions.
"""
from pathlib import Path
import argparse, hashlib, json, shutil, subprocess
R=Path(__file__).resolve().parents[1]
O=R/'build/network-stack';D=O/'emulator'
def main():
    p=argparse.ArgumentParser();p.add_argument('--source',type=Path,default=Path('/mnt/c/cuzebox-dev-green-led/cuzebox-ex-main'))
    a=p.parse_args();D.mkdir(parents=True,exist_ok=True)
    copied={}
    for f in a.source.iterdir():
        if f.is_file() and (f.suffix in ('.c','.h','.inc','.mk') or f.name in ('Makefile','LICENSE')):
            shutil.copy2(f,D/f.name);copied[f.name]=hashlib.sha256(f.read_bytes()).hexdigest()
    shutil.copytree(a.source/'microui',D/'microui',dirs_exist_ok=True)
    if (a.source/'uzenet').is_dir():
        shutil.copytree(a.source/'uzenet',D/'uzenet',dirs_exist_ok=True)
    if (a.source/'third_party').is_dir():
        shutil.copytree(a.source/'third_party',D/'third_party',dirs_exist_ok=True)
    makefile=D/'Makefile'
    makefile.write_text(makefile.read_text().replace('\tmkdir $(OBD)','\tmkdir -p $(OBD)'))
    # Upstream's non-MicroUI stub calls a macro private to microui.c.
    gui=D/'guicore.c';gui.write_text(gui.read_text().replace('unused(enable);','(void)enable;'))
    c=D/'cu_avr.c';s=c.read_text()
    anchor='static boole    profiler_enabled = FALSE;'
    assert s.count(anchor)==1
    s=s.replace(anchor,anchor+'''
/* Private stack measurement, entirely outside emulated CPU state/timing. */
static boole stack_probe_enabled=FALSE, stack_probe_pair=FALSE;
static auint stack_probe_min=0x10ffU, stack_probe_pc, stack_probe_cycle;
static auint stack_probe_samples, stack_probe_pairs, stack_probe_raw=0x10ffU;
void cu_avr_stack_probe(boole reset, auint *out){
 if(reset){
  stack_probe_enabled=TRUE;stack_probe_pair=FALSE;
  stack_probe_min=stack_probe_raw=0x10ffU;
  stack_probe_pc=stack_probe_cycle=stack_probe_samples=stack_probe_pairs=0U;
 }
 out[0]=stack_probe_min;out[1]=stack_probe_pc;out[2]=stack_probe_cycle;
 out[3]=stack_probe_samples;out[4]=stack_probe_pairs;out[5]=stack_probe_raw;
}
''')
    anchor='   if (profiler_enabled){'
    assert s.count(anchor)==1
    s=s.replace(anchor,'''   if(stack_probe_enabled){
    auint sp=cpu_state.iors[CU_IO_SPL]+((auint)cpu_state.iors[CU_IO_SPH]<<8);
    auint word=cpu_state.crom[profile_pc*2U]+((auint)cpu_state.crom[profile_pc*2U+1U]<<8);
    auint port=0U;
    if((word&0xf800U)==0xb800U)port=0x20U+(word&15U)+((word>>5)&0x30U);
    else if((word&0xfe0fU)==0x9200U && profile_pc<32767U)
     port=cpu_state.crom[profile_pc*2U+2U]+((auint)cpu_state.crom[profile_pc*2U+3U]<<8);
    if(port==CU_IO_SPH){stack_probe_pair=TRUE;stack_probe_pairs++;}
    if(port==CU_IO_SPL)stack_probe_pair=FALSE;
    if(sp<stack_probe_raw)stack_probe_raw=sp;
    if(!stack_probe_pair && sp>=0x100U && sp<stack_probe_min){
     stack_probe_min=sp;stack_probe_pc=profile_pc;stack_probe_cycle=cpu_state.cycle;
    }
    stack_probe_samples++;
   }
'''+anchor)
    c.write_text(s)
    api=D/'api_server.c';s=api.read_text();anchor='static void api_handle_stack(char* rest)'
    assert s.count(anchor)==1
    s=s.replace(anchor,'''extern void cu_avr_stack_probe(boole reset, auint *out);
static void api_stack_probe(char *rest){
 auint v[6];char buf[256];char *tok=api_next_token(&rest);
 cu_avr_stack_probe(tok && strcmp(tok,"CLEAR")==0,v);
 snprintf(buf,sizeof(buf),"{\\"ok\\":1,\\"minimum_sp\\":%u,\\"word_pc\\":%u,\\"cycle\\":%u,\\"instructions\\":%u,\\"sph_pairs\\":%u,\\"raw_minimum_sp\\":%u}",
 (unsigned)v[0],(unsigned)v[1],(unsigned)v[2],(unsigned)v[3],(unsigned)v[4],(unsigned)v[5]);
 api_queue_json(buf);
}
'''+anchor)
    anchor='}else if ((strcmp(cmd, "STACK") == 0)'
    assert s.count(anchor)==1
    s=s.replace(anchor,'}else if (strcmp(cmd, "STACK_PROBE") == 0){\n api_stack_probe(rest);\n '+anchor)
    api.write_text(s)
    from add_network_probe import patch
    patch(D)
    command=['make','-B','-j4','TSYS=linux','FLAG_HEADLESS=1','FLAG_MICROUI=0',
             'FLAG_REMOTE_ROMS=0','FLAG_REMOTE_ROMS_LIBCURL=0']
    with (O/'emulator-build.log').open('w') as log:
        result=subprocess.run(command,cwd=D,stdout=log,stderr=subprocess.STDOUT)
    if result.returncode:print((O/'emulator-build.log').read_text()[-5000:]);result.check_returncode()
    (O/'emulator-source.json').write_text(json.dumps(dict(source=str(a.source),original_sha256=copied,
        patched_sha256={n:hashlib.sha256((D/n).read_bytes()).hexdigest() for n in ('cu_avr.c','api_server.c','guicore.c','Makefile')},
        build_command=command),indent=2)+'\n')
    print('Built private stack probe emulator in',D,flush=True)
if __name__=='__main__':main()
