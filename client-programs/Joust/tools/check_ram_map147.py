"""Check every live native address and rejection of all removed bytes and packed wave addresses."""
from pathlib import Path
import argparse,json,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
removed=json.loads((ROOT/'docs/reference/native143_removed_ram.json').read_text())
addresses=[r['address']+i for r in removed['ranges'] for i in range(r['length'])]+list(range(0x98,0x9d))+list(range(0x26c1,0x26c4))+list(range(0x1ff2,0x1ffc));addresses += [a+i for a in (0x1c30,0x1c82,0x1c86,0x1f5c) for i in range(4)];assert len(addresses)==66
rows=[]
for addr in [None,*addresses]:
 name='live' if addr is None else f'dead{addr:04x}';elf=out/(name+'.elf');hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_TRIM_TITLE_RAM=1',*([f'-DINVALID_ADDRESS={addr}'] if addr is not None else []),'-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),str(ROOT/'tests/native_ram_map147_avr.c'),str(ROOT/'default/native/kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
 run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['map_result']),'critical',str(dump)],capture_output=True,text=True);assert run.returncode==0,(name,run.stdout,run.stderr)
 data=dump.read_bytes();at=lambda name:sym[name]&4095
 assert data[at('map_result')]==165 and data[at('map_error')]==0
 assert data[at('storage'):at('storage')+974]==bytes([105])*974
 count=int.from_bytes(data[at('map_cases'):at('map_cases')+2],'little');assert count==(972 if addr is None else 0)
 rows.append(dict(name=name,address=addr,cases=count,result=165))
report=dict(live_addresses=972,removed_addresses=66,fixtures=rows,all_67_dumps_verified=True,full_ram_canary=True)
(out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print('All 972 live addresses and 66 removed-address traps pass')
