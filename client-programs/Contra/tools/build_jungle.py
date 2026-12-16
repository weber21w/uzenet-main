"""Compile the Jungle gameplay slice and all-stage scrolling tour into one UZE."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import zlib

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/jungle'
UZEBOX=Path(os.environ.get('UZEBOX_ROOT',str(ROOT.parents[1])))
KERNEL=UZEBOX/'kernel'


def run(command,**kwargs):
    p=subprocess.run(list(map(str,command)),text=True,capture_output=True,**kwargs)
    if p.returncode:
        print(p.stdout+p.stderr)
        p.check_returncode()
    return p.stdout


def main():
    ap=argparse.ArgumentParser();ap.add_argument('--assets',action='store_true');ap.add_argument('--release',action='store_true',default=True);args=ap.parse_args()
    OUT.mkdir(parents=True,exist_ok=True)
    asset_record=OUT/'assets.json'
    base_record=json.loads(asset_record.read_text()) if asset_record.exists() else {}
    stale_scaling=not base_record.get('scaling','').startswith('Nearest') or base_record.get('generator_sha256')!=hashlib.sha256((ROOT/'tools/jungle_assets.py').read_bytes()).hexdigest()
    required=('JUNGLE.DAT','assets.h','sprites.h','background.h','background_constants.inc','gameplay_data.h','pcm.h')
    export_base=args.assets or stale_scaling or any(not (OUT/name).exists() for name in required)
    if export_base:
        import jungle_assets
        jungle_assets.export()
    stage_record=json.loads((OUT/'stages.json').read_text()) if (OUT/'stages.json').exists() else {}
    stale_stages=stage_record.get('base_sha256')!=hashlib.sha256((OUT/'JUNGLE.DAT').read_bytes()).hexdigest() or stage_record.get('generator_sha256')!=hashlib.sha256((ROOT/'tools/stage_assets.py').read_bytes()).hexdigest()
    if export_base or stale_stages or not (OUT/'levels.h').exists() or not (OUT/'CONTRA.DAT').exists():
        import stage_assets
        stage_assets.export()
    pixels=[]
    for i in range(64):
        pixels+=['mov ZL,r10','swap ZL','andi ZL,15','ld r16,Z','out VIDEO_PORT,r16',
                 'nop','nop','nop','nop','nop','nop',
                 'mov ZL,r10','andi ZL,15','ld r16,Z','out VIDEO_PORT,r16',
                 'in r10,_SFR_IO_ADDR(SPDR)','out _SFR_IO_ADDR(SPDR),r2','nop','nop','nop']
    (OUT/'pixels.inc').write_text('\n'.join(pixels)+'\n')
    inputs=[*sorted((ROOT/'src').rglob('*'))]
    compatibility=hashlib.sha256(b''.join(p.read_bytes() for p in inputs if p.is_file() and p.suffix.lower() in ('.c','.h','.s','.inc'))+(OUT/'CONTRA.DAT').read_bytes()).digest()[:4]
    (OUT/'network_identity.h').write_text('static const uint8_t network_compat[4] PROGMEM={'+','.join(map(str,compatibility))+'};\n')
    kernel=(KERNEL/'uzeboxVideoEngineCore.s').read_text()
    exit_code='sync_end:\t\n\t;restore flags\n\tpop ZL\n\tout _SFR_IO_ADDR(SREG),ZL'
    assert kernel.count(exit_code)==1
    kernel=kernel.replace(exit_code,'\tpop ZL\n\tori ZL,0x80\n\trjmp .Lcontra_sync_flags\nsync_end:\n\tcall NetworkUartBlank\n\tpop ZL\n.Lcontra_sync_flags:\n\tout _SFR_IO_ADDR(SREG),ZL')
    (OUT/'uzeboxVideoEngineCore.s').write_text(kernel)
    flags=['-mmcu=atmega644','-Os','-g','-fno-common','-ffunction-sections','-fdata-sections','-DCONTRA_RELEASE='+str(int(args.release)),
           '-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(ROOT/'src/video'),
           '-DINTRO_LOGO=0','-DNO_EEPROM_FORMAT=1','-DSOUND_MIXER=3','-DCUSTOM_SOUND_MIXER=1',
           '-DNO_CHANNELS=1','-DAUDIO_OUT_HSYNC_CYCLES=207','-DAUDIO_OUT_VSYNC_CYCLES=66',
           '-DSCROLLING=0','-DUART=0','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1',
           '-I'+str(KERNEL),'-I'+str(ROOT/'src'),'-I'+str(ROOT/'src/net/shared'),'-I'+str(OUT)]
    sources=[OUT/'uzeboxVideoEngineCore.s',KERNEL/'uzeboxCore.c',KERNEL/'uzeboxVideoEngine.c',
             KERNEL/'petitfatfs/pff.c',KERNEL/'petitfatfs/diskio.c',
             ROOT/'src/gameplay.c',ROOT/'src/projectiles.c',ROOT/'src/background.s',ROOT/'src/spiram.s',ROOT/'src/audio/2a03.c',ROOT/'src/audio/2a03_inline.s',ROOT/'src/jungle.c']
    sources += [ROOT/'src/net/network.c',ROOT/'src/net/transport_uart.S',ROOT/'src/net/shared/un_minimal_avr.S',ROOT/'src/net/shared/uzenet_boot_client.c']
    sources += [ROOT/'src/background_cache.c']
    objects=[]
    for i,s in enumerate(sources):
        obj=OUT/f'{i}-{s.stem}.o';objects.append(obj)
        extra=['-x','assembler-with-cpp'] if s.suffix.lower()=='.s' else ['-std=gnu99','-Wall','-Wextra']
        if s.name=='gameplay.c':extra+=['-fno-tree-forwprop']
        if s.name=='jungle.c':extra+=['-O2']
        messages=run(['avr-gcc',*flags,*extra,'-c',s,'-o',obj])
    elf=OUT/'CONTRA.elf'
    run(['avr-gcc','-mmcu=atmega644','-Wl,--gc-sections,-Map='+str(OUT/'CONTRA.map'),*objects,'-o',elf])
    (OUT/'CONTRA.sym').write_text(run(['avr-nm','-n',elf]))
    run(['avr-objcopy','-O','ihex','-R','.eeprom',elf,OUT/'CONTRA.hex'])
    run(['avr-objcopy','-O','binary','-R','.eeprom',elf,OUT/'CONTRA.bin'])
    size=run(['avr-size','-A',elf]);print(size)
    sections={r.split()[0]:int(r.split()[1]) for r in size.splitlines() if r.startswith('.')}
    flash=sections.get('.text',0)+sections.get('.data',0)
    sram=sections.get('.data',0)+sections.get('.bss',0)
    assert flash<=61440,flash
    assert sram<3800,('Insufficient stack reserve',sram)
    metadata=OUT/'gameinfo.properties'
    metadata.write_text('name=Contra Jungle 128x112\nauthor=Lee Weber\nyear=2026\nspiram=2\ndesc=Jungle gameplay slice\ndependency=CONTRA.DAT\n')
    packrom=Path(os.environ.get('PACKROM',str(UZEBOX/'tools/packrom/packrom')))
    log=run([packrom,'CONTRA.hex','CONTRA.UZE',metadata.name],cwd=OUT)
    (OUT/'packrom.log').write_text(log)
    uze=(OUT/'CONTRA.UZE').read_bytes();payload=(OUT/'CONTRA.DAT').read_bytes()
    assert uze[61952:]==payload
    assert len(uze)==61952+len(payload)
    assert uze[:6]==b'UZEBOX'
    program=(OUT/'CONTRA.bin').read_bytes()
    identity=json.loads((ROOT/'official-rom.json').read_text())
    marker=b'UZROMID1'+identity['room_rom_id'].encode()+struct.pack('<I',identity['build'])
    assert program.count(b'UZROMID1')==1 and marker in program,'ROM identity differs from official-rom.json'
    assert uze[512:512+len(program)]==program
    assert uze[512+len(program):61952]==b'\xff'*(61440-len(program))
    assert struct.unpack_from('<I',uze,8)[0]==len(program)
    assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(program)&0xffffffff
    assert struct.unpack_from('<I',uze,405)[0]==len(payload)
    target=ROOT/'default/CONTRA.UZE'
    shutil.copy2(OUT/'CONTRA.UZE',target)
    record=dict(flash_bytes=flash,sram_bytes=sram,stack_budget=4096-sram,
                asset_bytes=len(payload),spiram_bytes=131072,spiram_loaded_bytes=(OUT/'JUNGLE.DAT').stat().st_size,
                spiram_free_bytes=131072-max((OUT/'JUNGLE.DAT').stat().st_size,max(s['spiram_peak'] for s in json.loads((OUT/'stages.json').read_text())['stages'])),full_level_screens=13,levels_in_package=8,dependency_offset=61952,
                uze_bytes=len(uze),uze_sha256=hashlib.sha256(uze).hexdigest(),
                source_mixer='../Zelda3/2a03.c + 2a03_inline.s; fixed-cycle PCM percussion voice added',
                package_verified=True,hardware_tested=False)
    (OUT/'build.json').write_text(json.dumps(record,indent=2)+'\n')
    print(json.dumps(record,indent=2))
    print(target)


if __name__=='__main__':main()
