"""Confirmed-step parity and exhaustive preview retirement against build-118 C."""
from pathlib import Path
import argparse, json, re, subprocess

ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument('--build-dir', type=Path, required=True)
p.add_argument('--runner', type=Path, required=True)
a = p.parse_args()
b = a.build_dir.resolve()
s = (ROOT/'docs/reference/network_complete.c.txt').read_text()
header = '''#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_net.h"
#include "joust_frontend.h"
#include "joust_prediction.h"
#include "joust_chat.h"
extern struct {u8 prefix[50];u16 cursor;u8 status,reason,score_flags;u16 preview;} net;
extern u8 joust_network_phase;
extern u16 joust_network_frame;
#define SC_UNAVAILABLE 16u
/* The production Seat query is pure and inlined into the old LTO body. */
#define JoustNet_Seat() (net.score_flags&1u)
#define complete_step JoustNet_CompleteStep
extern void JoustNet_CompleteStep(void);
'''
ref = b/'complete_reference.c'
ref.write_text(header+s.replace('JoustNet_Complete(', 'RefComplete(').replace('joust_network_step_done', 'ref_network_step_done'))
timings = []
for sweep in (0, 1):
    elf = b/f'complete_check{sweep}.elf'
    hx = elf.with_suffix('.hex')
    dump = elf.with_suffix('.sram')
    subprocess.run(['avr-gcc', '-mmcu=atmega644', '-Os', '-DWITH_UZENET=1', '-DJOUST_NATIVE_VIDEO=1', '-DJOUST_PACKED_BIRD_FLAGS=1',
                    f'-DCOMPLETE_SWEEP_ONLY={sweep}', '-ffunction-sections', '-fdata-sections',
                    '-I'+str(ROOT), '-I'+str(ROOT/'include'), '-I'+str(b/'kernel'),
                    str(ROOT/'tests/native_net_complete_avr.c'), str(ref), str(ROOT/'tools/native_net_complete_avr.S'), '-Wl,--gc-sections', '-o', str(elf)], check=True)
    subprocess.run(['avr-objcopy', '-O', 'ihex', str(elf), str(hx)], check=True)
    sym = {v[2]:int(v[0], 16) for line in subprocess.check_output(['avr-nm', '-n', str(elf)], text=True).splitlines() if len(v:=line.split())==3}
    run = subprocess.run([str(a.runner.resolve()), str(hx), str(sym['complete_result']), 'critical', str(dump), str(sym['complete_marker'])], capture_output=True, text=True)
    print(run.stdout, end='', flush=True)
    assert run.returncode==0, (run.stderr, int.from_bytes(dump.read_bytes()[sym['complete_case']&4095:(sym['complete_case']&4095)+4], 'little') if dump.exists() else None)
    timing = json.loads(re.search(r'AVR critical cycles (\{.*\})', run.stdout)[1])
    assert timing['cases']==(135168 if sweep else 8192) and timing['asm_max']<=timing['c_max']
    timings.append(timing)
timing = dict(cases=sum(t['cases'] for t in timings), asm=sum(t['asm'] for t in timings), c=sum(t['c'] for t in timings),
              asm_max=max(t['asm_max'] for t in timings), c_max=max(t['c_max'] for t in timings))
report = dict(cases=timing['cases'], queue_words=65536, queue_matching_and_mismatching=True, packed_input_cases=4096,
              complete_network_state=True, full_game_ram_primary=True, sweep_game_canary=True, guarded_state=True,
              callback_order_and_arguments=True, fresh_state_after_name=True, both_seats=True, frame_wrap=True,
              menu_name_blanking=True, score_queue_and_submitted_flags=True, caller_clobbers=True,
              step_done_marker=True, zero_register=True, timing=timing, batches=timings)
(b/'complete119-assembly.json').write_text(json.dumps(report, indent=2)+'\n')
print(report)
