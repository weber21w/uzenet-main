"""AVR timing-helper parity, IRQ sampling and fresh-boundary event order."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'joust_native.c').read_text()
start=s.index('static void WaitFreshVsync(void)')
fresh=s[start:s.index('\n#endif\n\n#if defined(JOUST_C_TIMING_REFERENCE)',start)].replace('static void WaitFreshVsync','void __attribute__((noinline)) RefFresh')
start=s.index('u8 JoustBlankLinesRemaining(void)\n{')
blank=s[start:s.index('\n#endif\n\nstatic void WaitForCompositorWindow',start)].replace('u8 JoustBlankLinesRemaining','u8 __attribute__((noinline)) RefBlank')
prefix='#include "joust7800_types.h"\n#include "defines.h"\nextern u8 joust_native_stream_phase;\nextern void ClearVsyncFlag(void),JoustNet_Pump(void),JoustAudio_Service(void);\nextern u8 GetVsyncFlag(void);\n#if !WITH_UZENET\n#define JoustNet_Pump() ((void)0)\n#endif\n#if !JOUST_SAMPLE_AUDIO\n#define JoustAudio_Service() ((void)0)\n#endif\n'
ref=b/'native_timing_reference.c';ref.write_text(prefix+fresh+'\n'+blank)
common=['-mmcu=atmega644','-Os','-fshort-enums','-ffunction-sections','-fdata-sections','-DJOUST_DIRECT_OBJECTS=1','-DVIDEO_MODE=13','-DSOUND_MIXER=2','-DF_CPU=28636360UL','-DFIRST_RENDER_LINE=20','-DSYNC_HSYNC_PULSES=253','-I'+str(ROOT/'include'),'-I'+str(ROOT/'default/native/kernel'),'-I'+str(ROOT/'kernel')]
common+=['-DRAM_TILES_COUNT=54','-DVRAM_TILES_H=20']
def check(label,lines,kind,extra=(),assembly=None,negative=False,online=1,audio=1):
 elf=b/f'native_timing_{label}.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 flags=[*common,f'-DFRAME_LINES={lines}',f'-DTIMING_TEST_KIND={kind}',f'-DWITH_UZENET={online}',f'-DJOUST_SAMPLE_AUDIO={audio}',*extra]
 subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_timing_avr.c'),str(ref),str(ROOT/'tests/native_timing_irq_avr.S'),str(assembly or ROOT/'tools/native_timing_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner),str(hexfile),str(sym['timing_result']),'critical',str(dump),str(sym['timing_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
 if negative:
  assert run.returncode!=0 and dump.exists(),(run.returncode,run.stderr)
  mem=dump.read_bytes();error=mem[sym['timing_error']&4095];count=int.from_bytes(mem[sym['timing_case']&4095:(sym['timing_case']&4095)+4],'little')
  assert error==3 and count>65536,(error,count,run.stderr)
  return dict(missing_retry_rejected=True,error=error,cases_before_rejection=count)
 assert run.returncode==0,(label,run.returncode,run.stderr,dump.read_bytes()[sym['timing_error']&4095] if dump.exists() else 'no SRAM dump')
 timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==(66048 if kind==0 else 131072),timing
 return dict(label=label,lines=lines,timing=timing)
profiles=[check(f'blank{lines}',lines,0) for lines in (184,192)]
profiles += [check(f'fresh{shard}',184,1,[f'-DFLAGS_BEGIN={shard*64}',f'-DFLAGS_END={(shard+1)*64}']) for shard in range(4)]
profiles += [check(f'optional{online}{audio}',184,1,['-DFLAGS_BEGIN=0','-DFLAGS_END=64'],online=online,audio=audio) for online,audio in ((0,0),(0,1),(1,0))]
bad=b/'native_timing_no_retry.S';source=(ROOT/'tools/native_timing_avr.S').read_text();assert source.count('    brne .Lblank_sample')==1
bad.write_text(source.replace('    brne .Lblank_sample','    nop /* negative control: deliberately accept a torn sample */'))
negative=check('negative',184,0,assembly=bad,negative=True)
report=dict(cases=sum(r['timing']['cases'] for r in profiles),profiles=profiles,all_phase_pulse_pairs=True,real_timer1_irq_sweep=True,irq_old_or_new_snapshot_only=True,negative_control=negative,all_flag_stream_phase_pairs=True,stale_flag_cleared=True,network_suppressed_only_for_phase2=True,audio_always_serviced=True,live_phase_changes=True,exact_wait_event_order=True,unrelated_flag_bits_preserved=True,caller_clobbers=True,zero_register=True)
(b/'native-timing94-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
