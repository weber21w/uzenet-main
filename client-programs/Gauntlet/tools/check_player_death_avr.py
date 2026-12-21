"""Native death/sack side effects versus the retained C, on AVR."""
from pathlib import Path
import subprocess,json
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/dragon-finish';OUT.mkdir(exist_ok=True)
def unix(p):return '/mnt/'+p.drive[0].lower()+str(p)[2:].replace('\\','/')
source=(ROOT/'monsters.c').read_text();start=source.index('static void PlayerDeath(u8 who){');end=source.index('\n#else\nextern void PlayerDeath',start)
(OUT/'player_death_reference.inc').write_text(source[start:end].replace('PlayerDeath(u8 who)','PlayerDeathReference(u8 who)'))
(OUT/'clear-test.S').write_text((ROOT/'game-state.S').read_text().split('#if')[0])
elf=OUT/'player-death-test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-fno-toplevel-reorder','-fno-common','-mcall-prologues','-I'+unix(OUT),unix(ROOT/'tests/player_death_test.c'),unix(ROOT/'player-death.S'),unix(OUT/'clear-test.S'),'-o',unix(elf)],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',unix(elf),'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n", passed, failure, checks'],capture_output=True,text=True,timeout=120)
(OUT/'player-death-test.log').write_text(p.stdout+p.stderr);p.check_returncode();assert 'RESULT 1 0 ' in p.stdout,p.stdout+p.stderr
report=dict(passed=True,cases=576,result=p.stdout.split('RESULT ')[1].strip())
(OUT/'player-death-test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
