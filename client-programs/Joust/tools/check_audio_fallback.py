"""Verify fallback foreground publication, replay, and game-RAM independence."""
import subprocess,json,re,shutil
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];n=ROOT/'default/native';b=n/'fallback-foreground41';b.mkdir(exist_ok=True)
if not (b/'runner').exists():shutil.copy2(n/'video_check',b/'runner')
elf=b/'fallback.elf';hexfile=b/'fallback.hex';dump=b/'fallback.sram'
flags=['-mmcu=atmega644','-Os','-std=gnu99','-DJOUST_NATIVE_VIDEO=1','-DJOUST_SAMPLE_AUDIO=1','-DWITH_UZENET=1','-DF_CPU=28636360UL','-DVIDEO_MODE=13','-DNO_CHANNELS=1','-DMAX_SPRITES=38','-DRAM_TILES_COUNT=49','-DSCROLLING=0','-ffunction-sections','-fdata-sections','-I'+str(n/'kernel'),'-I'+str(ROOT/'include'),'-I'+str(ROOT/'kernel')]
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_audio_fallback_avr.c'),str(ROOT/'joust_audio.c'),str(n/'kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
result=subprocess.run([str(b/'runner'),str(hexfile),str(sym['fallback_result']),'critical',str(dump)],capture_output=True,text=True);print(result.stdout,end='');print(result.stderr,end='')
mem=dump.read_bytes();at=sym['fallback_case']&4095;cases=int.from_bytes(mem[at:at+2],'little');print('fallback cursor cases',cases);result.check_returncode()
report=dict(cursor_cases=cases,play_stop_replays=cases*2,voices=2,all_game_ram_unchanged=True,phase_and_lfsr_preserved=True,recipe_parameters_checked=True)
(b/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
