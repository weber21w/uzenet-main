"""Actual AVR full-state comparison and timing for the hand-edited audio unit."""
from pathlib import Path
import hashlib,json,os,re,shutil,subprocess,tempfile
root=Path(__file__).resolve().parents[1];out=root/'tests/build/assembly55-audio-unit';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE'])
def run(args,**kw):
 try:return subprocess.check_output([str(x) for x in args],text=True,**kw)
 except subprocess.CalledProcessError as e:print(e.output,flush=True);raise
manifest=json.loads((root/'assembly/BASELINE.json').read_text())
original=root/'tests/build/assembly55-reference54/audio.s'
assert hashlib.sha256(original.read_bytes()).hexdigest()==manifest['units']['audio']['imported_assembly_sha256']
for name,path in [('reference',original),('production',root/'assembly/audio.s')]:
 text=path.read_text();parts=[]
 for function in ['select_stream','JnbAudioFillBorrow']:
  start=text.index(function+':\n');end=text.index('\n\t.size\t'+function+',',start)
  parts.append(text[start:end]+'\n')
 text='.text\n__SP_H__=0x3e\n__SP_L__=0x3d\n__zero_reg__=1\n.global JnbAudioFillBorrow\n'+''.join(parts)
 if name=='reference':text=text.replace('JnbAudioFillBorrow','ReferenceAudioFillBorrow')
 (out/(name+'.s')).write_text(text)
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-fno-common','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_audio_fill_test.c',root/'tests/avr_core_abi.S',out/'production.s',out/'reference.s','-o',elf])
size=run(['avr-size',elf]).splitlines()[-1].split();sram=int(size[1])+int(size[2]);assert sram<3000
run(['avr-objcopy','-O','binary',elf,blob])
symbols={a[2]:int(a[0],16) for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-audio-core-') as tmp:
 local=Path(tmp);stub=local/'stub/SDL2';stub.mkdir(parents=True);(stub/'SDL.h').write_text('/* CPU only */\n')
 for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
 for n in names:shutil.copyfile(src/n,local/n)
 run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-audio-sd-') as sd:
 result=json.loads(run([runner,blob,*[hex(symbols[n]) for n in ['core_result','core_cases','core_clocks']]],cwd=sd,env={**os.environ,'JNB_AVR_STEPS':'30000000'}))
assert result['result']==165 and result['cases']==4096,result
assert result['clocks'][2]>0 and result['clocks'][0]<result['clocks'][1],result
result.update(static_sram_bytes=sram,assembly_mean_cycles_with_callbacks=result['clocks'][0]/4096,reference_mean_cycles_with_callbacks=result['clocks'][1]/4096,reference_assembly_sha256=hashlib.sha256(original.read_bytes()).hexdigest(),timer_bits=32)
(out/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result))
