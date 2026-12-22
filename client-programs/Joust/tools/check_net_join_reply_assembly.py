"""Join reply parity against the independent build-117 C behavior notes."""
from pathlib import Path
import argparse, json, re, subprocess

ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument('--build-dir', type=Path, required=True)
p.add_argument('--runner', type=Path, required=True)
a = p.parse_args()
b = a.build_dir.resolve()
s = (ROOT/'docs/reference/network_join_reply.c.txt').read_text()
header = '''#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_net.h"
#include "joust_frontend.h"
#include "joust_prediction.h"
#define UM_OK 128
extern struct {u8 prefix[50];u16 cursor;u8 status,reason,score_flags;u16 preview;} net;
extern u8 joust_network_phase;
extern u16 joust_network_frame;
extern void JoustNet_Fail(void);
'''
ref = b/'join_reply_reference.c'
ref.write_text(header+s.replace('JoustNet_JoinReply', 'RefJoinReply'))
elf = b/'join_reply_check.elf'
hx = elf.with_suffix('.hex')
dump = elf.with_suffix('.sram')
subprocess.run(['avr-gcc', '-mmcu=atmega644', '-Os', '-DWITH_UZENET=1', '-DJOUST_NATIVE_VIDEO=1', '-DJOUST_PACKED_BIRD_FLAGS=1', '-ffunction-sections', '-fdata-sections',
                '-I'+str(ROOT), '-I'+str(ROOT/'include'), '-I'+str(b/'kernel'),
                str(ROOT/'tests/native_net_join_reply_avr.c'), str(ref), str(ROOT/'tools/native_net_join_reply_avr.S'), '-Wl,--gc-sections', '-o', str(elf)], check=True)
subprocess.run(['avr-objcopy', '-O', 'ihex', str(elf), str(hx)], check=True)
sym = {v[2]:int(v[0], 16) for line in subprocess.check_output(['avr-nm', '-n', str(elf)], text=True).splitlines() if len(v:=line.split())==3}
run = subprocess.run([str(a.runner.resolve()), str(hx), str(sym['join_reply_result']), 'critical', str(dump), str(sym['join_reply_marker'])], capture_output=True, text=True)
print(run.stdout, end='', flush=True)
assert run.returncode==0, (run.stderr, int.from_bytes(dump.read_bytes()[sym['join_reply_case']&4095:(sym['join_reply_case']&4095)+2], 'little') if dump.exists() else None)
timing = json.loads(re.search(r'AVR critical cycles (\{.*\})', run.stdout)[1])
assert timing['cases']==12560 and timing['asm_max']<=timing['c_max']
report = dict(cases=timing['cases'], all_chunk_cursors=True, commit_both_modes=True, complete_network_state=True, full_game_ram=True,
              guarded_state=True, callback_order_and_arguments=True, fresh_cursor_and_reply_after_carry=True, all_carry_bytes=True,
              frame_tail=True, all_status_and_length_bytes=True, alias_and_separate_reply_storage=True, caller_clobbers=True,
              return_value=True, zero_register=True, timing=timing)
(b/'join_reply118-assembly.json').write_text(json.dumps(report, indent=2)+'\n')
print(report)
