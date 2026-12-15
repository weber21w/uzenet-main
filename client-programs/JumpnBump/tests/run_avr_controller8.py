"""Actual AVR GPIO reads: all pad pairs, eight pulses, timing, guards and ABI."""
from pathlib import Path
import hashlib,json,os,re,shutil,subprocess,tempfile
root=Path(__file__).resolve().parents[1];out=root/'tests/build/controller54-unit';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):
 try:return subprocess.check_output([str(v) for v in a],text=True,**kw)
 except subprocess.CalledProcessError as e:print(e.output,flush=True);raise
engine=(root/'kernel/uzeboxVideoEngineCore.s').read_text()
start=engine.index('.section .text.ReadJoypad\n');end=engine.index(';*****************************',start)
(out/'read_joypad.S').write_text('#include "defines.h"\n.global ReadJoypad\n'+engine[start:end])
flags=['-mmcu=atmega644','-Os','-fno-common','-ffunction-sections','-fdata-sections','-I'+str(root/'kernel'),'-I'+str(root),'-DVIDEO_MODE=0','-DVIDEO_MODE_PATH=videoModeRcProAm','-DSOUND_MIXER=3','-DNO_CHANNELS=1','-DAUDIO_OUT_HSYNC_CYCLES=135','-DAUDIO_OUT_VSYNC_CYCLES=68','-DINTRO_LOGO=0','-DJNB_CONTROLLERS_8BIT=1']
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc',*flags,'-Wl,--gc-sections',root/'tests/avr_controller8_test.c',root/'tests/avr_controller8_storage.S',root/'tests/avr_core_abi.S',root/'tests/stock_controller53.S',root/'kernel/controllers8.S',out/'read_joypad.S','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob]);syms={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
size=run(['avr-size',elf]).splitlines()[-1].split();sram=int(size[1])+int(size[2]);assert sram<3000
def normalized(path,name):
 dis=run(['avr-objdump','-d',path]);body=dis.split('<'+name+'>:',1)[1].split('\n\n',1)[0];data=bytearray()
 for line in body.splitlines():
  m=re.match(r'\s*[0-9a-f]+:\s+((?:[0-9a-f]{2}\s+)+)\s*(\w+)',line)
  if not m:continue
  b=bytearray.fromhex(m[1])
  if m[2] in ('lds','sts'):b[2:4]=b'\0\0'
  if m[2]=='call':b[:]=bytes(4)
  data.extend(b)
 return data
reference=root/'tests/build/frame53-candidate/JumpnBump.elf';matched=False
fixture=normalized(elf,'StockReadControllers')
if reference.exists():assert normalized(reference,'ReadControllers')==fixture;matched=True
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]
native=native.replace('auint cu_ctr_process(auint a,auint b){(void)a;return b;}','')
native+=''.join(f'#define S_{n.upper()} {syms[n]&4095}\n' for n in ('phase','go','result','parameters','controller_cache','joypadsConnectionStatus','soft_resets','read_value','timer_overflows'))
native+=''.join(f'#define P_{n.upper()} {syms[n]//2}\n' for n in ('ReadControllers','StockReadControllers','ReadJoypad'))
native+=r'''
static cu_state_cpu_t *cpu;
static unsigned cases,live,op,selector,connected=3,raw[2],latched[2],bit=16;
static unsigned high_edges,low_edges,latches,releases,reads,old_port,expected_reset;
static unsigned latch_rise,latch_fall,clock_fall,clock_rise,min_latch=~0U,min_setup=~0U,min_high=~0U,min_low=~0U;
static unsigned entered,returned,start_cycle,return_pc,elapsed;
static unsigned minimum[4]={~0U,~0U,~0U,~0U},maximum[4],timed[4];
static unsigned long long sums[4];
static unsigned char expected[24];
static unsigned word(unsigned a){return cpu->sram[a]|(cpu->sram[a+1]<<8);}
static void put(unsigned a,unsigned v){cpu->sram[a]=v;cpu->sram[a+1]=v>>8;}
static void lower(unsigned *p,unsigned v){if(v<*p)*p=v;}
static void fail(const char *s){fprintf(stderr,"controller %s at case %u op=%u raw=%04x/%04x bit=%u pc=%04x\n",s,cases,op,raw[0],raw[1],bit,(cpu->pc&32767)*2);exit(2);}
auint cu_ctr_process(auint prev,auint curr){
 if((curr&4) && !(prev&4)){
  latched[0]=raw[0];latched[1]=raw[1];bit=0;
  if(live){latches++;latch_rise=cpu->cycle;}
 }
 if(live && (prev&4) && !(curr&4)){
  releases++;latch_fall=cpu->cycle;lower(&min_latch,latch_fall-latch_rise);
  if(latch_fall-latch_rise<12)fail("short latch");
 }
 if(!(curr&4) && (prev&8) && !(curr&8) && live){
  low_edges++;clock_fall=cpu->cycle;
  if(low_edges==1){lower(&min_setup,clock_fall-latch_fall);if(clock_fall-latch_fall<12)fail("short first-bit setup");}
  else{lower(&min_high,clock_fall-clock_rise);if(clock_fall-clock_rise<12)fail("short high phase");}
 }
 if(!(curr&4) && !(prev&8) && (curr&8)){
  if(live){high_edges++;clock_rise=cpu->cycle;lower(&min_low,clock_rise-clock_fall);}
  bit++;
 }
 if(live && ((prev^curr)&~12U))fail("unrelated GPIO changed");
 unsigned pins=curr&~3U;
 for(unsigned k=0;k<2;k++)if(!(connected&(1U<<k)) || (bit<16 && !(latched[k]&(1U<<bit))))pins|=1U<<k;
 return pins;
}
void controller_trace(void){
 if(!live)return;
 unsigned pc=cpu->pc&32767U,at=pc*2,code=cpu->crom[at]|(cpu->crom[at+1]<<8);
 unsigned entry=op==2?P_STOCKREADCONTROLLERS:op==3?P_READJOYPAD:P_READCONTROLLERS;
 if(pc==entry){
  if(entered++)fail("duplicate reader entry");start_cycle=cpu->cycle;
  unsigned sp=cpu->iors[0x5d]|(cpu->iors[0x5e]<<8);
  return_pc=(cpu->sram[(sp+1)&4095]<<8)|cpu->sram[(sp+2)&4095];
 }else if(entered && !returned && pc==return_pc){returned=1;elapsed=cpu->cycle-start_cycle;}
 if(((code&0xf800)==0xb000 && (((code>>5)&0x30)|(code&15))==0) ||
    (((code&0xff00)==0x9900 || (code&0xff00)==0x9b00) && ((code>>3)&31)==0))reads++;
}
int main(int argc,char **argv){
 cpu=cu_avr_get_state();memset(cpu->crom,255,sizeof cpu->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(cpu->crom,1,sizeof cpu->crom,f);fclose(f);
 cu_avr_autofuse(FALSE);cu_avr_reset();
 for(unsigned step=0;step<16000000;step++){
  cu_avr_run();unsigned status=cpu->sram[S_RESULT];
  if(status){
   printf("{\"passed\":%s,\"cases\":%u,\"status\":%u,\"timer_interrupts\":%u,\"minimum_latch_cycles\":%u,\"minimum_first_setup_cycles\":%u,\"minimum_clock_high_cycles\":%u,\"minimum_clock_low_cycles\":%u,\"timing\":[",status==165?"true":"false",cases,status,word(S_TIMER_OVERFLOWS),min_latch,min_setup,min_high,min_low);
   for(unsigned k=0;k<4;k++)printf("%s{\"operation\":%u,\"calls\":%u,\"minimum_cycles\":%u,\"mean_cycles\":%.6f,\"maximum_cycles\":%u}",k?",":"",k,timed[k],minimum[k],(double)sums[k]/timed[k],maximum[k]);
   puts("]}");return status==165 && cases==327680?0:1;
  }
  unsigned phase=cpu->sram[S_PHASE];if(!phase)continue;
  if(phase==1){
   unsigned group=cases>>16,n=cases&65535;op=group==0?0:group==1?1:group==2?2:group==3?0:3;
   connected=group==3?(n&3):3;selector=n>>8;
   raw[0]=group==3?n:group==4?0xab00|(n&255):(n&255);
   raw[1]=group==3?((n*37)^0xa55a)&65535:group==4?0xcd00|((n^selector^90)&255):(n>>8);
   for(unsigned k=0;k<24;k++)expected[k]=(cases*7+k*13)^90;
   memcpy(cpu->sram+S_CONTROLLER_CACHE,expected,24);
   cpu->sram[S_JOYPADSCONNECTIONSTATUS]=0xa5;cpu->sram[S_SOFT_RESETS]=0;put(S_READ_VALUE,0xaaaa);
   if(op==3){put(S_CONTROLLER_CACHE+3,raw[0]);put(S_CONTROLLER_CACHE+13,raw[1]);memcpy(expected,cpu->sram+S_CONTROLLER_CACHE,24);}
   else for(unsigned k=0;k<2;k++){
    unsigned value=(connected&(1U<<k))?raw[k]:0;if(op!=2)value&=255;
    expected[3+k*10]=value;expected[4+k*10]=value>>8;
   }
   expected_reset=op==3?0:(((connected&1) && (op==2?raw[0]==15:(raw[0]&255)==15)) || ((connected&2) && (op==2?raw[1]==15:(raw[1]&255)==15)));
   put(S_PARAMETERS,op);put(S_PARAMETERS+2,selector);
   if(op==2){bit=16;latched[0]=latched[1]=0;}
   unsigned port=((cases*13)&240)|11;cpu->iors[0x21]=0x7c;cpu->iors[0x22]=port;
   cpu->iors[0x20]=cu_ctr_process(port,port);old_port=port;
   high_edges=low_edges=latches=releases=reads=entered=returned=elapsed=0;live=1;
  }else if(phase==2){
   live=0;
   if(!entered || !returned)fail("reader timing boundary");
   if(memcmp(expected,cpu->sram+S_CONTROLLER_CACHE,24))fail("cache or guard bytes");
   if(cpu->sram[S_SOFT_RESETS]!=expected_reset)fail("reset chord");
   if(cpu->iors[0x22]!=old_port || cpu->iors[0x21]!=0x7c)fail("GPIO idle or DDR");
   unsigned bits=op==3?0:op==2?16:8;
   if(high_edges!=bits || low_edges!=bits || latches!=(op!=3) || releases!=(op!=3))fail("pulse count");
   if(reads!=(op==3?0:op==2?34:8))fail("physical input reads");
   if(op==3){if(word(S_READ_VALUE)!=(selector?raw[1]&255:raw[0]&255))fail("cached port selection or high byte");}
   else if(op==2 && cpu->sram[S_JOYPADSCONNECTIONSTATUS]!=connected)fail("reference device probe");
   if(!expected_reset){lower(&minimum[op],elapsed);if(elapsed>maximum[op])maximum[op]=elapsed;sums[op]+=elapsed;timed[op]++;}
   cases++;
  }else return 4;
  cpu->sram[S_PHASE]=0;cpu->sram[S_GO]=1;
 }
 fprintf(stderr,"controller timeout at %u cases\n",cases);return 1;
}
'''
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-controller-core-') as temp:
 local=Path(temp)
 for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
 for n in names:shutil.copyfile(src/n,local/n)
 p=local/'cu_avr_n.h';s=p.read_text();needle=' /* GDB stuff should be added here later */';assert s.count(needle)==1
 p.write_text(s.replace(needle,' extern void controller_trace(void); controller_trace();\n'+needle))
 run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-controller-sd-') as sd:report=json.loads(run([runner,blob],cwd=sd))
assert report['passed'] and report['cases']==327680 and report['timer_interrupts']>0
assert report['timing'][0]['mean_cycles']<report['timing'][2]['mean_cycles']
report.update(static_sram_bytes=sram,reference_matches_linked_build53=matched,reference_normalized_sha256=hashlib.sha256(fixture).hexdigest(),physical_samples_per_read=8,clock_pulses_per_read=8,shared_gpio_bits_preserved=True)
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
