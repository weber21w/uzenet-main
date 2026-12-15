"""Real bulk SPI memory, byte transcript, transfer spacing, CS and ABI checks."""
from pathlib import Path
import argparse,hashlib,json,os,shutil,subprocess,tempfile,sys
p=argparse.ArgumentParser();p.add_argument('--reference',action='store_true');p.add_argument('--banks',type=int,choices=(2,64),default=64)
p.add_argument('--overlay',type=Path);p.add_argument('--output',type=Path);p.add_argument('--baseline55',action='store_true');p.add_argument('--interrupts',action='store_true');p.add_argument('--pipelined',action='store_true');args=p.parse_args()
root=Path(__file__).resolve().parents[1];kernel=root/'kernel/spiram.s'
shared_sha=hashlib.sha256(kernel.read_bytes()).hexdigest()
out=(args.output or root/f'tests/build/spi57-unit{args.banks}{"-reference" if args.reference else ""}{"-irq" if args.interrupts else ""}').resolve()
sys.path.insert(0,str(root/'tools'))
import cuex_source
out.mkdir(parents=True,exist_ok=True);src=cuex_source.select()
core_names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c']
core_record=cuex_source.fingerprint(src,core_names)
stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
assembly=kernel
if not args.reference:
 assembly=out/'spiram.s';run(['python3',args.overlay or root/'tools/build_spi_bulk.py',kernel,assembly])
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-fno-common','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',*(['-DJNB_SPI_TEST_IRQ=1'] if args.interrupts else []),root/'tests/avr_spi_bulk_test.c',root/'tests/avr_spi_bulk_abi.S','-x','assembler-with-cpp',assembly,'-o',elf])
size=run(['avr-size',elf]).splitlines()[-1].split();sram=int(size[1])+int(size[2]);assert sram<3000
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
assert bool(syms.get('JnbFastSpiBulk'))==(not args.reference)
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]+'\n#include "cu_spir.h"\n'
native+=''.join(f'#define S_{n.upper()} {syms[n]&4095}\n' for n in ('phase','go','result','parameters','bulk_buffer','bulk_write'))
native+=f'#define CHIP_BYTES {args.banks*65536}U\n'
native+=f'#define PIPELINED_READ {int(args.pipelined)}\n'
native+=f'#define SPI_IRQ_ADDRESS {syms.get("bulk_interrupts",0)&4095}\n'
native+=r'''
static cu_state_cpu_t *cpu;
static unsigned live,selected,writes,reads,opened,closed,last_write,has_write;
static unsigned request_addr,request_len,request_offset,request_write;
static unsigned cases,signature=2166136261U;
static unsigned min_read=~0U,min_data_write=~0U,min_read_period=~0U,min_end=~0U;
static unsigned dummy_cycles[2304];
static unsigned first_cycle;
static unsigned long long read_cycles,write_cycles;
static unsigned long long read_bytes,write_bytes,wire_writes,wire_reads;
static unsigned char expected[2340];
static void fail(const char *s){fprintf(stderr,"bulk %s in case %u pc=%04x writes=%u reads=%u\n",s,cases,(cpu->pc&32767)*2,writes,reads);exit(2);}
static unsigned byte_at(unsigned a){return ((a*17+(a>>8)*31+(a>>16)*47)^90)&255;}
static unsigned word(unsigned a){return cpu->sram[a]|(cpu->sram[a+1]<<8);}
static void lower(unsigned *p,unsigned v){if(v<*p)*p=v;}
void bulk_trace(void){
 if(!live)return;
 unsigned pc=(cpu->pc&32767)*2,op=cpu->crom[pc]|(cpu->crom[pc+1]<<8),cycle=cpu->cycle;
 if(((op&0xff00)==0x9800 || (op&0xff00)==0x9a00) && ((op>>3)&31)==2 && (op&7)==4){
  if((op&0xff00)==0x9800){if(selected || opened)fail("duplicate CS start");selected=1;opened++;has_write=0;first_cycle=cycle;}
  else{if(!selected || !has_write)fail("bad CS end");unsigned gap=cycle-last_write;lower(&min_end,gap);if(gap<17)fail("CS hold violates 17-clock hardware floor");if(request_write)write_cycles+=cycle-first_cycle;else read_cycles+=cycle-first_cycle;selected=0;closed++;}
 }else if((op&0xf800)==0xb800 && (((op>>5)&0x30)|(op&15))==0x2e){
  if(!selected)fail("write outside CS");
  if(has_write){unsigned gap=cycle-last_write;if(gap<17)fail("SPI write violates 17-clock hardware floor");if(writes>=5){if(request_write)lower(&min_data_write,gap);else lower(&min_read_period,gap);}}
  unsigned value=cpu->iors[(op>>4)&31],want;
  if(writes==0)want=request_write?2:3;
  else if(writes<4)want=(request_addr>>(8*(3-writes)))&255;
  else if(request_write){if(writes-4>=request_len)fail("extra data write");want=expected[request_offset+writes-4];}
  else want=255;
  if(value!=want)fail("SPI byte transcript");
  if(!request_write && writes>=4){if(writes-4>=request_len)fail("extra dummy");dummy_cycles[writes-4]=cycle;}
  last_write=cycle;has_write=1;writes++;
 }else if((op&0xf800)==0xb000 && (((op>>5)&0x30)|(op&15))==0x2e){
  unsigned ahead=PIPELINED_READ && reads+1<request_len;
  if(!selected || !has_write || request_write || writes!=5+reads+ahead)fail("unexpected SPI read");
  unsigned gap=cycle-dummy_cycles[reads];lower(&min_read,gap);if(gap<17)fail("SPI read before receive latch completes");reads++;
 }
}
int main(int argc,char **argv){
 cpu=cu_avr_get_state();memset(cpu->crom,255,sizeof cpu->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(cpu->crom,1,sizeof cpu->crom,f);fclose(f);
 cu_spir_set_size(CHIP_BYTES/65536);cu_avr_autofuse(FALSE);cu_avr_reset();unsigned initialized=0;
 unsigned char *ram=cu_spir_get_state()->ram;
 for(unsigned step=0;step<8000000;step++){
  cu_avr_run();unsigned status=cpu->sram[S_RESULT];
  if(status){
   printf("{\"passed\":%s,\"cases\":%u,\"status\":%u,\"case_signature\":%u,\"read_bytes\":%llu,\"write_bytes\":%llu,\"wire_writes\":%llu,\"wire_reads\":%llu,\"minimum_read_delay\":%u,\"minimum_read_dummy_period\":%u,\"minimum_data_write_period\":%u,\"minimum_final_hold\":%u,\"read_cs_cycles\":%llu,\"write_cs_cycles\":%llu}\n",status==165?"true":"false",cases,status,signature,read_bytes,write_bytes,wire_writes,wire_reads,min_read,min_read_period,min_data_write,min_end,read_cycles,write_cycles);
   if(SPI_IRQ_ADDRESS)fprintf(stderr,"Timer1 overflow interrupts: %u\n",word(SPI_IRQ_ADDRESS));
   return status==165 && cases==7304?0:1;
  }
  unsigned phase=cpu->sram[S_PHASE];if(!phase)continue;
  if(phase==1){
   if(!initialized){for(unsigned a=0;a<CHIP_BYTES;a++)ram[a]=byte_at(a);initialized=1;}
   request_addr=word(S_PARAMETERS+2)|((unsigned)word(S_PARAMETERS)<<16);request_len=word(S_PARAMETERS+6);
   request_offset=word(S_PARAMETERS+4)-S_BULK_BUFFER;request_write=cpu->sram[S_BULK_WRITE];
   if(!request_len || request_offset+request_len>sizeof expected)fail("bad case shape");
   for(unsigned k=0;k<sizeof expected;k++)expected[k]=(k*13+cases*7)^90;
   memcpy(cpu->sram+S_BULK_BUFFER,expected,sizeof expected);
   if(!request_write)for(unsigned k=0;k<request_len;k++)expected[request_offset+k]=byte_at((request_addr+k)&(CHIP_BYTES-1));
   unsigned values[]={request_addr,request_len,request_offset,request_write};
   for(unsigned k=0;k<4;k++)signature=(signature^values[k])*16777619U;
   writes=reads=opened=closed=selected=has_write=0;live=1;cpu->iors[0x4d]&=~64;
  }else if(phase==2){
   live=0;
   if(opened!=1 || closed!=1 || selected || writes!=request_len+4 || reads!=(request_write?0:request_len))fail("transaction count");
   if((cpu->iors[0x4d]&64) || !(cpu->iors[0x22]&16))fail("collision or selected chip");
   if(memcmp(cpu->sram+S_BULK_BUFFER,expected,sizeof expected))fail("SRAM data or guards");
   for(unsigned k=0;k<request_len;k++){
    unsigned a=(request_addr+k)&(CHIP_BYTES-1),want=request_write?expected[request_offset+k]:byte_at(a);
    if(ram[a]!=want)fail("SPI data");
   }
   for(unsigned k=1;k<=32;k++){
    unsigned a=(request_addr-k)&(CHIP_BYTES-1),b=(request_addr+request_len+k-1)&(CHIP_BYTES-1);
    if(ram[a]!=byte_at(a) || ram[b]!=byte_at(b))fail("SPI guards");
   }
   if(request_write){for(unsigned k=0;k<request_len;k++){unsigned a=(request_addr+k)&(CHIP_BYTES-1);ram[a]=byte_at(a);}write_bytes+=request_len;}
   else read_bytes+=request_len;
   wire_writes+=writes;wire_reads+=reads;cases++;
  }else return 4;
  cpu->sram[S_PHASE]=0;cpu->sram[S_GO]=1;
 }
 fprintf(stderr,"bulk timeout after %u cases\n",cases);return 1;
}
'''
(out/'runner.c').write_text(native)
names=core_names;runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-bulk-core-') as temp:
 local=Path(temp)
 for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
 for n in names:shutil.copyfile(src/n,local/n)
 p=local/'cu_avr_n.h';s=p.read_text();needle=' /* GDB stuff should be added here later */';assert s.count(needle)==1
 p.write_text(s.replace(needle,' extern void bulk_trace(void); bulk_trace();\n'+needle))
 run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-bulk-sd-') as sd:report=json.loads(run([runner,blob],cwd=sd))
assert report['passed'] and report['cases']==7304
assert report['minimum_read_delay']==17,report
assert report['minimum_read_dummy_period']==(16 if args.pipelined else 18),report
assert report['minimum_data_write_period']==(18 if args.reference else 17),report
assert report['minimum_final_hold']>=17,report
assert hashlib.sha256(kernel.read_bytes()).hexdigest()==shared_sha
report.update(reference=args.reference,baseline55=args.baseline55,interrupts=args.interrupts,banks=args.banks,private_spi_sha256=shared_sha,static_sram_bytes=sram)
cuex_source.unchanged(src,core_record);report['cuex']=core_record
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
