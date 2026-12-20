"""Explicit maintenance tool: translate the C reference into editable AVR assembly.

The normal game build never invokes this. Re-exporting overwrites hand edits;
write to a separate directory for comparison when changing the reference.
"""
import argparse,hashlib,json,os,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/jungle'
K=Path(os.environ.get('UZEBOX_ROOT',str(R.parents[2])))/'kernel'
MODULES=[('platform',K/'uzeboxCore.c'),('video_hooks',K/'uzeboxVideoEngine.c'),
    ('filesystem',K/'petitfatfs/pff.c'),('sd_card',K/'petitfatfs/diskio.c'),
    ('gameplay',R/'src/gameplay.c'),('projectiles',R/'src/projectiles.c'),
    ('audio',R/'src/audio/2a03.c'),('runtime',R/'src/jungle.c'),
    ('network',R/'src/net/network.c'),('bootstrap',R/'src/net/shared/uzenet_boot_client.c'),
    ('cache',R/'src/background_cache.c')]
def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    if any(a.output.iterdir()):raise SystemExit('Choose an empty output directory; exporting must not overwrite hand-tuned assembly.')
    flags=['-mmcu=atmega644','-Os','-fno-common','-ffunction-sections','-fdata-sections','-DCONTRA_RELEASE=1',
        '-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'src/video'),'-DINTRO_LOGO=0','-DNO_EEPROM_FORMAT=1',
        '-DSOUND_MIXER=3','-DCUSTOM_SOUND_MIXER=1','-DNO_CHANNELS=1','-DAUDIO_OUT_HSYNC_CYCLES=207','-DAUDIO_OUT_VSYNC_CYCLES=66',
        '-DSCROLLING=0','-DUART=0','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1',
        '-I'+str(K),'-I'+str(R/'src'),'-I'+str(R/'src/net/shared'),'-I'+str(O),'-std=gnu99','-Wall','-Wextra']
    origins={}
    for name,source in MODULES:
        extra=['-fno-tree-forwprop'] if name=='gameplay' else ['-O2'] if name=='runtime' else []
        target=a.output/(name+'.s')
        subprocess.run(['avr-gcc',*flags,*extra,'-S','-fverbose-asm',str(source),'-o',str(target)],check=True)
        text=target.read_text()
        if name=='network':
            import re
            text,count=re.subn(r'(network_compat:\n)(?:\s*\.byte[^\n]*\n){4}',r'\1#include "network_identity.inc"\n',text)
            assert count==1,'Expected four compatibility bytes'
            text,count=re.subn(r'(contra_identity:\n).*?(?=\t.section)',r'\1#include "rom_identity.inc"\n',text,count=1,flags=re.S)
            assert count==1
        target.write_text('/* AVR assembly baseline derived from '+str(source.relative_to(R) if source.is_relative_to(R) else source.relative_to(K))+'.\n * GPL-3.0-or-later; normal builds assemble this source directly. */\n'+text)
        origins[name]=dict(source=str(source),sha256=hashlib.sha256(source.read_bytes()).hexdigest())
    assets={name:hashlib.sha256((O/name).read_bytes()).hexdigest() for name in ('assets.h','sprites.h','background.h','background_constants.inc','gameplay_data.h','pcm.h','levels.h','CONTRA.DAT')}
    record=dict(compiler=subprocess.check_output(['avr-gcc','--version'],text=True).splitlines()[0],origins=origins,assets=assets,abi={name:hashlib.sha256((R/name).read_bytes()).hexdigest() for name in ('src/gameplay.h', 'src/net/network.h', 'src/net/shared/un_uart_avr.h', 'src/net/shared/un_minimal.h', 'src/net/shared/uzenet_boot_client.h', 'src/audio/2a03.h', 'src/font.h')},
        note='Compiler-derived behavior baseline. Hand-tuned files are identified in their headers; C is a host-test reference only.')
    (a.output/'baseline.json').write_text(json.dumps(record,indent=2)+'\n')
    print('Exported',len(MODULES),'AVR modules to',a.output)
if __name__=='__main__':main()
