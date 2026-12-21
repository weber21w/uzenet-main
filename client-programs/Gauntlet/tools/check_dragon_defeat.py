"""AVR dragon death timeline, cleanup ownership, and no-retrigger checks."""
from pathlib import Path
import subprocess,json
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/dragon-finish';OUT.mkdir(exist_ok=True)
def unix(p):return '/mnt/'+p.drive[0].lower()+str(p)[2:].replace('\\','/')
# Model the real SPI byte reader's preserved scratch-register contract.
(OUT/'spi-test.S').write_text('.global SpiReadByte1\nSpiReadByte1:\n'+''.join(f'push r{i}\n' for i in range(18,22))+'call TestRead\n'+''.join(f'pop r{i}\n' for i in reversed(range(18,22)))+'ret\n')
elf=OUT/'death-test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-I'+unix(ROOT),unix(ROOT/'tests/dragon_defeat_test.c'),unix(ROOT/'dragon-defeat.S'),unix(OUT/'spi-test.S'),'-o',unix(elf)],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',unix(elf),'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n", passed, failure, checks'],capture_output=True,text=True,timeout=120)
(OUT/'death-test.log').write_text(p.stdout+p.stderr);p.check_returncode();assert 'RESULT 1 0 ' in p.stdout,p.stdout+p.stderr
report=dict(passed=True,scope=__doc__,result=p.stdout.split('RESULT ')[1].strip())
(OUT/'death-test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
