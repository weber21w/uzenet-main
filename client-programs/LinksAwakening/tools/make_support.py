"""Portable packaging/file helpers; compilation belongs to default/Makefile."""
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import zlib
from uze_bundle import indexed_archive, bundle


def adventure_files(source):
    files = sorted(source.glob('*.DAT')) + sorted(source.glob('*.GBR'))
    return [path for path in files if path.name != 'sfx-source.gbr'
            and not re.fullmatch(r'R[0-9A-F]{2}\.DAT', path.name)]


def pack_adventure(program, target, files, packrom):
    dependency, _ = indexed_archive(files)
    target.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=target.parent) as directory:
        work = Path(directory)
        (work/'assets.bin').write_bytes(dependency)
        (work/'game.properties').write_text('dependency=assets.bin\n')
        subprocess.run([str(packrom.resolve()),str(program.resolve()),target.name,
                        'game.properties'],cwd=work,check=True)
        (work/target.name).replace(target)


def pack_beach_fixture(source, target):
    """Load a baked beach room as the starting scene in emulator-only tests."""
    with TemporaryDirectory() as directory:
        bedroom = Path(directory)/'BEDROOM.DAT'
        shutil.copy2(source/'RF2.DAT',bedroom)
        files = [bedroom if asset.name == bedroom.name else asset
                 for asset in adventure_files(source)]
        packrom = source/('packrom.exe' if sys.platform == 'win32' else 'packrom')
        pack_adventure(source/'combat.uze',target,files,packrom)


def main(args):
    action,*args=args
    if action=='options':
        path=Path(args[0]);value=int(args[1]);assert value in (0,1)
        nes=int(args[2]) if len(args)>2 else 0;assert nes in (0,1)
        text=f'#define COMBAT_DIAGNOSTIC {value}\n#define LA_PAD8 1\n#define LA_PAD8_NES {nes}\n'
        if not path.exists() or path.read_text()!=text:path.write_text(text)
    elif action=='copy':
        source,target=map(Path,args);shutil.copy2(source,target)
    elif action=='mkdir':
        out=Path(args[0]);out.mkdir(parents=True,exist_ok=True);(out/'.directory').touch()
    elif action=='publish':
        source,target,packrom=map(Path,args)
        files=adventure_files(source)
        pack_adventure(source/'combat.uze',target/'LINKAWAK.UZE',files,packrom)
        print(f'Built {target/"LINKAWAK.UZE"} with {len(files)} bundled assets')
    elif action=='tail-chain':
        source,overworld,tail,boss,hideout,field,bottle,packrom=map(Path,args)
        with TemporaryDirectory() as directory:
            child=Path(directory)/'TAIL.UZE'
            program=(tail/'combat.uze').read_bytes()
            child.write_bytes(program+b'\xff'*(61952-len(program)))
            boss_image=Path(directory)/'BOSS.UZE'
            program=(boss/'boss.uze').read_bytes()
            boss_image.write_bytes(program+b'\xff'*(61952-len(program)))
            hideout_image=Path(directory)/'HIDEOUT.UZE'
            program=(hideout/'combat.uze').read_bytes()
            hideout_image.write_bytes(program+b'\xff'*(61952-len(program)))
            field_image=Path(directory)/'FIELD.UZE'
            program=(field/'combat.uze').read_bytes()
            field_image.write_bytes(program+b'\xff'*(61952-len(program)))
            bottle_image=Path(directory)/'BOTTLE.UZE'
            program=(bottle/'combat.uze').read_bytes()
            bottle_image.write_bytes(program+b'\xff'*(61952-len(program)))
            pack_adventure(overworld/'combat.uze',overworld/'LINKAWAK.UZE',
                           [child,boss_image,hideout_image,field_image,bottle_image,source.parent/'boss/MOLDORM.DAT',*adventure_files(source)],packrom)
    elif action=='boss':
        source,target=map(Path,args)
        shutil.copy2(source/'SFX.DAT',source/'BOSSFX.DAT')
        files=[source/n for n in ('ARENA.DAT','BOSS.DAT','BOSSFX.DAT','ARENART.DAT','MOLDORM.GBR','DEFEAT.GBR')]
        for name in ('POWDER.DAT','TEXTFONT.DAT','MUSIC.DAT'):
            shutil.copy2(source.parent/'combat'/name,source/name);files.append(source/name)
        blob,entries=bundle((source/'boss.uze').read_bytes(),files)
        (target/'BOSS.UZE').write_bytes(blob)
        for path in files[:6]:shutil.copy2(path,target/path.name)
        (source/'manifest.json').write_text(json.dumps(dict(kind='local Moldorm stress arena',files=entries),indent=2))
        print('Published BOSS.UZE; production LINKAWAK.UZE unchanged')
    elif action=='pack':
        source,target,profile=args;data=Path(source).read_bytes()
        if len(data)>61440:raise ValueError('Program exceeds 60 KiB application flash')
        header=bytearray(512);header[:8]=b'UZEBOX\x01\x00'
        struct.pack_into('<IH',header,8,len(data),2026)
        name=b"Link's Awakening DX" if profile in ('game','ladx','combat','boss') else profile.encode()
        header[14:14+len(name)]=name
        _icp=Path(__file__).resolve().parents[1]/'icon.raw'
        if _icp.exists():
            _ic=_icp.read_bytes()
            header[78:334]=bytes(((_ic[i*3]&0xE0)>>5)|((_ic[i*3+1]&0xE0)>>2)|(_ic[i*3+2]&0xC0) for i in range(256))
        struct.pack_into('<I',header,334,zlib.crc32(data))
        if profile in ('game','ladx','music','hybrid','tilebench','sprites','combat','boss'):header[338]=16;header[409]=2
        description=b'Native port development; see README.md'
        header[339:339+len(description)]=description
        Path(target).write_bytes(header+data)
    elif action=='size':
        source,tool,profile=args
        text=subprocess.check_output([tool,'-A',source],text=True)
        sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',text,re.M)}
        flash=sizes.get('.text',0)+sizes.get('.data',0)
        sram=sum(sizes.get(k,0) for k in ('.data','.bss','.noinit'))
        if flash>61440 or sram>4096:raise ValueError('Application memory budget exceeded')
        Path(source).with_name('memory.json').write_text(json.dumps(dict(profile=profile,
            flash=flash,sram=sram,application_flash_budget=61440,flash_remaining=61440-flash,
            sram_remaining_for_stack=4096-sram),indent=2)+'\n')
    elif action=='clean':
        directory,game,*objects=args
        out=Path(directory).resolve();root=Path(__file__).resolve().parents[1]/'default'
        if out!=root and root not in out.parents:raise ValueError('Clean target outside default')
        names=[game+s for s in ('.elf','.hex','.eep','.bin','.lss','.sym','.map','.uze')]
        names+=objects+[str(Path(o).with_suffix('.d')) for o in objects]+['memory.json','.directory']
        for name in names:
            if Path(name).name!=name:raise ValueError('Unexpected clean filename')
            (out/name).unlink(missing_ok=True)
    else:raise ValueError(action)
if __name__=='__main__':main(sys.argv[1:])
