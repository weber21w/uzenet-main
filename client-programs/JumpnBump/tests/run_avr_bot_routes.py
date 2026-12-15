"""All platform pairs through real bot input/physics, with deterministic trace hashes."""
from pathlib import Path
import argparse,hashlib,json,shutil,subprocess,sys,tempfile
parser=argparse.ArgumentParser();versions=parser.add_mutually_exclusive_group();versions.add_argument('--baseline62',action='store_true');versions.add_argument('--baseline63',action='store_true');versions.add_argument('--baseline64',action='store_true');versions.add_argument('--baseline65',action='store_true');versions.add_argument('--reference-directory',type=Path);parser.add_argument('--repeat',action='store_true');parser.add_argument('--seeds',type=int,nargs='+',default=[17,93]);parser.add_argument('--output',type=Path);args=parser.parse_args()
assert args.seeds and all(0<=seed<=255 for seed in args.seeds)
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'tools'));import cuex_source
src=cuex_source.select();build=json.loads((root/'official-rom.json').read_text())['build'];suffix='-baseline62' if args.baseline62 else '-baseline63' if args.baseline63 else '-baseline64' if args.baseline64 else '-baseline65' if args.baseline65 else '-reference' if args.reference_directory else '';out=(args.output or root/f'tests/build/bot-nav{build}-walk{suffix}').resolve();out.mkdir(parents=True,exist_ok=True)
(out/'results.json').write_text('{"passed":false}\n')
stub=out/'stub';(stub/'SDL2').mkdir(parents=True,exist_ok=True);(stub/'SDL2/SDL.h').write_text('/* CPU only */\n');shutil.copyfile(root/'tests/stubs/uzebox.h',stub/'uzebox.h')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
flags=['-mmcu=atmega644','-Os','-fsigned-char','-ffunction-sections','-fdata-sections','-DJNB_REAL_BUTTONS=1','-DJNB_AUDIO=1',f'-DJNB_BOT_NAV={int(not args.baseline62)}','-I'+str(stub),'-I'+str(root),'-I'+str(root/'gameplay')]
elf=out/'test.elf';blob=out/'test.bin'
bot_sources=[root/'gameplay/jnb_bot.S',root/'gameplay/jnb_bot_nav.S']
if args.baseline62:
    (out/'points.S').write_text('#include "'+str(root/'gameplay/jnb_bot_routes.inc')+'"\n')
    bot_sources=[root/'tests/build/bot-nav63-reference62/jnb_bot.S',out/'points.S']
if args.baseline63:
    bot_sources=[root/'tests/build/bot-nav64-reference63/jnb_bot.S',root/'tests/build/bot-nav64-reference63/jnb_bot_nav.S']
if args.baseline64:
    bot_sources=[root/'tests/build/bot-nav65-reference64/jnb_bot.S',root/'tests/build/bot-nav65-reference64/jnb_bot_nav.S']
if args.baseline65:
    bot_sources=[root/'tests/build/bot-nav66-reference65/jnb_bot.S',root/'tests/build/bot-nav66-reference65/jnb_bot_nav.S']
if args.reference_directory:
    args.reference_directory=args.reference_directory.resolve()
    assert args.reference_directory.is_relative_to(root),'Retain reference sources inside the project for provenance'
    bot_sources=[args.reference_directory/'jnb_bot.S',args.reference_directory/'jnb_bot_nav.S']
route_data=root/'gameplay/jnb_bot_routes.inc' if args.baseline62 else bot_sources[-1].parent/'jnb_bot_routes.inc'
run(['avr-gcc',*flags,'-Wl,--gc-sections',root/'tests/avr_bot_route_walk.c',*[root/'gameplay'/name for name in ['jnb_core.S','jnb_motion.S','jnb_physics.S','jnb_step.S','jnb_input.S','jnb_dispatch.S','jnb_collision.S']],*bot_sources,'-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
symbols={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
assert symbols['ban_map']<65536
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]
for name in ['route_phase','route_go','route_result','route_request','route_reached','route_ticks','route_ai_peak','route_physics_peak','route_decisions','route_trace','player','jnb_bot_dist','jnb_bot_roam','jnb_bot_hold','budget_scenes','budget_input_peak','budget_physics_peak','budget_combined_peak']:
    native+=f'#define S_{name.upper()} {symbols[name]&4095}\n'
native+='static const unsigned char seeds[]={'+','.join(map(str,args.seeds))+'};\n'
native+=r'''
static unsigned word(cu_state_cpu_t *c,unsigned a){return c->sram[a]|(c->sram[a+1]<<8);}
int main(int argc,char **argv){
 cu_state_cpu_t *c=cu_avr_get_state();memset(c->crom,255,sizeof c->crom);FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(c->crom,1,sizeof c->crom,f);fclose(f);
 cu_avr_autofuse(FALSE);cu_avr_reset();unsigned cases=0,last=~0U;FILE *trace=argc==6?fopen(argv[5],"w"):0;puts("[");
 for(unsigned steps=0;steps<400000000;steps++){
  cu_avr_run();if(c->sram[S_ROUTE_RESULT]){
   if(argc==3){FILE *b=fopen(argv[2],"w");if(!b)return 4;
    fprintf(b,"{\"scenes\":%u,\"input_peak_cycles\":%u,\"physics_peak_cycles\":%u,\"combined_peak_cycles\":%u}\n",word(c,S_BUDGET_SCENES),word(c,S_BUDGET_INPUT_PEAK),word(c,S_BUDGET_PHYSICS_PEAK),word(c,S_BUDGET_COMBINED_PEAK));fclose(b);}
   puts("]");return c->sram[S_ROUTE_RESULT]==165?0:1;}
  unsigned phase=c->sram[S_ROUTE_PHASE];
  if(trace && !phase && word(c,S_ROUTE_TICKS)!=last){last=word(c,S_ROUTE_TICKS);fprintf(trace,"%u,%d,%d,%d,%d,%u,%u,%u,%u,%u\n",last,(int16_t)word(c,S_PLAYER),(int16_t)word(c,S_PLAYER+2),(int16_t)word(c,S_PLAYER+4),(int16_t)word(c,S_PLAYER+6),c->sram[S_PLAYER+8],c->sram[S_PLAYER+9],c->sram[S_JNB_BOT_DIST],c->sram[S_JNB_BOT_ROAM],c->sram[S_JNB_BOT_HOLD]);}
  if(!phase)continue;
  if(phase==1){
   if(cases==(argc==6?1:28*28*sizeof(seeds)))c->sram[S_ROUTE_REQUEST]=255;
   else{c->sram[S_ROUTE_REQUEST]=argc==6?atoi(argv[2]):cases/28%28;c->sram[S_ROUTE_REQUEST+1]=argc==6?atoi(argv[3]):cases%28;c->sram[S_ROUTE_REQUEST+2]=argc==6?atoi(argv[4]):seeds[cases/(28*28)];}
  }else if(phase==2){
   if(cases)puts(",");
   unsigned trace=0;for(unsigned i=0;i<4;i++)trace|=(unsigned)c->sram[S_ROUTE_TRACE+i]<<(8*i);
   printf("[%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u]",argc==6?atoi(argv[2]):cases/28%28,argc==6?atoi(argv[3]):cases%28,argc==6?atoi(argv[4]):seeds[cases/(28*28)],c->sram[S_ROUTE_REACHED],
    word(c,S_ROUTE_TICKS),word(c,S_ROUTE_AI_PEAK),word(c,S_ROUTE_PHYSICS_PEAK),word(c,S_ROUTE_DECISIONS),trace,
    word(c,S_PLAYER),word(c,S_PLAYER+2),c->sram[S_JNB_BOT_DIST]);cases++;
  }else return 4;
  c->sram[S_ROUTE_PHASE]=0;c->sram[S_ROUTE_GO]=1;
 }
 fputs("bot route walk timeout\n",stderr);return 3;
}
'''
(out/'runner.c').write_text(native)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names)
with tempfile.TemporaryDirectory(prefix='jnb-nav-walk-core-') as tmp:
    local=Path(tmp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for name in names:shutil.copyfile(src/name,local/name)
    runner=out/'runner';run(['cc','-O2','-w','-I'+str(stub),'-I'+str(local),out/'runner.c',*[local/name for name in names],'-o',runner])
    with tempfile.TemporaryDirectory(prefix='jnb-nav-walk-sd-') as sd:
        cases=json.loads(run([runner,blob,out/'budget.json'],cwd=sd))
        if args.repeat:
            repeated=json.loads(run([runner,blob,out/'budget-repeat.json'],cwd=sd))
            assert repeated==cases,'Identical seed/input replay changed navigation/trace hashes'
            assert (out/'budget.json').read_bytes()==(out/'budget-repeat.json').read_bytes()
cuex_source.unchanged(src,record)
(out/'cases.json').write_text(json.dumps(cases)+'\n')
assert len(cases)==28*28*len(args.seeds)
budget=json.loads((out/'budget.json').read_text());assert budget['scenes']==1568 and budget['combined_peak_cycles']<40000
report={'passed':True,'all_routes_reached':all(v[3] for v in cases),'deterministic_replay':args.repeat,'baseline62':args.baseline62,'baseline63':args.baseline63,'baseline64':args.baseline64,'baseline65':args.baseline65,'reference_directory':str(args.reference_directory.relative_to(root)) if args.reference_directory else None,'seeds':args.seeds,'fixture_sha256':hashlib.sha256((root/'tests/bot_nav_fixture_points.h').read_bytes()).hexdigest(),'cases':len(cases),'reached':sum(v[3] for v in cases),
        'timeout_pairs':[v for v in cases if not v[3]],'maximum_ai_cycles':max(v[5] for v in cases),
        'maximum_physics_cycles':max(v[6] for v in cases),'simulation_budget':budget,'cuex':record,
        'source_sha256':{str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [*bot_sources,
            route_data,root/'tests/avr_bot_route_walk.c',root/'tests/bot_nav_fixture_points.h'] if p.is_relative_to(root)}}
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='cuex'}),flush=True)
