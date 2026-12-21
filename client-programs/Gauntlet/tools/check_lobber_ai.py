"""Lobber targeting, retreat and four-slot allocation against retained C."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/lobber-ai-asm'
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(out/'before/monsters.c').read_text();a=s.index('static u8 Lobber(');b=s.index('static void MonsterDraw(',a)
(out/'lobber-reference.inc').write_text(s[a:b].replace('static u8 Lobber(','static u8 LobberReference(',1))
def section(file,name):
    s=(root/file).read_text();a=s.index('.section '+name+',');b=s.find('.section ',a+1)
    return s[a:b if b>=0 else len(s)]
mock=''
for name,target,regs in [('SpiRamReadU8','ReadModel',[0,*range(18,24),26,27,30,31]),
 ('SpiRamWriteU8','WriteModel',[0,*range(18,25),26,27,30,31])]:
    mock+=f'.global {name}\n{name}:\n'+''.join(f'push r{r}\n' for r in regs)+f'call {target}\n'+''.join(f'pop r{r}\n' for r in reversed(regs))+'ret\n'
for name in ['SpiReadByte1','SpiWriteByte1']:mock+=section('video-init.S','.text.'+name)
s=(root/'foreground.S').read_text();a=s.index('.global LobRead');b=s.index('.size LobRead,',a)
mock+='.section .text.LobRead,"ax",@progbits\n'+s[a:b]+'.size LobRead,.-LobRead\n'
mock+=section('game-state.S','.text.LobWrite')
mock+=section('foreground.S','.text.ClearDirection').replace('ClearDirection','ClearDirectionCore')
mock+=section('foreground.S','.progmem.direction_masks')
(out/'mocks.S').write_text(mock)
elf=base+'/build/lobber-ai-asm/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-I'+base,'-I'+base+'/build/lobber-ai-asm',
 '-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/lobber_ai_test.c',base+'/lobber-ai.S',base+'/build/lobber-ai-asm/mocks.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],
 text=True,capture_output=True,timeout=240)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 153856\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=153856,all_wrapped_distance_pairs=True,unsigned_seam_targeting=True,
    all_quadrants=True,all_slot_occupancies=True,ordered_spi=True,all_free_masks_and_directions=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
