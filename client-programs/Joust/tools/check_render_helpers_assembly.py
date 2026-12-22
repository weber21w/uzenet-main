"""Compare actual AVR rendering helpers with the retained C operations."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
assets=b/'render-helper-assets';assets.mkdir(exist_ok=True)
header=(b/'kernel/joust_native_asset_banks.h').read_text()
header=re.sub(r'__attribute__\(\(section\(".joust_title_tail"\)[^\n]*?\)\)', 'PROGMEM',header)
(assets/'joust_native_asset_banks.h').write_text(header)
reports=[]
for mode,cases in [('patch',2646),('coverage',33152)]:
 elf=b/('render_'+mode+'_check.elf');hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 flags=['-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-DVIDEO_MODE=13','-DSCREEN_TILES_V=23','-DRAM_TILES_COUNT=49','-DMAX_SPRITES=38','-DEXTENDED_PALETTE=1',f'-DRENDER_PATCH={int(mode=="patch")}',f'-DRENDER_CASES={cases}']
 flags+=['-I'+str(p) for p in (ROOT/'include',assets,b/'kernel',ROOT/'kernel')]
 subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_render_helpers_avr.c'),*[str(ROOT/'tools'/n) for n in ('native_background_patch_avr.S','native_sprite_coverage_avr.S','native_partition_coverage_avr.S')],'-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 symbols={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(b/'video_check'),str(hexfile),str(symbols['render_result']),'critical',str(dump),str(symbols['render_marker']&4095)],capture_output=True,text=True)
 print(run.stdout,end='',flush=True)
 if run.returncode:
  mem=dump.read_bytes();raise AssertionError(dict(mode=mode,case=int.from_bytes(mem[symbols['render_case']&4095:(symbols['render_case']&4095)+2],'little'),error=mem[symbols['render_error']&4095],stderr=run.stderr))
 timing=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1]);assert timing['cases']==cases
 reports.append(dict(mode=mode,cases=cases,mismatches=0,cycles=timing,reduction_percent=round(100*(1-timing['asm']/timing['c']),1)))
report=dict(cases=sum(x['cases'] for x in reports),suites=reports,zero_register_checked=True,tile_pool_guards_checked=True,mismatches=0)
(b/'render-helpers63-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
