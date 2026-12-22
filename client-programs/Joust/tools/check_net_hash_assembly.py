"""Hash batching parity, including EOF carry and request timeout preservation."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir
s=(ROOT/'joust_net.c').read_text();start=s.index('void JoustNet_HashBatch(void){');end=s.index('{',start)+1;depth=1
while depth:depth+=(s[end]=='{')-(s[end]=='}');end+=1
header='''#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_net.h"
#define UM_CHECK 18
extern struct HashNet {struct __attribute__((packed)) {u8 prefix[30];u16 started;u8 rest[13];} serial;u16 sum1,sum2;u8 gap;u16 cursor;u8 tail[5];} __attribute__((packed)) net;
extern bool JoustNet_Request(u8,u8,u8);
'''
ref=b/'hash_reference.c';ref.write_text(header+s[start:end].replace('JoustNet_HashBatch','RefHash')+'\n')
elf=b/'hash_check.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DWITH_UZENET=1','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_net_hash_avr.c'),str(ref),str(ROOT/'tools/native_net_hash_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hx),str(sym['hash_result']),'critical',str(dump),str(sym['hash_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.stderr,int.from_bytes(dump.read_bytes()[sym['hash_case']&4095:(sym['hash_case']&4095)+2],'little') if dump.exists() else None)
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==8192
report=dict(cases=8192,complete_network_state=True,full_game_ram_and_guards=True,ordered_callback_snapshots=True,carry_consumption=True,timeout_preserved=True,zero_register=True,timing=timing)
(b/'hash111-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
