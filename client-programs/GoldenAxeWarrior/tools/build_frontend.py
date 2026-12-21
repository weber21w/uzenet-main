"""Compile disposable Mode 3 title/story applications; bundle them with gameplay."""
import json
import re
import struct
import subprocess
import zlib
from build import ROOT,BUILD,tool,PROGRAM_LIMIT,MUSIC_FILE_OFFSET


def uze(program,title):
    metadata=json.loads((ROOT/'official-rom.json').read_text())
    identity=metadata['room_rom_id'].encode('ascii')
    assert len(identity)==8 and metadata['build']>0
    program+=b'UZROMID1'+identity+struct.pack('<I',metadata['build'])
    assert len(program)<=PROGRAM_LIMIT
    header=bytearray(512);header[:8]=b'UZEBOX\1\0'
    struct.pack_into('<IH',header,8,len(program),2026)
    header[14:14+len(title)]=title
    struct.pack_into('<I',header,334,zlib.crc32(program))
    return header+program.ljust(PROGRAM_LIMIT,b'\xff')


def build(flags):
    import os
    from pathlib import Path
    kernel=Path(os.environ.get('UZEBOX_ROOT',str(ROOT.parents[1])))/'kernel'
    if not (kernel/'videoMode3/videoMode3core.s').exists():
        kernel=Path.home()/'dev/uzebox-master/kernel'
    # Keep the shared kernel untouched. Balance the added loads/branches with
    # its existing waits so the first HSYNC and active pixels remain aligned.
    core=(kernel/'videoMode3/videoMode3core.s').read_text()
    before='\tclr   r22              ; Fine Y scrolling (line counter within tile row)\n\n\tWAIT  r17,     23'
    after='\tlds   r22,     front_fine ; Main section fine Y (0-7)\n\n\tWAIT  r17,     22'
    assert core.count(before)==1;core=core.replace(before,after)
    before='\tmovw  XL,      r20     ; Overlay tile table\n\n\tWAIT  r17,     15'
    after='\tmovw  XL,      r20     ; Overlay tile table\n\n\tbreq  .+2\n\tclr   r22              ; Fixed overlay always starts at row zero\n\tWAIT  r17,     13'
    assert core.count(before)==1;core=core.replace(before,after)
    (BUILD/'frontend_video_core.s').write_text(core)
    flags=[f for f in flags if not f.startswith(('-DRAM_TILES_COUNT=','-DVIDEO_MODE='))]+['-DVIDEO_MODE=0','-DVIDEO_MODE_PATH=frontend','-DRAM_TILES_COUNT=0','-DOVERLAY_LINES=14','-DGAW_FRONTEND=1']
    probe=BUILD/'frontend_layout.c'
    probe.write_text('#include <stddef.h>\n#include "audio/sms_psg.h"\nchar layout_attenuation[offsetof(SmsPsg,attenuation)+1];\n')
    assembly=BUILD/'frontend_layout.s'
    subprocess.run([tool('avr-gcc'),*[f for f in flags if f!='-flto'],'-S',str(probe),'-o',str(assembly)],check=True)
    size=int(re.search(r'\.size\s+layout_attenuation,\s*(\d+)',assembly.read_text())[1])
    (BUILD/'frontend_layout.json').write_text(json.dumps({'psg_attenuation':size-1}))
    images=[]
    for story in (False,True):
        name='story' if story else 'title';folder=BUILD/name;folder.mkdir(exist_ok=True)
        options=flags+(['-DGAW_STORY=1'] if story else [])
        sources=[kernel/'uzeboxVideoEngineCore.s',kernel/'uzeboxCore.c',kernel/'uzeboxVideoEngine.c',
                 ROOT/'frontend/main.c',ROOT/'game/save.c',ROOT/'storage/music.c',ROOT/'audio/game_audio.c',
                 ROOT/'audio/sms_psg.c',ROOT/'audio/output.c',ROOT/'audio/sms_mixer.S',kernel/'spiram.s']
        objects=[]
        for source in sources:
            obj=folder/(source.stem+'.o');extra=['-x','assembler-with-cpp','-Wa,-mno-link-relax'] if source.suffix.lower()=='.s' else []
            subprocess.run([tool('avr-gcc'),*options,*extra,'-c',str(source),'-o',str(obj)],check=True);objects.append(str(obj))
        elf=folder/(name+'.elf')
        subprocess.run([tool('avr-gcc'),'-mmcu=atmega644','-flto','-Os','-mcall-prologues',
                        f'-Wl,-Map={folder/name}.map,--gc-sections,-T,{ROOT/"flash_limit.ld"}',*objects,'-o',str(elf)],check=True)
        binary=folder/(name+'.bin');subprocess.run([tool('avr-objcopy'),'-O','binary','-R','.eeprom',str(elf),str(binary)],check=True)
        syms=subprocess.check_output([tool('avr-nm'),'-n',str(elf)],text=True)
        (folder/'symbols.json').write_text(json.dumps({n.split('.lto_priv.')[0]:int(a,16)-0x800000 for a,n in re.findall(r'^([0-9a-f]+) [bBdD] ([\w.]+)$',syms,re.M)},indent=2))
        images.append(uze(binary.read_bytes(),('GAW Story' if story else 'Golden Axe Warrior').encode()))
        subprocess.run([tool('avr-size'),'-C','--mcu=atmega644',str(elf)],check=True)
    gameplay=(BUILD/'gameplay.uze').read_bytes()[:MUSIC_FILE_OFFSET]
    result=images[0]+(BUILD/'GAWMUS.DAT').read_bytes()+(BUILD/'FRONTMUS.DAT').read_bytes()+images[1]+gameplay+(BUILD/'GAWAST.DAT').read_bytes()
    size=int(re.search(r'GAW_BUNDLE_BYTES (\d+)',(BUILD/'bundle_layout.h').read_text())[1]);assert len(result)==size
    struct.pack_into('<I',result,0x195,len(result)-MUSIC_FILE_OFFSET)
    (ROOT/'default/GAW.UZE').write_bytes(result)
    print(f'BL5 overlays: title + story + gameplay, one {len(result)}-byte GAW.UZE')
