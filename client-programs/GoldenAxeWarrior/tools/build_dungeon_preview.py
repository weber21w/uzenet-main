"""Build the isolated native dungeon combat workbench; preserve production artifacts."""
import ast,binascii,hashlib,json,os,re,struct,subprocess,zlib
from pathlib import Path
from build import ROOT,BUILD,tool
from extract_dungeons import OUT,ROOMS

def build():
    destination=ROOT/'default/dungeon-preview';destination.mkdir(exist_ok=True)
    work=BUILD/'dungeon-preview';work.mkdir(exist_ok=True)
    paths=[BUILD/n for n in ('game_assets.h','asset_meta.h','bundle_layout.h')]
    original={p:p.read_bytes() for p in paths};production=(ROOT/'default/GAW.UZE').read_bytes()
    source=(BUILD/'game_assets.h').read_text();assets=(BUILD/'GAWAST.DAT').read_bytes()
    layout=(BUILD/'bundle_layout.h').read_text()
    def sector(name):return int(re.search('#define '+name+r' (\d+)u',layout)[1])
    asset_sector=sector('ASSET_FILE_SECTOR');game_sector=sector('GAME_PROGRAM_SECTOR')
    assert asset_sector-game_sector==121,'The gameplay slot must fit a complete application'
    def table(name):return ast.literal_eval(re.search(name+r'\[\].*?=(\{.*?\});',source)[1].replace('{','[').replace('}',']'))
    def emit(name,ctype,values,shape=''):
        def fmt(v):return '{'+','.join(fmt(x) if isinstance(x,(list,tuple,bytes)) else str(x) for x in v)+'}'
        return 'static const '+ctype+' '+name+'[]'+shape+' PROGMEM='+fmt(values)+';'
    def replace(name,ctype,values,shape=''):
        nonlocal source
        source,count=re.subn(r'static const '+ctype+' '+name+r'\[\].*?;',lambda _:emit(name,ctype,values,shape),source,count=1);assert count==1,name
    def record(index):
        off,n,_=struct.unpack_from('<HHH',assets,16+index*6);return assets[off*512:off*512+n]
    def macro(name):return int(re.search('#define '+name+r' (\d+)u',source)[1])
    atlas=table('world_tiles');bank=(OUT/'LAB1.DAT').read_bytes();_,tile_count,payload=struct.unpack_from('<HHI',bank,8)
    tiles=[bank[16+i*64:16+(i+1)*64] for i in range(tile_count)]
    def intern(tile):
        tile=bytes(tile)
        if tile not in tiles:tiles.append(tile)
        return tiles.index(tile)
    for name in ('font_tiles','life_tiles','hud_weapon'):
        replace(name,'uint8_t',[intern(atlas[i]) for i in table(name)])
    assert len(tiles)<=226,('Dungeon + native UI atlas',len(tiles))
    replace('world_tiles','uint8_t',tiles,'[64]');replace('world_bases','uint16_t',[0]*16);replace('world_ids','uint8_t',list(ROOMS))
    metadata=bytearray(record(struct.unpack_from('<H',assets,8)[0]+2))
    from extract_dungeon_combat import install
    metadata,sprites,spawns,shift=install(metadata,record(0),table,replace,macro)
    source=re.sub(r'#define META_UI_TEXT \d+u','#define META_UI_TEXT '+str(macro('META_UI_TEXT')+shift)+'u',source)
    neighbors=[[ROOMS.index(r+d) if r+d in ROOMS else 255 for d in (-16,16,-1,1)] for r in ROOMS]
    for name,values in [('WORLD_NEIGHBORS',bytes(sum(neighbors,[]))),('WORLD_SPAWNS',bytes(v for room in spawns for actor in room for v in actor)),('WATER_SITE_OFFSETS',bytes(17)),('JUMP_OFFSETS',bytes(17)),('WATER_OFFSETS',bytes(17))]:
        at=macro('META_'+name);metadata[at:at+len(values)]=values
    maps=[];indices=[];rows=[];start=16+tile_count*64
    for r in range(16):
        at=start+r*2080;mapping=list(struct.unpack_from('<640H',bank,at));assert max(mapping)<226
        maps.append(bytes(mapping)+bytes([intern(bytes(64))])*128)
        flags=bank[at+1280:at+1920]
        packed=bytes(sum(bool(flags[i*8+b]&0xa0)<<b for b in range(8)) for i in range(80))
        for at in range(0,80,4):
            row=packed[at:at+4]
            if row not in rows:rows.append(row)
            indices.append(rows.index(row))
    assert len(rows)<256
    from extract_dungeon_combat import install_geometry
    install_geometry(intern)
    assert len(tiles)<=226,('Dungeon, native UI and mutations',len(tiles))
    replace('world_tiles','uint8_t',tiles,'[64]')
    collision=bytes(indices)+b''.join(rows)
    # The two source kinds have different original loot groups. These rows
    # replace overworld kinds that are not present in this dungeon workbench.
    from rom_machine import SmsProbe
    rom=SmsProbe.load('lab1-entry').rom;base=12*0x4000;n=rom[base+0x226d];ids=rom[base+0x226e:base+0x226e+n]
    for kind,row in ((67,6),(71,0),(95,2)):
        group=rom[base+0x226e+n+ids.index(kind)] if kind in ids else 1
        at=macro('META_LOOT_TABLES')+row*16;metadata[at:at+16]=rom[base+0x22ae+group*16:base+0x22be+group*16]
    from extract_dungeon_combat import loot_reference
    loot_source=loot_reference()
    records=[sprites]+maps+[collision,bytes(metadata)]
    asset=bytearray(512);asset[:8]=b'GAWAST3\0';struct.pack_into('<HHHH',asset,8,16,len(sprites)//32,len(rows),len(collision))
    entries=[]
    for data in records:
        entries.append((len(asset)//512,len(data),binascii.crc_hqx(data,65535)));asset.extend(data);asset.extend(bytes((-len(data))%512))
    for i,entry in enumerate(entries):struct.pack_into('<HHH',asset,16+i*6,*entry)
    crc=binascii.crc_hqx(asset[:510],65535);struct.pack_into('<H',asset,510,crc)
    meta=''.join('#define '+name+' '+str(value)+'u\n' for name,value in [('ASSET_SPRITE_BYTES',len(sprites)),('ASSET_ROOM_COUNT',16),('ASSET_COLLISION_BYTES',len(collision)),('ASSET_METADATA_BYTES',len(metadata)),('ASSET_HEADER_CRC',crc)])+emit('asset_records','uint16_t',entries,'[3]')+'\n'
    prefix=production[:asset_sector*512];total=len(prefix)+len(asset)
    layout=re.sub(r'GAW_BUNDLE_BYTES \d+UL','GAW_BUNDLE_BYTES '+str(total)+'UL',layout)
    try:
        paths[0].write_text(source);paths[1].write_text(meta);paths[2].write_text(layout)
        kernel=ROOT.parents[1]/'kernel';flags=json.loads((BUILD/'build_flags.json').read_text())+['-DGAW_DUNGEON_PREVIEW=1','-DGAW_DUNGEON_COMBAT=1']
        sources=[kernel/'uzeboxVideoEngineCore.s',kernel/'uzeboxCore.c',kernel/'uzeboxVideoEngine.c',ROOT/'game/dungeon_preview.c',ROOT/'game/core.c',ROOT/'game/dungeon_combat.c',ROOT/'game/render.c',ROOT/'game/sprite_span.S',ROOT/'storage/music.c',ROOT/'storage/assets.c',ROOT/'audio/game_audio.c',ROOT/'audio/sms_psg.c',ROOT/'audio/output.c',ROOT/'audio/sms_mixer.S',kernel/'spiram.s']
        objects=[]
        for path in sources:
            obj=work/(path.stem+'.o');extra=['-x','assembler-with-cpp','-Wa,-mno-link-relax'] if path.suffix.lower()=='.s' else []
            subprocess.run([tool('avr-gcc'),*flags,*extra,'-c',str(path),'-o',str(obj)],check=True);objects.append(str(obj))
        elf=work/'dungeon.elf';subprocess.run([tool('avr-gcc'),'-mmcu=atmega644','-flto','-Os','-mcall-prologues','-Wl,--gc-sections,-T,'+str(ROOT/'flash_limit.ld'),*objects,'-o',str(elf)],check=True)
        binary=work/'dungeon.bin';subprocess.run([tool('avr-objcopy'),'-O','binary','-R','.eeprom',str(elf),str(binary)],check=True)
        program=binary.read_bytes();assert len(program)<=61440
        head=bytearray(512);head[:8]=b'UZEBOX\1\0';struct.pack_into('<IH',head,8,len(program),2026);title=b'GAW Dungeon Native Preview';head[14:14+len(title)]=title;struct.pack_into('<I',head,334,zlib.crc32(program));struct.pack_into('<I',head,0x195,total-61952)
        app=head+program.ljust(61440,b'\xff');bundle=bytearray(prefix+asset);bundle[:61952]=app;bundle[game_sector*512:asset_sector*512]=app
        assert len(head)==512 and len(app)==61952 and len(bundle)==total
        (destination/'GAW.UZE').write_bytes(bundle);(work/'application.uze').write_bytes(app)
        loot_test=work/'test_dungeon_loot.exe'
        subprocess.run([os.environ.get('CC','C:/mingw32/bin/gcc.exe' if os.name=='nt' else 'gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-DGAW_DUNGEON_COMBAT=1','-I'+str(ROOT),*[str(ROOT/n) for n in ('tests/test_dungeon_loot.c','game/core.c','game/coop.c','game/dungeon_combat.c','game/render.c','storage/assets.c','storage/music.c')],'-o',str(loot_test)],check=True)
        subprocess.run([str(loot_test),str(loot_source)],env={**os.environ,'GAW_MUSIC_FILE':str(destination/'GAW.UZE')},check=True)
        raw=subprocess.check_output([tool('avr-nm'),'-n',str(elf)],text=True)
        symbols={n:int(a,16)-0x800000 for a,n in re.findall(r'^([0-9a-f]+) [bBdD] ([\w.]+)$',raw,re.M)}
        (work/'symbols.json').write_text(json.dumps(symbols,indent=2))
        music_bytes=int(re.search(r'#define MUSIC_BYTES (\d+)',(BUILD/'music_meta.h').read_text())[1])
        info=dict(preview=True,combat=True,supported_enemy_kinds=[67,71,95],integrated_with_overworld=False,rooms=16,background_tiles=len(tiles),sprite_bytes=len(sprites),map_spi_at=((music_bytes+31)&~31)+len(sprites),flash_bytes=len(program),static_sram_bytes=symbols['__bss_end']-256,asset_file_sector=asset_sector,sha256=hashlib.sha256(bundle).hexdigest(),production_sha256=hashlib.sha256(production).hexdigest(),bytes=len(bundle),controls='D-pad move; A attack; Start pause/retry after defeat; Select next room; B previous room')
        (destination/'preview.json').write_text(json.dumps(info,indent=2)+'\n');print(json.dumps(info,indent=2))
    finally:
        for path,data in original.items():path.write_bytes(data)
    assert (ROOT/'default/GAW.UZE').read_bytes()==production

if __name__=='__main__':build()
