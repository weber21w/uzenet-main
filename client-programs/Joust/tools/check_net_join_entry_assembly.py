"""Join-entry ordering, aliasing and timestamp parity against build-119 C."""
from pathlib import Path
import argparse, json, re, subprocess

ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument('--build-dir', type=Path, required=True)
p.add_argument('--runner', type=Path, required=True)
a = p.parse_args()
b = a.build_dir.resolve()
s = (ROOT/'docs/reference/network_join_entry.c.txt').read_text()
header = '''#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_net.h"
#include "joust_frontend.h"
extern struct {struct {u8 prefix[30];u16 started;u8 tail[10];} serial;u8 request[8];u16 cursor;u8 tail[5];} net;
extern u8 joust_network_phase;
extern void JoustNet_Fail(void);
'''
ref = b/'join_entry_reference.c'
ref.write_text(header+s.replace('JoustNet_JoinEntry', 'RefJoinEntry'))
timings = []
for sweep in (0, 1):
    elf = b/f'join_entry_check{sweep}.elf'
    hx = elf.with_suffix('.hex')
    dump = elf.with_suffix('.sram')
    subprocess.run(['avr-gcc', '-mmcu=atmega644', '-Os', '-DWITH_UZENET=1', '-DJOUST_NATIVE_VIDEO=1', '-DJOUST_PACKED_BIRD_FLAGS=1',
                    f'-DJOIN_ENTRY_SWEEP_ONLY={sweep}', '-ffunction-sections', '-fdata-sections',
                    '-I'+str(ROOT), '-I'+str(ROOT/'include'), '-I'+str(b/'kernel'),
                    str(ROOT/'tests/native_net_join_entry_avr.c'), str(ref), str(ROOT/'tools/native_net_join_entry_avr.S'), '-Wl,--gc-sections', '-o', str(elf)], check=True)
    subprocess.run(['avr-objcopy', '-O', 'ihex', str(elf), str(hx)], check=True)
    sym = {v[2]:int(v[0], 16) for line in subprocess.check_output(['avr-nm', '-n', str(elf)], text=True).splitlines() if len(v:=line.split())==3}
    run = subprocess.run([str(a.runner.resolve()), str(hx), str(sym['join_entry_result']), 'critical', str(dump), str(sym['join_entry_marker'])], capture_output=True, text=True)
    print(run.stdout, end='', flush=True)
    assert run.returncode==0, (run.stderr, int.from_bytes(dump.read_bytes()[sym['join_entry_case']&4095:(sym['join_entry_case']&4095)+4], 'little') if dump.exists() else None)
    timing = json.loads(re.search(r'AVR critical cycles (\{.*\})', run.stdout)[1])
    assert timing['cases']==(131840 if sweep else 8192) and timing['asm_max']<=timing['c_max']
    timings.append(timing)
timing = dict(cases=sum(t['cases'] for t in timings), asm=sum(t['asm'] for t in timings), c=sum(t['c'] for t in timings),
              asm_max=max(t['asm_max'] for t in timings), c_max=max(t['c_max'] for t in timings))
report = dict(cases=timing['cases'], timestamp_words=65536, both_upload_and_download=True, all_length_and_type_bytes=True,
              complete_network_state=True, full_game_ram_primary=True, sweep_game_canary=True, guarded_state=True,
              metadata_before_frontend=True, fresh_type_after_metadata=True, alias_and_separate_reply_storage=True,
              callback_order_and_arguments=True, callback_mutations=True, rejection_cleanup_before_break=True,
              lobby_only_after_success=True, null_reply_short_circuit=True, caller_clobbers=True,
              three_dispatch_results=True, zero_register=True, timing=timing, batches=timings)
(b/'join_entry120-assembly.json').write_text(json.dumps(report, indent=2)+'\n')
print(report)
