"""Build the level 2 (Base 1) program: build/jungle/base/BASE.{elf,bin,hex,sym}."""
import hashlib
from pathlib import Path
import build_jungle as B
R=B.ROOT;O=B.OUT;D=O/'base';A=R/'src/avr'
OUTPUTS=[D/'BASE.DAT',D/'base_assets.h',A/'base_logic.inc',A/'base_sound.inc',R/'src/base/base_ram.h']
def main(sector,assets=False):
    # Made from the NES ROM and its disassembly, which the source archive leaves out.
    if assets or not all(p.exists() for p in OUTPUTS):
        import base_assets,export_base,export_sound
        base_assets.export();export_base.export();export_sound.export('base')
    payload=(D/'BASE.DAT').read_bytes();assert len(payload)%512==0
    # DPCM at the NES weight: 0.89 of a pulse step for each DAC step (pcm.h holds half steps)
    pcm=(O/'pcm.h').read_text();head,body=pcm.split('pcm_samples[] PROGMEM={');data,tail=body.split('}',1)
    loud=','.join(str(round((int(v)-256*(int(v)>127))*1.78)&255) for v in data.split(','))
    (D/'base_pcm.h').write_text(head+'pcm_samples[] PROGMEM={'+loud+'}'+tail)
    B.run(['avr-gcc',*B.FLAGS,'-fdebug-prefix-map='+str(R)+'=.','-I'+str(D),'-S',R/'src/base/base.c','-o',A/'base_runtime.s'])
    B.run(['avr-gcc',*B.FLAGS,'-fdebug-prefix-map='+str(R)+'=.','-S',R/'src/audio/apu_full.c','-o',A/'base_audio.s'])
    sources=[O/'uzeboxVideoEngineCore.s',A/'platform.s',A/'video_hooks.s',R/'src/spiram.s',A/'base_audio.s',R/'src/audio/2a03_inline.s',
        A/'base_runtime.s',A/'base_blit.s',A/'base_core.s',A/'base_sound.s',A/'launcher_bundle.s',R/'src/net/transport_uart.S']
    objects=[]
    for i,s in enumerate(sources):
        o=D/f'{i}-{s.stem}.o';objects.append(o)
        mix=['-DAPU_MIX_BASE=0x58','-DAPU_TRI_WIDE=1'] if s.name=='2a03_inline.s' else []
        B.run(['avr-gcc',*B.FLAGS,*mix,'-x','assembler-with-cpp','-c',s,'-o',o])
    elf=D/'BASE.elf'
    B.run(['avr-gcc','-mmcu=atmega644','-Wl,--gc-sections,-Map='+str(D/'BASE.map'),
        f'-Wl,--defsym=bundle_this_record=2,--defsym=bundle_level_sector={sector},--defsym=bundle_level_sectors={len(payload)//512}',*objects,'-o',elf])
    (D/'BASE.sym').write_text(B.run(['avr-nm','-n',elf]))
    B.run(['avr-objcopy','-O','ihex','-R','.eeprom',elf,D/'BASE.hex']);B.run(['avr-objcopy','-O','binary','-R','.eeprom',elf,D/'BASE.bin'])
    size={r.split()[0]:int(r.split()[1]) for r in B.run(['avr-size','-A',elf]).splitlines() if r.startswith('.')}
    flash=size.get('.text',0)+size.get('.data',0);ram=size.get('.data',0)+size.get('.bss',0)
    print('base flash',flash,'sram',ram);assert flash<=61440 and ram<3700
    return dict(flash=flash,sram=ram)
if __name__=='__main__':import sys;main(121,'--assets' in sys.argv)          # alone: the pictures follow its own record
