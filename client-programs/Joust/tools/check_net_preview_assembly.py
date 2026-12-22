"""Every packed preview queue word, guarded outputs and complete network state."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir
s=(ROOT/'joust_net.c').read_text();start=s.index('u8 JoustNet_Preview(');end=s.index('{',start)+1;depth=1
while depth:depth+=(s[end]=='{')-(s[end]=='}');end+=1
ref=b/'net_preview_reference.c';ref.write_text('#include "joust_prediction.h"\nextern struct PreviewNet {u8 prefix[52],status,pad[2];u16 preview;} __attribute__((packed)) net;\nextern bool JoustNet_Playing(void);\n'+s[start:end].replace('JoustNet_Preview','RefNetPreview')+'\n')
elf=b/'net_preview_check.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DWITH_UZENET=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),str(ROOT/'tests/native_net_preview_avr.c'),str(ref),str(ROOT/'tools/native_net_preview_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hx),str(sym['net_preview_result']),'critical',str(dump),str(sym['net_preview_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.stderr,int.from_bytes(dump.read_bytes()[sym['net_preview_case']&4095:(sym['net_preview_case']&4095)+2],'little') if dump.exists() else None)
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==65536
report=dict(cases=65536,all_queue_words=True,complete_network_state=True,guarded_outputs=True,zero_register=True,timing=timing)
(b/'net_preview110-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
