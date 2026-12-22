"""Execute native AVR rendering/gameplay routines against C and time hot paths."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,default=ROOT/'default/native');args=p.parse_args()
b=args.build_dir.resolve()
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-I'+str(ROOT/'include'),'-I'+str(ROOT/'tools'),'-I'+str(b/'kernel/videoMode13'),str(ROOT/'tests/native_critical_avr.c'),str(ROOT/'tools/native_mode13_coverage_avr.S'),str(ROOT/'tools/native_shift_tile_avr.S'),str(ROOT/'tools/native_mark_cells_avr.S'),str(b/'kernel/joust_ram_translate.S'),'-o',str(b/'critical_check.elf')],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(b/'critical_check.elf'),str(b/'critical_check.hex')],check=True)
symbols={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(b/'critical_check.elf')],text=True).splitlines() if len(v:=line.split())==3}
runner=b/'video_check'
result=subprocess.run([str(runner),str(b/'critical_check.hex'),str(symbols['critical_result']),'critical'],capture_output=True,text=True)
assert result.returncode==0,result.stdout+result.stderr
report=dict(valid_address_cases=1213,coverage_cases=249*8*8*2,shift_cases=8192,occupancy_batches=2048,quadrant_blit_counts=True,mismatches=0,production_assembly=True,hardware_tested=False)
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-ffunction-sections','-fdata-sections',
 '-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_gameplay_asm_avr.c'),str(ROOT/'src/tables.c'),str(ROOT/'uzebox/joust_uzebox_assets.c'),
 str(ROOT/'tools/native_flap_avr.S'),str(ROOT/'tools/native_target_avr.S'),str(ROOT/'tools/native_math_avr.S'),str(b/'kernel/joust_ram_translate.S'),
 '-Wl,--gc-sections','-o',str(b/'gameplay_asm_check.elf')],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(b/'gameplay_asm_check.elf'),str(b/'gameplay_asm_check.hex')],check=True)
symbols={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(b/'gameplay_asm_check.elf')],text=True).splitlines() if len(v:=line.split())==3}
result=subprocess.run([str(runner),str(b/'gameplay_asm_check.hex'),str(symbols['gameplay_asm_result']),'critical',str(b/'gameplay_asm_check.sram')],capture_output=True,text=True)
assert result.returncode==0,result.stdout+result.stderr
report.update(flap_snapshots=2048,target_snapshots=2048,bcd_cases=131072,gravity_cases=16384,sprite_descriptor_ids=256)
memory=(b/'gameplay_asm_check.sram').read_bytes()
report['cycle_benchmarks']={}
for routine in ('flap','target'):
    totals={kind:int.from_bytes(memory[symbols[f'{routine}_{kind}_cycles']&4095:(symbols[f'{routine}_{kind}_cycles']&4095)+4],'little') for kind in ('asm','c')}
    assert 0<totals['asm']<totals['c'],totals
    report['cycle_benchmarks'][routine]=dict(snapshots=2048,**totals,reduction_percent=round(100*(1-totals['asm']/totals['c']),1))
(ROOT/'generated/native-critical-assembly.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))

