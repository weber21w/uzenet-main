"""Compare the old snapshot with current CUEX using an actual AVR SPI probe.

The probe observes WCOL; it does not enforce the game's 17-clock guard and
does not certify hardware behavior or modify the emulator checkout.
"""
from pathlib import Path
import hashlib,json,os,shutil,subprocess,tempfile
import cuex_source
root=Path(__file__).resolve().parents[1];out=root/'tests/build/cuex-source-audit';out.mkdir(parents=True,exist_ok=True)
current=cuex_source.CURRENT.resolve();cached=root/'tests/build/stream-browser-source'
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c']
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
source=r'''
#include <stdint.h>
#include <avr/io.h>
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
static void idle(void){asm volatile(".rept 64\n nop\n .endr");(void)SPSR;(void)SPDR;}
int main(void){
 PORTA|=_BV(PA4);DDRA|=_BV(PA4);PORTD|=_BV(PD6);DDRD|=_BV(PD6);
 DDRB|=_BV(PB4)|_BV(PB5)|_BV(PB7);SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);
 idle();
 asm volatile("out %0,%1\n.rept 14\n nop\n.endr\nout %0,%1"::"I"(_SFR_IO_ADDR(SPDR)),"r"((uint8_t)0x55));
 core_clocks[0]=SPSR&_BV(WCOL);idle();
 asm volatile("out %0,%1\n.rept 15\n nop\n.endr\nout %0,%1"::"I"(_SFR_IO_ADDR(SPDR)),"r"((uint8_t)0x55));
 core_clocks[1]=SPSR&_BV(WCOL);idle();
 asm volatile("out %0,%1\n.rept 16\n nop\n.endr\nout %0,%1"::"I"(_SFR_IO_ADDR(SPDR)),"r"((uint8_t)0x55));
 core_clocks[2]=SPSR&_BV(WCOL);idle();
 core_cases=3;core_result=165;for(;;);
}
'''
(out/'probe.c').write_text(source)
elf=out/'probe.elf';blob=out/'probe.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-fno-common',out/'probe.c','-o',elf]);run(['avr-objcopy','-O','binary',elf,blob])
symbols={a[2]:int(a[0],16) for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
report={'question':'Were previous tests using current CUEX?','previous_tests_used_current_checkout':False,'previous_source_path':str(cached),'current_source_path':str(current),'probe_scope':'Actual AVR OUT instructions separated by 15/16/17 CPU clocks, observing WCOL through the real I/O dispatcher. No manual minimum-spacing guard. Interrupts disabled. Emulator observation only, not a physical timing claim.','probe':{}}
for label,path in [('cached',cached),('current',current)]:
 record=cuex_source.fingerprint(path,names)
 with tempfile.TemporaryDirectory(prefix='jnb-cuex-source-') as temp:
  local=Path(temp);stub=local/'stub/SDL2';stub.mkdir(parents=True);(stub/'SDL.h').write_text('/* CPU only */\n')
  for p in path.glob('*.h'):shutil.copyfile(p,local/p.name)
  for name in names:shutil.copyfile(path/name,local/name)
  runner=local/'runner'
  run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/n for n in names],'-o',runner])
  sd=local/'empty-sd';sd.mkdir()
  d=json.loads(run([runner,blob,*[hex(symbols[n]) for n in ['core_result','core_cases','core_clocks']]],cwd=sd))
 cuex_source.unchanged(path,record)
 assert d['result']==165 and d['cases']==3
 report['probe'][label]={'gaps_clocks':[15,16,17],'wcol_masks':d['clocks'][:3],'cuex':record}
report['spi_helper_byte_identical']=sha(cached/'cu_avr_spi.h')==sha(current/'cu_avr_spi.h')
report['changed_compiled_c_sources']=[n for n in names if sha(cached/n)!=sha(current/n)]
report['native_build_scope']='Native -O2 core compiled directly from source, with optional timer/GPIO hardware flags left at defaults; not the installed GUI executable or the publicly served browser runtime.'
checks={}
for label,folder in [('spi','cuex-current-spi57'),('host','cuex-current-host57')]:
 d=json.loads((root/'tests/build'/folder/'results.json').read_text())
 assert d['passed'] and d['cuex']['uses_current_checkout']
 assert all(report['probe']['current']['cuex']['source_sha256'][n]==d['cuex']['source_sha256'][n] for n in names)
 checks[label]={'path':'tests/build/'+folder,'cases':d.get('cases'),'attempts':d.get('attempts'),'late':d.get('late'),'minimum_margin_cycles':d.get('minimum_margin_cycles')}
report['current_core_checks']=checks
report['interpretation']='The cached tree is not the current full core. The SPI register helper is identical; it includes the prior WCOL/RX-buffer/status fixes. Reported WCOL results below show whether updating the core changes this exact 16-clock boundary. The game remains on its restored 17-clock path.'
(root/'tests/cuex_source_audit.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='probe'},indent=2))
for label,data in report['probe'].items():print(label,'OUT gaps',data['gaps_clocks'],'WCOL',data['wcol_masks'])
