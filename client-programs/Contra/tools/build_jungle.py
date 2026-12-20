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
UZEBOX=Path(os.environ.get('UZEBOX_ROOT') or next(p for p in ROOT.parents if (p/'kernel/uzeboxCore.c').exists()))
KERNEL=UZEBOX/'kernel'
# Launcher and Jungle records precede Jungle's payload in the bundle.
PAYLOAD_SECTOR=3*121                    # launcher, Jungle and Base records come first

FLAGS=['-mmcu=atmega644','-Os','-g','-fno-common','-ffunction-sections','-fdata-sections','-DCONTRA_RELEASE='+'1',
           '-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(ROOT/'src/video'),
           '-DINTRO_LOGO=0','-DNO_EEPROM_FORMAT=1','-DSOUND_MIXER=3','-DCUSTOM_SOUND_MIXER=1',
           '-DNO_CHANNELS=1','-DAUDIO_OUT_HSYNC_CYCLES=207','-DAUDIO_OUT_VSYNC_CYCLES=66',
           '-DSCROLLING=0','-DUART=0','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1',
           '-I'+str(KERNEL),'-I'+str(ROOT/'src'),'-I'+str(ROOT/'src/net/shared'),'-I'+str(OUT)]


def run(command,**kwargs):
    p=subprocess.run(list(map(str,command)),text=True,capture_output=True,**kwargs)
    if p.returncode:
        print(p.stdout+p.stderr)
        p.check_returncode()
    return p.stdout


# Foreground code only: nothing here runs inside the cycle-counted video, SPI
# RAM or UART slots, so a call may take one cycle less.
SHORTEN=('gameplay','projectiles','audio','runtime','network','bootstrap','cache','bundle')
def shorten_calls(flat,link,elf):
    """Link once with every long call and jump labelled, then replace those that
    reach their target with the two-byte form and link again."""
    import re
    pattern=re.compile(r'^([ \t]*)(call|jmp)([ \t]+)([^;\n]+)',re.M);n=0
    labelled={}
    for obj,text in flat.items():
        def mark(m):
            nonlocal n
            before=''.join(text[:m.start()].rsplit('\n',4)[1:])
            if re.search(r'\.\+[4-9]',before):return m[0]  # a skip counts these bytes
            n+=1
            return f'shorten_{n}:\n{m[0]}'
        labelled[obj]=pattern.sub(mark,text)
    def assemble(texts):
        for obj,text in texts.items():
            s=obj.with_suffix('.short.s');s.write_text(text)
            run(['avr-gcc','-mmcu=atmega644','-c',s,'-o',obj])
        link()
    assemble(labelled)
    near=set()
    places={}
    for line in run(['avr-nm',elf]).splitlines():
        address,name=line.split()[0],line.split()[-1]
        if name.startswith('shorten_'):places[int(address,16)]=int(name[8:])
    for m in re.finditer(r'^\s*([0-9a-f]+):\t[0-9a-f ]+\t(?:call|jmp)\t0x([0-9a-f]+)',run(['avr-objdump','-d',elf]),re.M):
        at,to=int(m[1],16),int(m[2],16)
        if at in places and abs(to-at)<4000:near.add(places[at])
    assemble({obj:re.sub(r'shorten_(\d+):\n([ \t]*)(call|jmp)\b',
        lambda m:m[2]+({'call':'rcall','jmp':'rjmp'}[m[3]] if int(m[1]) in near else m[3]),text) for obj,text in labelled.items()})
    print('short calls and jumps',len(near),'of',n)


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
    # Every target translation unit is AVR assembly. The C files are retained
    # solely as host oracles and for the explicit export maintenance tool.
    baseline=json.loads((ROOT/'src/avr/baseline.json').read_text())
    for name,digest in baseline['assets'].items():
        assert hashlib.sha256((OUT/name).read_bytes()).hexdigest()==digest,('Assembly tables need updating for asset change',name)
    for name,digest in baseline['abi'].items():
        assert hashlib.sha256((ROOT/name).read_bytes()).hexdigest()==digest,('Assembly ABI needs updating',name)
    identity=json.loads((ROOT/'official-rom.json').read_text())
    marker=b'UZROMID1'+identity['room_rom_id'].encode()+struct.pack('<I',identity['build'])
    (OUT/'rom_identity.inc').write_text('.byte '+','.join(map(str,marker))+'\n')
    (OUT/'network_identity.inc').write_text('.byte '+','.join(map(str,compatibility))+'\n')
    a=ROOT/'src/avr'
    sources=[OUT/'uzeboxVideoEngineCore.s',a/'platform.s',a/'video_hooks.s',a/'gameplay.s',a/'projectiles.s',ROOT/'src/background.s',ROOT/'src/spiram.s',a/'audio.s',
             ROOT/'src/audio/2a03_inline.s',a/'runtime.s',a/'network.s',ROOT/'src/net/transport_uart.S',
             ROOT/'src/net/shared/un_minimal_avr.S',a/'bootstrap.s',a/'cache.s',a/'bundle.s']
    assert all(source.suffix.lower()=='.s' for source in sources)
    objects=[];flat={}
    assembly_inputs=[]
    for i,s in enumerate(sources):
        obj=OUT/f'{i}-{s.stem}.o';objects.append(obj)
        extra=['-x','assembler-with-cpp']
        messages=run(['avr-gcc',*FLAGS,*extra,'-c',s,'-o',obj])
        if s.parent==a and s.stem in SHORTEN:flat[obj]=run(['avr-gcc',*FLAGS,*extra,'-E',s])
        assembly_inputs.append(dict(source=str(s.relative_to(ROOT)),language='AVR assembly',source_sha256=hashlib.sha256(s.read_bytes()).hexdigest()))
    elf=OUT/'CONTRA.elf'
    link=lambda:run(['avr-gcc','-mmcu=atmega644','-Wl,--gc-sections,-Map='+str(OUT/'CONTRA.map'),
         f'-Wl,--defsym=bundle_this_record=1,--defsym=bundle_level_sector={PAYLOAD_SECTOR},--defsym=bundle_level_sectors={-(-(OUT/"JUNGLE.DAT").stat().st_size//512)}',*objects,'-o',elf])
    shorten_calls(flat,link,elf)
    (OUT/'CONTRA.sym').write_text(run(['avr-nm','-n',elf]))
    run(['avr-objcopy','-O','ihex','-R','.eeprom',elf,OUT/'CONTRA.hex'])
    run(['avr-objcopy','-O','binary','-R','.eeprom',elf,OUT/'CONTRA.bin'])
    size=run(['avr-size','-A',elf]);print(size)
    sections={r.split()[0]:int(r.split()[1]) for r in size.splitlines() if r.startswith('.')}
    flash=sections.get('.text',0)+sections.get('.data',0)
    sram=sections.get('.data',0)+sections.get('.bss',0)
    assert flash<=61440,flash
    assert sram<3800,('Insufficient stack reserve',sram)
    program=(OUT/'CONTRA.bin').read_bytes()
    identity=json.loads((ROOT/'official-rom.json').read_text())
    marker=b'UZROMID1'+identity['room_rom_id'].encode()+struct.pack('<I',identity['build'])
    assert program.count(b'UZROMID1')==1 and marker in program,'ROM identity differs from official-rom.json'
    record=dict(flash_bytes=flash,sram_bytes=sram,stack_budget=4096-sram,
                spiram_bytes=131072,spiram_loaded_bytes=(OUT/'JUNGLE.DAT').stat().st_size,
                spiram_free_bytes=131072-max((OUT/'JUNGLE.DAT').stat().st_size,max(s['spiram_peak'] for s in json.loads((OUT/'stages.json').read_text())['stages'])),full_level_screens=13,payload_sector=PAYLOAD_SECTOR,
                source_mixer='../Zelda3/2a03.c + 2a03_inline.s; fixed-cycle PCM percussion voice added',
                runtime_language='AVR assembly',c_translation_units=0,hardware_tested=False)
    (OUT/'build.json').write_text(json.dumps(record,indent=2)+'\n')
    (OUT/'assembly-inputs.json').write_text(json.dumps(dict(program_sha256=hashlib.sha256(program).hexdigest(),c_translation_units=0,translation_units=assembly_inputs),indent=2)+'\n')
    print(json.dumps(record,indent=2))
    return record


if __name__=='__main__':main()
