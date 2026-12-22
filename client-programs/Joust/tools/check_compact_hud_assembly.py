"""Compare compact native HUD/messages/inks with independent behavioral C."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);p.add_argument('--modes',type=int,nargs='+',default=list(range(6)));p.add_argument('--report',default='compact-hud133-assembly.json');a=p.parse_args();b=a.build_dir.resolve();b.mkdir(parents=True,exist_ok=True)
common=['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),'-I'+str(ROOT/'default/native/kernel')]
ref=b/'reference.o';subprocess.run([*common,'-c',str(ROOT/'tests/native_compact_hud_reference.c'),'-o',str(ref)],check=True)
rows=[]
for mode,part in [(mode,part) for mode in a.modes for part in (range(8) if mode in (1,2,3,4,6) else [0])]:
 count=141312 if mode==0 else 768 if mode==5 else 8192
 start=part*8192
 elf=b/f'compact_hud{mode}_{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run([*common,'-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1',f'-DHUD_BATCH={mode}',f'-DHUD_FIRST={start}UL',f'-DHUD_COUNT={count}UL',str(ROOT/'tests/native_compact_hud_avr.c'),str(ROOT/'tools/native_compact_hud_avr.S'),str(ROOT/'tools/native_messages_avr.S'),str(ref),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
 r=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['hud_result']),'critical',str(dump),str(sym['hud_marker'])],capture_output=True,text=True);print(r.stdout,end='',flush=True)
 assert r.returncode==0,(mode,r.stderr,dump.read_bytes()[sym['hud_error']&4095] if dump.exists() else None,int.from_bytes(dump.read_bytes()[sym['hud_case']&4095:(sym['hud_case']&4095)+4],'little') if dump.exists() else None)
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',r.stdout)[1]);assert t['cases']==count
 rows.append(dict(batch=mode,part=part,**t))
report=dict(cases=sum(q['cases'] for q in rows),hud_writes=sum(q['cases'] for q in rows if q['batch']==0),message_timer_pending_pairs=sum(q['cases'] for q in rows if 1<=q['batch']<=4),wave_level_timer_cases=sum(q['cases'] for q in rows if q['batch']==6),player_palette_inputs=sum(q['cases'] for q in rows if q['batch']==5),retained_c_message_oracle=True,all_24_hud_positions=0 in a.modes,all_neighbor_bytes=0 in a.modes,all_message_pending_timer_bytes=all(i in a.modes for i in range(1,5)),all_bcd_level_bytes=6 in a.modes,guards=True,zero_register=True,unused_ram_canaries=True,batches=rows)
(b/a.report).write_text(json.dumps(report,indent=2)+'\n');print(report)
