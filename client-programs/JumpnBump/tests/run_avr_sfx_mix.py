"""Exact PCM-pair/length/ABI tests on current CUEX with the actual SPI device."""
from pathlib import Path
import argparse,hashlib,json,os,shutil,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools'))
import cuex_source
p=argparse.ArgumentParser();p.add_argument('--interrupts',action='store_true');args=p.parse_args()
src=cuex_source.select()
out=root/('tests/build/assembly58-mix-unit'+('-irq' if args.interrupts else ''))
out.mkdir(parents=True,exist_ok=True)
(out/'results.json').write_text(json.dumps({'passed':False,'complete':False})+'\n')
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c']
record=cuex_source.fingerprint(src,names)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
reference=root/'tests/build/assembly58-reference57/jnb_mix.s'
assert sha(reference)=='9b0f1aba5fd4fb1fbf0845be2c1be8884f2d2ca863cc380d7f4825b891a3fd9e'
text=reference.read_text().replace('JnbMixSfxSamples','ReferenceMixSfxSamples')
(out/'reference.s').write_text(text)
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-fno-common','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
     *(['-DJNB_MIX_TEST_IRQ=1'] if args.interrupts else []),root/'tests/avr_sfx_mix_test.c',root/'tests/avr_core_abi.S',
     '-x','assembler-with-cpp',root/'audio/jnb_mix.s',out/'reference.s',root/'kernel/spiram.s','-o',elf])
size=run(['avr-size',elf]).splitlines()[-1].split();sram=int(size[1])+int(size[2]);assert sram<3000
run(['avr-objcopy','-O','binary',elf,blob])
symbols={a[2]:int(a[0],16) for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
assert 'jnb_sfx_scale' not in symbols # exact arithmetic replaces the flash table
native=(root/'tests/avr_core_runner.c').read_text()
native=native.replace('static unsigned read32',r'''
#include "cu_spir.h"
static cu_state_cpu_t *mix_cpu;
static unsigned last_out,have_out,minimum_read=~0U,minimum_period=~0U,reads;
void mix_trace(void){
 unsigned pc=(mix_cpu->pc&32767)*2,op=mix_cpu->crom[pc]|(mix_cpu->crom[pc+1]<<8);
 if((op&0xf800)==0xb800 && (((op>>5)&0x30)|(op&15))==0x2e){
  if(have_out && pc>=MIX_BEGIN && pc<MIX_END){
   unsigned gap=mix_cpu->cycle-last_out;if(gap<minimum_period)minimum_period=gap;
   if(gap<17){fprintf(stderr,"mixer SPI OUT spacing %u\n",gap);exit(3);}
  }
  last_out=mix_cpu->cycle;have_out=1;
 }
 if((op&0xf800)==0xb000 && (((op>>5)&0x30)|(op&15))==0x2e && pc>=MIX_BEGIN && pc<MIX_END){
  unsigned gap=mix_cpu->cycle-last_out;if(gap<minimum_read)minimum_read=gap;reads++;
  if(!have_out || gap<17 || (mix_cpu->iors[0x4d]&64)){fprintf(stderr,"mixer SPI read timing/collision\n");exit(4);}
 }
}
static unsigned read32''')
native=native.replace('cu_avr_autofuse(FALSE);cu_avr_reset();','mix_cpu=cpu;cu_spir_set_size(2);cu_avr_autofuse(FALSE);cu_avr_reset();')
native=native.replace('puts("]}");',r'printf("],\"minimum_read_delay\":%u,\"minimum_write_period\":%u,\"spi_reads\":%u}\n",minimum_read,minimum_period,reads);')
native='#define MIX_BEGIN '+str(symbols['JnbMixSfxSamples'])+'\n#define MIX_END '+str(symbols['jnb_mix_end'])+'\n'+native
(out/'runner.c').write_text(native)
runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-sfx-core-') as temp:
 local=Path(temp);stub=local/'stub/SDL2';stub.mkdir(parents=True);(stub/'SDL.h').write_text('/* CPU only */\n')
 for f in src.glob('*.h'):shutil.copyfile(f,local/f.name)
 for n in names:shutil.copyfile(src/n,local/n)
 f=local/'cu_avr_n.h';code=f.read_text();needle=' /* GDB stuff should be added here later */';assert needle in code
 f.write_text(code.replace(needle,' extern void mix_trace(void); mix_trace();\n'+needle,1))
 run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
 with tempfile.TemporaryDirectory(prefix='jnb-sfx-sd-') as sd:
  result=json.loads(run([runner,blob,*[hex(symbols[n]) for n in ['core_result','core_cases','core_clocks']]],cwd=sd))
cuex_source.unchanged(src,record)
assert result['result']==165 and result['cases']==5120 and result['clocks'][3]==587776,result
assert result['spi_reads']==587776 and result['minimum_read_delay']>=17 and result['minimum_write_period']>=17
# Build 73 trades a small arithmetic cost for 232 flash bytes, preserving PCM.
assert bool(result['clocks'][2])==args.interrupts
result.update(passed=True,complete=True,interrupts=args.interrupts,static_sram_bytes=sram,cuex=record,
              pcm_pairs=65536,reference_sha256=sha(reference),production_sha256=sha(root/'audio/jnb_mix.s'))
(out/'results.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({k:v for k,v in result.items() if k!='cuex'}),flush=True)
