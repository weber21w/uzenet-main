"""Build the launcher and join it with the level programs into one CONTRA.UZE.

Layout: launcher record, one 61,952-byte record per level, then each level's
asset payload on a 512-byte boundary. PackRom appends everything after the
launcher through dependency=, so only CONTRA.UZE goes on the SD card.
"""
import hashlib,json,os,shutil,struct,subprocess,zlib
from pathlib import Path
import build_jungle as B
R=B.ROOT;O=B.OUT;RECORD=61952;L=O/'launcher'

def record_check(uze,program):
    assert uze[:6]==b'UZEBOX' and len(uze)>=RECORD
    assert struct.unpack_from('<I',uze,8)[0]==len(program)
    assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(program)&0xffffffff
    assert uze[512:512+len(program)]==program

def pack(folder,name,properties):
    if (R/'icon.raw').exists() and 'icon=' not in properties:
        (folder/'icon.raw').write_bytes((R/'icon.raw').read_bytes())
        properties=properties.rstrip('\n')+'\nicon=icon.raw\n'
    (folder/'gameinfo.properties').write_text(properties)
    tool=Path(os.environ.get('PACKROM',str(B.UZEBOX/'tools/packrom/packrom')))
    B.run([tool,name+'.hex',name+'.UZE','gameinfo.properties'],cwd=folder)
    return (folder/(name+'.UZE')).read_bytes()

def launcher():
    L.mkdir(exist_ok=True);a=R/'src/avr'
    sources=[O/'uzeboxVideoEngineCore.s',a/'platform.s',a/'video_hooks.s',R/'src/spiram.s',a/'audio.s',
        R/'src/audio/2a03_inline.s',a/'launcher.s',a/'launcher_bundle.s',R/'src/net/transport_uart.S']
    objects=[]
    for i,s in enumerate(sources):
        obj=L/f'{i}-{s.stem}.o';objects.append(obj)
        B.run(['avr-gcc',*B.FLAGS,'-x','assembler-with-cpp','-c',s,'-o',obj])
    elf=L/'LAUNCHER.elf'
    B.run(['avr-gcc','-mmcu=atmega644','-Wl,--gc-sections,-u,release_identity,-Map='+str(L/'LAUNCHER.map'),
        '-Wl,--defsym=bundle_this_record=0,--defsym=bundle_level_sector=0,--defsym=bundle_level_sectors=0',*objects,'-o',elf])
    (L/'LAUNCHER.sym').write_text(B.run(['avr-nm','-n',elf]))
    B.run(['avr-objcopy','-O','ihex','-R','.eeprom',elf,L/'LAUNCHER.hex'])
    B.run(['avr-objcopy','-O','binary','-R','.eeprom',elf,L/'LAUNCHER.bin'])
    return (L/'LAUNCHER.bin').read_bytes()

def main():
    child_build=B.main()                       # writes build/jungle/CONTRA.{hex,bin,sym}
    level=(O/'CONTRA.bin').read_bytes()
    child=pack(O,'CONTRA','name=Contra Jungle 128x112\nauthor=Lee Weber\nyear=2026\nspiram=2\ndesc=Jungle level program\n')
    child=child.ljust(RECORD,b'\xff');assert len(child)==RECORD;record_check(child,level)
    payload=(O/'JUNGLE.DAT').read_bytes();payload=payload.ljust(-(-len(payload)//512)*512,b'\xff')
    import build_base
    base_sector=B.PAYLOAD_SECTOR+len(payload)//512;base_build=build_base.main(base_sector)
    base=(build_base.D/'BASE.bin').read_bytes()
    second=pack(build_base.D,'BASE','name=Contra Base 1 128x112\nauthor=Lee Weber\nyear=2026\nspiram=2\ndesc=Base level program\n')
    second=second.ljust(RECORD,b'\xff');assert len(second)==RECORD;record_check(second,base)
    pictures=(build_base.D/'BASE.DAT').read_bytes()
    program=launcher();assert len(program)<=61440
    assert program.count(b'UZROMID1')==1,'Launcher lost the release ID'
    (L/'BUNDLE.DAT').write_bytes(child+second+payload+pictures)
    uze=pack(L,'LAUNCHER','name=Contra 128x112\nauthor=Lee Weber\nyear=2026\nspiram=2\ndesc=Contra for Uzebox\ndependency=BUNDLE.DAT\n')
    record_check(uze,program)
    assert uze[RECORD:]==child+second+payload+pictures,'Bundle payload changed'
    assert B.PAYLOAD_SECTOR*512==3*RECORD and uze[3*RECORD:3*RECORD+len(payload)]==payload and uze[base_sector*512:]==pictures
    target=R/'default/CONTRA.UZE';target.write_bytes(uze)
    # Same file with the level first: lets the level checks boot it directly.
    direct=O/'direct';direct.mkdir(exist_ok=True)
    (direct/'CONTRA.UZE').write_bytes(child+uze[RECORD:])
    record=dict(uze_bytes=len(uze),uze_sha256=hashlib.sha256(uze).hexdigest(),records=['launcher','jungle','base'],
        launcher_flash_bytes=len(program),jungle_flash_bytes=len(level),base_flash_bytes=len(base),payload_sector=B.PAYLOAD_SECTOR,
        bootloader_required='5.0.06 or newer',package_verified=True,hardware_tested=False)
    (O/'bundle.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
if __name__=='__main__':main()
