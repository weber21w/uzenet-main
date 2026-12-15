"""Whole AVR frame coordinator: display-list semantics, call order, state, ABI."""
from pathlib import Path
import argparse,json,os,subprocess,tempfile,shutil,random
parser=argparse.ArgumentParser();parser.add_argument('--compact',action='store_true');args=parser.parse_args()
root=Path(__file__).resolve().parents[1];out=root/('tests/build/frame53-unit-compact' if args.compact else 'tests/build/frame53-unit');out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):
 try:return subprocess.check_output([str(v) for v in a],text=True,**kw)
 except subprocess.CalledProcessError as e:
  print(e.output,flush=True);raise
rng=random.Random(53);lists=[]
for k in range(512):
 if k==0:entries=[(0,2,0,0,1),(160,2,0,0,2),(160,1,0,256,2)]
 elif k==1:entries=[]
 else:
  lines=[0,0,rng.randrange(1,168),rng.randrange(1,168),160,169,254]
  if k%4:lines.sort()
  entries=[(y,rng.randrange(4),rng.choice([0,7,112,65535,rng.randrange(65536)]),rng.choice([0,96,256,65535,rng.randrange(65536)]),rng.randrange(256)) for y in lines[:7]]
 entries.extend([(255,0,0,0,0)]*(8-len(entries)));lists.append(entries)
(out/'frame_lists.h').write_text('const M18DisplayListEntry frame_lists[512][8] PROGMEM={\n'+',\n'.join('{'+','.join('{'+','.join(map(str,e))+'}' for e in row)+'}' for row in lists)+'\n};\n')
options={'M18_ASM_BLIT':1,'JNB_AUDIO':1,'M18_ROW_VRAM16':1,'M18_FLASH_BG_FETCH':1,'M18_DISPLAY_LIST':1,'M18_DISPLAY_LIST_PGM':1,'M18_SPARSE_COLUMN_LIST':1,'M18_SPRITE_VIEW_MASKS':1,'M18_SPRITE_MATERIALS':1,'M18_SPRITE_MASKS':1,'M18_SPRITE_FLIPS':1,'M18_SPRITE_PALETTE_PGM':1,'M18_KEEP_RAM_TILES_LIST':0,'M18_PARTICLES':0,'M18_OPAQUE_CELLS':0,'M18_MAX_SPRITES':4,'M18_MAX_SPRITE_WIDTH':16,'M18_MAX_SPRITE_HEIGHT':16,'M18_RAM_TILES':36,'M18_VISIBLE_LINES':168,'M18_MAX_SPLITS':1,'M18_FAST_ROW_COMPOSITE':1}
flags=['-mmcu=atmega644','-Os','-mcall-prologues','-fno-move-loop-invariants','-fno-common','-ffunction-sections','-fdata-sections','-I'+str(root),'-I'+str(out),*[f'-D{k}={v}' for k,v in options.items()]]
reference=out/'reference.o';elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc',*flags,'-DM18_ASM_FRAME=0','-DM18ProcessSprites=FrameReference','-c',root/'rcproam_spivram_mode.c','-o',reference])
test_source=root/'tests/avr_frame_test.c'
if args.compact:
 s=test_source.read_text()
 s=s.replace('static uint8_t call_bytes[512],expected_bytes[512];\nstatic uint16_t call_bytes_n,expected_bytes_n;\n','')
 s=s.replace('if(call_bytes_n<512)call_bytes[call_bytes_n]=v;call_bytes_n++;','').replace(';call_bytes_n=0;',';')
 s=s.replace(' memcpy(expected_bytes,call_bytes,512);expected_bytes_n=call_bytes_n;\n','')
 start=s.index(' if(frame_return!=expected_return');end=s.index(' state(expected,0);',start)
 s=s[:start]+''' if(frame_return!=expected_return || trace!=expected_trace || calls!=expected_calls || jnb_audio_write!=saved_audio){
  core_clocks[10]=trace;core_clocks[11]=expected_trace;core_clocks[12]=calls;core_clocks[13]=expected_calls;
  core_clocks[14]=jnb_audio_write;core_clocks[15]=saved_audio;core_clocks[16]=((uint16_t)frame_return<<8)|expected_return;fail(2);
 }
'''+s[end:]
 test_source=out/'compact_test.c';test_source.write_text(s)
run(['avr-gcc',*flags,'-DM18_ASM_FRAME=1','-Wl,--gc-sections',test_source,root/'tests/avr_frame_abi.S',root/'tests/avr_core_abi.S',reference,root/'videoModeRcProAm/m18_frame.S','-x','assembler-with-cpp',root/'videoModeRcProAm/m18_collect.s',root/'videoModeRcProAm/m18_allocate.s','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
text_bytes,data_bytes,bss_bytes=map(int,run(['avr-size',elf]).splitlines()[-1].split()[:3])
assert data_bytes+bss_bytes<=3500,(data_bytes,bss_bytes)
syms={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-frame-core-') as temp:
 local=Path(temp)
 for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
 for n in names:shutil.copyfile(src/n,local/n)
 run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-frame-sd-') as sd:
 report=json.loads(run([runner,blob,*[hex(syms[n]) for n in ('core_result','core_cases','core_clocks')]],cwd=sd,env={**os.environ,'JNB_AVR_STEPS':'30000000'}))
assert report['result']==165 and report['cases']==33024,report
assert report['clocks'][0]<report['clocks'][1],report
report.update(compact_trace=args.compact,static_sram_bytes=data_bytes+bss_bytes,timer_bits=32,timer_overflow_irq_during_conformance=True,display_lists=512,full_differential_frames=32768,timed_frames=256,assembly_mean_cycles_with_callbacks=report['clocks'][0]/256,reference_mean_cycles_with_callbacks=report['clocks'][1]/256)
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
