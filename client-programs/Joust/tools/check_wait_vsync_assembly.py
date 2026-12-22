"""Signed frame counts, polling order and caller-clobber parity for WaitVsync."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve();b.mkdir(parents=True,exist_ok=True)
ref=b/'wait_reference.c';ref.write_text('#include <stdint.h>\nextern uint8_t GetVsyncFlag(void);\nextern void ClearVsyncFlag(void);\n'+(ROOT/'docs/reference/kernel_wait_vsync.c.txt').read_text().split('*/\n',1)[1].replace('WaitVsync','RefWait'))
rows=[]
plans=[(0,0,8192),*((1,j*8192,8192) for j in range(4)),*((2,j*8192,8192) for j in range(8)),*((3,j*16,16) for j in range(9)),(4,0,1)]
for mode,first,count in plans:
 elf=b/f'wait{mode}_{first}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections',f'-DWAIT_BATCH={mode}',f'-DWAIT_FIRST={first}UL',f'-DWAIT_COUNT={count}UL','-I'+str(ROOT/'default/native/kernel'),str(ROOT/'tests/native_wait_vsync_avr.c'),str(ref),str(ROOT/'tools/native_wait_vsync_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
 r=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['wait_result']),'critical',str(dump),str(sym['wait_marker'])],capture_output=True,text=True);print(r.stdout,end='',flush=True)
 data=dump.read_bytes() if dump.exists() else b'';at=lambda k:sym[k]&4095
 assert r.returncode==0,(mode,first,r.stderr,data[at('wait_error')] if data else None,int.from_bytes(data[at('wait_case'):at('wait_case')+4],'little') if data else None)
 assert data[at('wait_result')]==165 and data[at('wait_error')]==data[at('wait_zero')]==0
 assert int.from_bytes(data[at('wait_case'):at('wait_case')+4],'little')==first+count
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',r.stdout)[1]);assert t['cases']==count;rows.append(dict(batch=mode,first=first,**t))
assert all(t['asm_max']<=t['c_max'] for t in rows)
report=dict(game_ram_bytes=1037,native_packed_profile=True,cases=sum(t['cases'] for t in rows),all_nonpositive_int16=True,all_byte_counts_and_ready_flags=True,positive_word_boundaries=[256,257,511,512,513,1023,1024,32766,32767],zero_to_three_busy_polls=True,initial_ready_flag_consumed=True,exact_callback_counts=True,callback_order_digest=True,callback_game_mutations=True,caller_clobbers=True,full_guarded_game_ram=True,zero_register=True,batches=rows)
(b/'wait-vsync138-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
