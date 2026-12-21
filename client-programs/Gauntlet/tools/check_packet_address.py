"""Verify actual AVR packet addressing against the previous expression."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1]
out=root/'build/packet-flash';out.mkdir(parents=True,exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
elf=base+'/build/packet-flash/address-test.elf'
source=(root/'link.c').read_text()
(out/'send-under-test.inc').write_text(source[source.index('static void Send(u8 '):source.index('static u16 Word(')])
layout=(root/'default/level.h').read_text()
defines='\n'.join(line for line in layout.splitlines() if line.startswith(('#define LEVEL_BASE_MAP ', '#define LEVEL_NES_RAM ')))+'\n'
(out/'snapshot-under-test.inc').write_text(defines+
 source[source.index('static u32 SnapshotAddress('):source.index('/* Read the ISR ring')]+
 source[source.index('static void __attribute__((noinline)) ClientSnapshot('):source.index('void LinkInit(')])
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 '-I'+base+'/build/packet-flash',
 base+'/tests/packet_address_test.c',base+'/foreground.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim',
 '-ex','load','-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u\\n", (unsigned char)passed, (unsigned short)failure'],
 text=True,capture_output=True,timeout=60)
(out/'address-test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,address_cases=256,guarded_workspace_bytes=1024,packet_cases=256,
 snapshot_addresses=65536,client_recovery_cases=512,uart_wait_stubbed=True,snapshot_io_stubbed=True)
(out/'address-test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
