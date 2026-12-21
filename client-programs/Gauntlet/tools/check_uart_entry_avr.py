"""Real AVR UART gate/flow plus the production module's GPIO entry detector."""
from pathlib import Path
import json,os,re,subprocess

root=Path(__file__).resolve().parents[1]
out=root/'build/startup-reliability/entry-avr'
out.mkdir(parents=True,exist_ok=True)
firmware=Path('/home/datastream/dev/uzenet-master/custom-firmware')
source=(root/'normal-asm/uart.S').read_text()
old=(root/'tests/reference/uart_flow_before.S').read_text()
source+='\n'+old+'\n.global tail\n'
source+='''.section .text.TestFlowFlags,"ax",@progbits
.global TestFlowFlags
TestFlowFlags:
    out __SREG__,r22
    call GnUartFlow
    in r24,__SREG__
    ret
'''
(out/'uart.S').write_text(source)
module=(firmware/'src/un_session.c').read_text()
start=module.index('uint8_t un_trigger_sample(')
end=module.index('\nvoid un_session_rx_reset',start)
(out/'trigger.c').write_text('#include "un_session.h"\n'+module[start:end]+'\n')
elf=out/'test.elf'
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g',
    '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
    '-I'+str(firmware/'include'),'-I'+str(firmware/'client'),
    str(root/'tests/uart_entry_test.c'),str(out/'uart.S'),str(out/'trigger.c'),
    str(firmware/'client/un_minimal_avr.S'),'-o',str(elf)],check=True)
result=subprocess.run([os.environ.get('AVR_GDB','avr-gdb'),'-q','-batch',str(elf),
    '-ex','target sim','-ex','load','-ex','break test_done','-ex','run',
    '-ex','printf "RESULT %u %u %lu %u\\n", passed, failure, cases, old_missed'],
    text=True,capture_output=True,timeout=120)
(out/'result.log').write_text(result.stdout+result.stderr)
result.check_returncode()
match=re.search(r'RESULT 1 0 65606 (\d+)\b',result.stdout)
assert match and int(match[1])>0,result.stdout+result.stderr
report=dict(passed=True,flag_phase_capacity_cases=65536,beacon_timings=35,
            old_missed_entries=int(match[1]),new_missed_entries=0,
            processor_flags_preserved=True,actual_module_detector=True)
(out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
print(report)
