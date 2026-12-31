"""One-time control-code import; NOT run by the cartridge build.

The executable game is assembled from src/asm. This utility records the C
reference lineage of its initial control routines. Hot kernels have separate
hand-written AVR implementations and are never imported here.
"""
import argparse,hashlib,json,os,re,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/port';KERNEL=Path(os.environ.get('UZEBOX_ROOT',str(ROOT.parents[1])))/'kernel'
FRONTEND_GUARD="/* Skip stack setup only when input, this field's grant and audio are\n * caught up. Transport remains serviced by the caller's net_poll. */\n\tlds r24,input_read\n\tlds r25,input_write\n\tcp r24,r25\n\tbrne .Lsample_work\n\tlds r24,wolf_net_state\n\ttst r24\n\tbreq .Lsample_audio_guard\n\tcpi r24,5\n\tbrne .Lsample_work\n.Lsample_grant_guard:\n\tcall clock_fields\n\tlds r18,last_grant\n\tlds r19,last_grant+1\n\tcp r24,r18\n\tcpc r25,r19\n\tbrne .Lsample_work\n.Lsample_audio_guard:\n\tlds r24,wolf_audio_ready\n\ttst r24\n\tbreq .Lsample_work\n\tret\n.Lsample_work:\n"
def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--only',choices=('frontend','world','aim','network'),help='Preserve other checked-in assembly modules')
    args=ap.parse_args()
    headers=OUT/'assembly-import-include';headers.mkdir(exist_ok=True)
    (headers/'game_compat.h').write_text(''.join(f'#define OW_COMPAT_{i} {209+i}\n' for i in range(4)))
    common=['-mmcu=atmega644','-Os','-g0','-fno-common','-ffunction-sections','-fdata-sections',
        '-DF_CPU=28636360UL','-DWOLF_ASM=1','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(ROOT/'src/video'),
        '-DINTRO_LOGO=0','-DNO_EEPROM_FORMAT=1','-DSOUND_MIXER=2','-DNO_CHANNELS=1',
        '-DAUDIO_OUT_HSYNC_CYCLES=208','-DAUDIO_OUT_VSYNC_CYCLES=145','-DCUSTOM_SOUND_MIXER=1',
        '-DUART=3','-DUART_RX_BUFFER_SIZE=128','-DUART_TX_BUFFER_SIZE=32','-DCONTROLLERS_VSYNC_READ=0',
        '-DSNES_MOUSE=0','-DPF_USE_LSEEK=1','-std=gnu99','-I'+str(KERNEL),'-I'+str(ROOT/'src'),
        '-I'+str(ROOT/'vendor/uzenet'),'-I'+str(headers),'-I'+str(OUT)]
    records=[]
    for source,target in (('src/game.c','world.s'),('src/main.c','frontend.s'),('src/input.c','aim.s'),('src/net/network.c','network.s')):
        if args.only and target!=args.only+'.s':
            old=json.loads((ROOT/'src/asm/reference_import.json').read_text())
            records.extend(r for r in old['imported_controls'] if r['reference']==source)
            continue
        dest=ROOT/'src/asm'/target;temporary=OUT/('import-'+target)
        subprocess.run(['avr-gcc',*common,*(['-mcall-prologues']if target=='frontend.s'else []),'-S',str(ROOT/source),'-o',str(temporary)],check=True)
        text=temporary.read_text()
        text='\n'.join(line for line in text.splitlines() if not line.lstrip().startswith(('.file ','.ident ')))+'\n'
        if target=='frontend.s':
            assert text.count('sample_step:\n')==1
            text=text.replace('sample_step:\n','sample_step:\n'+FRONTEND_GUARD,1)
        if target=='network.s':
            text='#include "game_compat.h"\n'+text
            for i in range(4):
                pattern=r'\tldi (r\d+),lo8\([^\n]+\)\n\tstd Y\+'+str(11+i)+r',\1'
                text,count=re.subn(pattern,lambda m:f'\tldi {m[1]},lo8(OW_COMPAT_{i})\n\tstd Y+{11+i},{m[1]}',text)
                assert count==1,(i,count)
        header=f'/* Initial assembly control-code import from {source}.\n * Kept as assembly in the cartridge; C remains the host behavior reference.\n * tools/import_reference_asm.py is a manual development utility, not a build step. */\n'
        dest.write_text(header+text)
        records.append({'reference':source,'assembly':str(dest.relative_to(ROOT)),
            'reference_sha256':hashlib.sha256((ROOT/source).read_bytes()).hexdigest()})
        print(target,len(text.splitlines()),'assembly lines')
    record={'note':'Initial control-code lineage; hot core, controllers, sprites and scanout are direct AVR implementations.',
            'imported_controls':records,'api_sha256':hashlib.sha256((OUT/'game_api.inc').read_bytes()).hexdigest()}
    (ROOT/'src/asm/reference_import.json').write_text(json.dumps(record,indent=2)+'\n')
if __name__=='__main__':main()
