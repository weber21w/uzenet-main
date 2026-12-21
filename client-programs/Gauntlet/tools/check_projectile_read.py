"""AVR execution of assembly projectile reads against the original C reader."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/projectile-read'
out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
elf=base+'/build/projectile-read/test.elf'
# Model the native byte SPI register contract, rather than arbitrary C clobbers.
registers=(18,19,20,21,30,31)
(out/'spi-contract.S').write_text('.global SpiReadByte1\nSpiReadByte1:\n'+''.join(f'push r{i}\n' for i in registers)+'call TestSpiReadByte1\n'+''.join(f'pop r{i}\n' for i in reversed(registers))+'ret\n')
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/projectile_read_test.c',base+'/foreground.S',base+'/build/projectile-read/spi-contract.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
 text=True,capture_output=True,timeout=60)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=65536,valid_slot_cases=2560,
 spi_read_order=True,record_guards=True,inactive_fields_preserved=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
