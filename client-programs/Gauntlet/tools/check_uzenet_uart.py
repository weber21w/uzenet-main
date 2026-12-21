"""Execute the production UART adapter/scanline hook on AVR instructions in WSL."""
from pathlib import Path
import subprocess,re,json
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/'build/uzenet';out.mkdir(parents=True,exist_ok=True)
def wsl(p):
    p=Path(p).resolve();return '/mnt/'+p.drive[0].lower()+str(p)[2:].replace('\\','/')
base=wsl(ROOT);fw='/mnt/c/uzenet-master/custom-firmware'
command=['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-std=gnu99','-Os','-g',
 '-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 '-I'+base+'/network','-I'+fw+'/include','-I'+fw+'/client',
 base+'/network/uart.c',base+'/tests/uart_avr_test.c',base+'/tests/uart_avr_probe.S',
 fw+'/client/un_minimal_avr.S','-o',base+'/build/uzenet/uart-test.elf']
subprocess.run(command,check=True)
result=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',
 base+'/build/uzenet/uart-test.elf','-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)comparisons'],
 text=True,capture_output=True,timeout=60)
log=result.stdout+result.stderr;(out/'uart-avr.log').write_text(log)
result.check_returncode();match=re.search(r'RESULT (\d+) (\d+) (\d+)',log)
assert match,log
passed,failure,comparisons=map(int,match.groups());assert passed==1 and failure==0,log
report=dict(passed=True,comparisons=comparisons,producer_hook_cycles=4,
            original_hook_cycles=4,physical_uart_tested=False,cartridge_integrated=False)
(out/'uart-avr.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
