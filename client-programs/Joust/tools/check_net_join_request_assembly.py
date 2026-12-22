"""Join transfer scheduler parity against the independent build-116 C notes."""
from pathlib import Path
import argparse, json, re, subprocess

ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument('--build-dir', type=Path, required=True)
p.add_argument('--runner', type=Path, required=True)
a = p.parse_args()
b = a.build_dir.resolve()
s = (ROOT/'docs/reference/network_join_request.c.txt').read_text()
header = '''#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_net.h"
#define UM_JOIN 26
#define send_request JoustNet_SendRequest
extern struct {struct __attribute__((packed)) {u8 prefix[30];u16 started;u8 rest[10];} serial;u8 request[8];u16 cursor;u8 tail[5];} net;
extern u8 joust_network_phase;
extern u16 joust_network_frame;
extern u8 *JoustNet_Workspace(void);
extern bool JoustNet_Request(u8,u8,u8),JoustNet_SendRequest(u8,u8,u8,u8*);
static __attribute__((noinline)) bool idle(void){return !(net.serial.rest[7]|net.serial.rest[8]);}
'''
ref = b/'join_request_reference.c'
ref.write_text(header+s.replace('JoustNet_JoinRequest', 'RefJoinRequest'))
elf = b/'join_request_check.elf'
hx = elf.with_suffix('.hex')
dump = elf.with_suffix('.sram')
subprocess.run(['avr-gcc', '-mmcu=atmega644', '-Os', '-DWITH_UZENET=1', '-DJOUST_NATIVE_VIDEO=1', '-DJOUST_PACKED_BIRD_FLAGS=1', '-ffunction-sections', '-fdata-sections',
                '-I'+str(ROOT), '-I'+str(ROOT/'include'), '-I'+str(b/'kernel'),
                str(ROOT/'tests/native_net_join_request_avr.c'), str(ref), str(ROOT/'tools/native_net_join_request_avr.S'), '-Wl,--gc-sections', '-o', str(elf)], check=True)
subprocess.run(['avr-objcopy', '-O', 'ihex', str(elf), str(hx)], check=True)
sym = {v[2]:int(v[0], 16) for line in subprocess.check_output(['avr-nm', '-n', str(elf)], text=True).splitlines() if len(v:=line.split())==3}
run = subprocess.run([str(a.runner.resolve()), str(hx), str(sym['join_request_result']), 'critical', str(dump), str(sym['join_request_marker'])], capture_output=True, text=True)
print(run.stdout, end='', flush=True)
assert run.returncode==0, (run.stderr, int.from_bytes(dump.read_bytes()[sym['join_request_case']&4095:(sym['join_request_case']&4095)+2], 'little') if dump.exists() else None)
timing = json.loads(re.search(r'AVR critical cycles (\{.*\})', run.stdout)[1])
assert timing['cases']==18944 and timing['asm_max']<=timing['c_max']
report = dict(cases=timing['cases'], all_chunk_cursors=True, commit=True, complete_network_state=True, full_game_ram=True, guarded_state=True,
              callback_order_and_arguments=True, fresh_cursor_and_phase=True, carry_and_frame_tail=True, both_carry_values=True, timeout_preserved_on_rejection=True,
              borrowed_storage=True, caller_clobbers=True, zero_register=True, timing=timing)
(b/'join_request117-assembly.json').write_text(json.dumps(report, indent=2)+'\n')
print(report)
