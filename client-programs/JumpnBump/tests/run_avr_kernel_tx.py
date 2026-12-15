"""Actual AVR ring/ABI/timing tests, including consumer instruction interleavings."""
from pathlib import Path
import hashlib,json,shutil,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'tools'))
import cuex_source
src=cuex_source.select();out=root/'tests/build/kernel60-unit';out.mkdir(parents=True,exist_ok=True)
(out/'results.json').write_text('{"passed":false}\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
reference=root/'tests/build/kernel60-reference59/support.s'
text=reference.read_text();a=text.index('.global\tum_write\n');b=text.index('.global\tSetRenderingParameters\n',a)
(out/'reference.s').write_text('.text\n__zero_reg__=1\n'+text[a:b].replace('um_write','ReferenceWrite'))
(out/'storage.s').write_text('''
.section .bss
.global ring_guard,uart_tx_buf,uart_tx_head,uart_tx_tail
ring_guard: .space 4
uart_tx_buf: .space 64
.space 4
uart_tx_head: .space 1
uart_tx_tail: .space 1
.text
.global UnitWrite,ReferenceUnitWrite
UnitWrite:
 call um_write
 sts unit_value,r24
 ret
ReferenceUnitWrite:
 call ReferenceWrite
 sts unit_value,r24
 ret
''')
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-fno-common','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_kernel_tx_test.c',root/'tests/avr_core_abi.S',root/'kernel/uart_tx.s',out/'reference.s',out/'storage.s','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
symbols={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]
for n in ['phase','go','core_result','unit_value','input_byte','ring_guard','uart_tx_head','uart_tx_tail']:
 native+=f'#define S_{n.upper()} {symbols[n]&4095}\n'
native+=''.join(f'#define P_{key} {symbols[name]//2}\n' for key,name in [('WRITE','um_write'),('REFERENCE','ReferenceWrite')])
native+=r'''
static cu_state_cpu_t *cpu;
static unsigned cases,op,head,tail,payload,observed_tail,expected_tail,advance,interleave,live,entered,returned,step,return_pc,start,elapsed;
static unsigned long long cycles[2][2];
static unsigned calls[2][2],minimum[2][2]={{~0U,~0U},{~0U,~0U}},maximum[2][2],races;
static unsigned char expected[72];
static unsigned boot_mode,boot_entry,boot_end,boot_live,boot_done,boot_cycles,boot_writes;
static unsigned char boot_table[50];
static void fail(const char *s){fprintf(stderr,"kernel TX %s case=%u op=%u pc=%04x\n",s,cases,op,(cpu->pc&32767)*2);exit(2);}
void kernel_tx_trace(void){
 unsigned pc=cpu->pc&32767,at=pc*2,code=cpu->crom[at]|(cpu->crom[at+1]<<8);
 if(boot_mode){
  if(pc==boot_entry){boot_live=1;start=cpu->cycle;}
  if(boot_live && pc==boot_end){boot_live=0;boot_done=1;boot_cycles=cpu->cycle-start;}
  if(boot_live && ((code&0xfe0f)==0x920c || (code&0xfe0f)==0x8200)){
   unsigned ptr=(code&0xfe0f)==0x920c?26:30;
   unsigned address=cpu->iors[ptr]|(cpu->iors[ptr+1]<<8),value=cpu->iors[(code>>4)&31];
   if(boot_writes>=25 || address!=boot_table[boot_writes*2] || value!=boot_table[boot_writes*2+1])fail("startup I/O sequence");
   boot_writes++;
  }
  return;
 }
 if(!live)return;
 if(pc==(op?P_REFERENCE:P_WRITE)){
  if(entered++)fail("duplicate entry");start=cpu->cycle;
  unsigned sp=cpu->iors[0x5d]|(cpu->iors[0x5e]<<8);
  return_pc=(cpu->sram[(sp+1)&4095]<<8)|cpu->sram[(sp+2)&4095];
 }else if(entered && !returned && pc==return_pc){returned=1;elapsed=cpu->cycle-start;}
 if(!entered || returned)return;
 /* A concurrent single consumer can advance tail at any instruction edge.
  * It only consumes committed bytes; it never changes the producer head.
  */
 if(interleave && step==advance && cpu->sram[S_UART_TX_TAIL]!=cpu->sram[S_UART_TX_HEAD]){
  unsigned at=cpu->sram[S_UART_TX_TAIL];
  if(cpu->sram[S_RING_GUARD+4+at]!=(at==head?payload:expected[4+at]))fail("consumer saw unpublished payload");
  cpu->sram[S_UART_TX_TAIL]=(cpu->sram[S_UART_TX_TAIL]+1)&63;
  expected_tail=cpu->sram[S_UART_TX_TAIL];
  if(!op)races++;
 }
 step++;
 if((code&0xfe0f)==0x9000 && (cpu->crom[at+2]|(cpu->crom[at+3]<<8))==UART_TAIL_ADDRESS)
  observed_tail=cpu->sram[S_UART_TX_TAIL];
}
static void setup(void){
 if(cases<65536){head=cases&63;tail=(cases>>6)&63;payload=((cases>>12)*17+head*3+tail*7)&255;}
 else if(cases<98304){unsigned n=cases-65536;head=n&63;tail=(n&16384)?(head+1)&63:head;payload=(n>>6)&255;}
 else{unsigned n=cases-98304;head=n&63;tail=(n&64)?(head+1)&63:head;payload=(n*19)&255;}
 interleave=cases>=98304;advance=(cases-98304)>>7;
 for(unsigned k=0;k<72;k++)expected[k]=(cases*7+k*13)^90;
 memcpy(cpu->sram+S_RING_GUARD,expected,72);
 cpu->sram[S_UART_TX_HEAD]=head;cpu->sram[S_UART_TX_TAIL]=tail;cpu->sram[S_INPUT_BYTE]=payload;cpu->sram[S_UNIT_VALUE]=255;
 observed_tail=expected_tail=tail;entered=returned=step=elapsed=0;live=1;
}
static void check(void){
 live=0;if(!entered || !returned)fail("timing boundaries");
 unsigned accepted=((head+1)&63)!=observed_tail;
 if(accepted)expected[4+head]=payload;
 if(memcmp(expected,cpu->sram+S_RING_GUARD,72))fail("payload or guards");
 if(cpu->sram[S_UART_TX_TAIL]!=expected_tail)fail("producer changed consumer tail");
 if(cpu->sram[S_UART_TX_HEAD]!=(accepted?(head+1)&63:head) || cpu->sram[S_UNIT_VALUE]!=accepted)fail("head or boolean return");
 if(!interleave){cycles[op][accepted]+=elapsed;calls[op][accepted]++;if(elapsed<minimum[op][accepted])minimum[op][accepted]=elapsed;if(elapsed>maximum[op][accepted])maximum[op][accepted]=elapsed;}
}
int main(int argc,char **argv){
 cpu=cu_avr_get_state();memset(cpu->crom,255,sizeof cpu->crom);FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(cpu->crom,1,sizeof cpu->crom,f);fclose(f);
 if(argc==5){boot_mode=1;boot_entry=strtoul(argv[2],0,0)/2;boot_end=strtoul(argv[3],0,0)/2;
  if(strlen(argv[4])!=100)return 3;
  for(unsigned k=0;k<50;k++){char hex[3]={argv[4][k*2],argv[4][k*2+1],0};boot_table[k]=strtoul(hex,0,16);}
 }
 cu_avr_autofuse(FALSE);cu_avr_reset();
 for(unsigned steps=0;steps<16000000;steps++){
  cu_avr_run();if(boot_mode){if(boot_done){printf("{\"passed\":true,\"io_writes\":%u,\"cycles_to_video_init\":%u}\n",boot_writes,boot_cycles);return boot_writes==25?0:1;}continue;}
  unsigned result=cpu->sram[S_CORE_RESULT];
  if(result){printf("{\"passed\":%s,\"cases\":%u,\"instruction_boundary_consumes\":%u,\"timing\":[",result==165?"true":"false",cases,races);
   for(unsigned i=0;i<2;i++)for(unsigned j=0;j<2;j++)printf("%s{\"reference\":%u,\"accepted\":%u,\"calls\":%u,\"minimum\":%u,\"maximum\":%u,\"mean\":%.3f}",i||j?",":"",i,j,calls[i][j],minimum[i][j],maximum[i][j],(double)cycles[i][j]/calls[i][j]);
   puts("]}");return result==165 && cases==102400 && races?0:1;}
  unsigned phase=cpu->sram[S_PHASE];if(!phase)continue;
  if(phase==1){op=0;setup();}
  else if(phase==2){check();op=1;setup();}
  else if(phase==3){check();cases++;}
  else return 4;
  cpu->sram[S_PHASE]=0;cpu->sram[S_GO]=1;
 }
 fail("timeout");return 1;
}
'''
# Use the exact AVR LDS address, not the SRAM-ring index for address 0x0100.
native=native.replace('UART_TAIL_ADDRESS',str(symbols['uart_tx_tail']&65535))
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names)
runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-kernel-tx-core-') as tmp:
 local=Path(tmp);stub=local/'stub/SDL2';stub.mkdir(parents=True);(stub/'SDL.h').write_text('/* CPU only */\n')
 for f in src.glob('*.h'):shutil.copyfile(f,local/f.name)
 for n in names:shutil.copyfile(src/n,local/n)
 f=local/'cu_avr_n.h';code=f.read_text();needle=' /* GDB stuff should be added here later */';assert needle in code
 f.write_text(code.replace(needle,' extern void kernel_tx_trace(void); kernel_tx_trace();\n'+needle,1))
 run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
 with tempfile.TemporaryDirectory(prefix='jnb-kernel-tx-sd-') as sd:
  report=json.loads(run([runner,blob],cwd=sd))
  startup=[];baseline_table=None
  for name,path in [('reference',reference.parent/'JumpnBump.elf'),('production',root/'default/JumpnBump.elf')]:
   boot_symbols={a[2]:int(a[0],16) for line in run(['avr-nm',path]).splitlines() if len(a:=line.split())==3}
   boot_blob=out/(name+'-boot.bin');run(['avr-objcopy','-O','binary','-R','.eeprom',path,boot_blob]);data=boot_blob.read_bytes()
   table=data[boot_symbols['io_table']:boot_symbols['io_table']+50]
   if baseline_table is None:baseline_table=table
   assert table==baseline_table,'Startup register values changed'
   check=json.loads(run([runner,boot_blob,boot_symbols['Initialize'],boot_symbols['InitializeVideoMode'],table.hex()],cwd=sd))
   startup.append(dict(name=name,**check))
  assert startup[1]['cycles_to_video_init']<startup[0]['cycles_to_video_init']
  report['startup']=startup
cuex_source.unchanged(src,record)
assert report['passed'] and report['cases']==102400
report.update(cuex=record,production_sha256=hashlib.sha256((root/'kernel/uart_tx.s').read_bytes()).hexdigest(),reference_sha256=hashlib.sha256(reference.read_bytes()).hexdigest())
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='cuex'}))
