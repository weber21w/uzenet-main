"""Real AVR row traversal versus an independent native pixel oracle."""
from pathlib import Path
import argparse,hashlib,json,subprocess,tempfile,shutil,sys
parser=argparse.ArgumentParser();parser.add_argument('--aligned',action='store_true');parser.add_argument('--byte-step',action='store_true');parser.add_argument('--scratch-mask',action='store_true');parser.add_argument('--source-byte-step',action='store_true');parser.add_argument('--packed',action='store_true');args=parser.parse_args()
root=Path(__file__).resolve().parents[1];out=root/('tests/build/material-row'+('-aligned' if args.aligned else '')+('-byte' if args.byte_step else '')+('-scratch' if args.scratch_mask else '')+('-source' if args.source_byte_step else '')+('-packed' if args.packed else ''));out.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(root/'tools'));import cuex_source
src=cuex_source.select();stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc',f'-DM18_PACKED_SOURCE_ROWS={int(args.packed)}','-Djnb_m18_player_pixels=row_pixels',f'-DM18_BYTE_STEP_SOURCE_ROWS={int(args.source_byte_step)}',f'-DM18_ALIGNED_MATERIAL_PALETTES={int(args.aligned)}',f'-DM18_BYTE_STEP_RAM_ROWS={int(args.byte_step)}',f'-DJNB_TEST_ROW_SCRATCH_MASK={int(args.scratch_mask)}','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_material_row_test.c',root/'tests/avr_material_row_abi.S','-x','assembler-with-cpp',root/'videoModeRcProAm/m18_blit.s','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16)&4095 for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
if args.byte_step:assert syms['rcproam_vm_ram_tiles']%8==0
if args.source_byte_step:assert syms['row_pixels']%16==0
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]
native+=''.join(f'#define S_{n.upper()} {syms[n]}\n' for n in ('phase','go','result','parameters','row_map','rcproam_vm_ram_tiles','row_pixels'))
native+=f'#define ALIGNED_PALETTE {int(args.aligned)}\n'
native+=f'#define PACKED_SOURCE {int(args.packed)}\n'
native+=r'''
static unsigned word(cu_state_cpu_t *c,unsigned a){return c->sram[a]|(c->sram[a+1]<<8);}
int main(int argc,char **argv){
 cu_state_cpu_t *c=cu_avr_get_state();memset(c->crom,255,sizeof c->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(c->crom,1,sizeof c->crom,f);fclose(f);
 unsigned char original[256];memcpy(original,c->crom+S_ROW_PIXELS,256);
 if(PACKED_SOURCE)for(unsigned i=0;i<128;i++)c->crom[S_ROW_PIXELS+i]=original[i*2]|(original[i*2+1]<<4);
 cu_avr_autofuse(FALSE);cu_avr_reset();unsigned cases=0,page_end_pixels=0,page_end_opaque=0,source_end=0,source_start=0;unsigned char expected[2304],map[3];
 if(S_RCPROAM_VM_RAM_TILES+2304>4096)return 3;
 for(unsigned steps=0;steps<8000000;steps++){
  cu_avr_run();unsigned status=c->sram[S_RESULT];
  if(status){printf("{\"passed\":%s,\"cases\":%u,\"status\":%u,\"page_end_pixels\":%u,\"page_end_opaque\":%u,\"source_page_end_pixels\":%u,\"source_page_start_pixels\":%u}\n",status==165?"true":"false",cases,status,page_end_pixels,page_end_opaque,source_end,source_start);return status==165 && cases==221185?0:1;}
  unsigned phase=c->sram[S_PHASE];if(!phase)continue;
  if(phase==1){
   for(unsigned k=0;k<2304;k++)expected[k]=(k*13+cases*7)^90;
   memcpy(c->sram+S_RCPROAM_VM_RAM_TILES,expected,sizeof expected);
   memcpy(map,c->sram+S_ROW_MAP,3);
   unsigned src=word(c,S_PARAMETERS),pal=word(c,S_PARAMETERS+2),bits=word(c,S_PARAMETERS+4);
   if(PACKED_SOURCE){src+=S_ROW_PIXELS;c->sram[S_PARAMETERS]=src;c->sram[S_PARAMETERS+1]=src>>8;}
   /* Exercise every byte alignment/page crossing in generic mode, and all
    * sixteen nibble-aligned offsets in the optimized mode. */
   pal+=ALIGNED_PALETTE?16*(cases%16):cases%256;
   c->sram[S_PARAMETERS+2]=pal;c->sram[S_PARAMETERS+3]=pal>>8;
   for(unsigned k=0;k<16;k++)c->crom[pal+k]=(k*29+cases*3)^0x5a;
   unsigned off=word(c,S_PARAMETERS+6),flags=word(c,S_PARAMETERS+8),flip=flags>>8,count=flags&255;
   if(PACKED_SOURCE && cases>=131072 && cases<147456){
    unsigned clipped=cases%(17-count);src=(src&~15U)+(flip?15-clipped:clipped);
    c->sram[S_PARAMETERS]=src;c->sram[S_PARAMETERS+1]=src>>8;
   }
   for(unsigned k=0;k<count;k++){
    if((src&255)==255)source_end++;if((src&255)==0)source_start++;
    unsigned tile=map[((off&7)+k)/8],at=tile*64+(off&248)+(((off&7)+k)&7);
    if(tile!=255 && ((S_RCPROAM_VM_RAM_TILES+at)&255)==255){page_end_pixels++;if(flip?(bits&1):(bits&32768))page_end_opaque++;}
    if(tile!=255 && (flip?(bits&1):(bits&32768)))expected[at]=c->crom[pal+(PACKED_SOURCE?original[(src-2*S_ROW_PIXELS)&255]:c->crom[src])];
    src=(src+(flip?-1:1))&65535;bits=flip?bits>>1:(bits<<1)&65535;
   }
  }else if(phase==2){
   if(memcmp(expected,c->sram+S_RCPROAM_VM_RAM_TILES,sizeof expected) || memcmp(map,c->sram+S_ROW_MAP,3)){
    fprintf(stderr,"pixel/guard mismatch in case %u\n",cases);return 1;
   }
   cases++;
  }else return 4;
  c->sram[S_PHASE]=0;c->sram[S_GO]=1;
 }
 fprintf(stderr,"material-row timeout after %u cases\n",cases);return 1;
}
'''
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c']
record=cuex_source.fingerprint(src,names)
runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-material-core-') as temp:
    local=Path(temp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for n in names:shutil.copyfile(src/n,local/n)
    run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-material-sd-') as sd:report=json.loads(run([runner,blob],cwd=sd))
assert report['page_end_pixels']>0 and report['page_end_opaque']>0,report
assert report['source_page_end_pixels'] and report['source_page_start_pixels']
cuex_source.unchanged(src,record)
report.update(aligned_palette=args.aligned,byte_step=args.byte_step,scratch_mask=args.scratch_mask,source_byte_step=args.source_byte_step,packed_source=args.packed,cuex=record,production_sha256=hashlib.sha256((root/'videoModeRcProAm/m18_blit.s').read_bytes()).hexdigest())
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='cuex'}),flush=True)
