"""Compare native foreground NMI and voice lifetimes with the real C source."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'src/platform_stub.c').read_text().replace('ServiceSFXVoice','RefVoice')
s=s.replace('static __attribute__((noinline,noclone)) void RefVoice','__attribute__((noinline,noclone,used,externally_visible)) void RefVoice')
s=s.replace('void NmiProcessNormalGame(void)','__attribute__((noinline,noclone,used,externally_visible)) void NmiProcessNormalGame(void)')
ref=b/'nmi_sfx_reference.c';ref.write_text('#define JOUST_C_NMI_REFERENCE 1\n#define JOUST_C_SFX_VOICE_REFERENCE 1\n#define NmiProcessNormalGame RefNmi\n'+s)
common=['-mmcu=atmega644','-Os','-flto','-flto-partition=one','-mcall-prologues','-fshort-enums','-fno-inline-small-functions','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_COMPACT_RAM=1','-DJOUST_NATIVE_VIDEO=1','-DJOUST_SAMPLE_AUDIO=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(ROOT/'uzebox'),'-I'+str(ROOT/'default/native/kernel')]
profiles=[]
for kind in range(8):
 elf=b/f'nmi_sfx{kind}.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc',*common,f'-DSERVICE_TEST_KIND={kind}',str(ROOT/'tests/native_nmi_sfx_avr.c'),str(ref),str(ROOT/'tools/native_nmi_sfx_avr.S'),str(ROOT/'tools/native_packed_code_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner),str(hexfile),str(sym['service_result']),'critical',str(dump),str(sym['service_marker'])],capture_output=True,text=True);print(kind,run.stdout,end='',flush=True)
 assert run.returncode==0,(kind,run.returncode,run.stderr,dump.read_bytes()[sym['service_error']&4095] if dump.exists() else 'no SRAM dump')
 timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==65536,timing
 profiles.append(dict(kind=kind,timing=timing))
report=dict(cases=524288,profiles=profiles,all_raw_fire_bytes=True,all_last_current_bytes=True,all_timer_words=True,all_voice_state_bytes=True,all_voice_timer_bytes=True,all_voice_cursor_bytes=True,both_channels=True,demo_gate=True,timer_carry=True,input_unchanged=True,neighbor_memory_preserved=True,zero_register=True,reference_real_platform_source=True,sample_enabled_profile=True)
(b/'nmi-sfx101-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
