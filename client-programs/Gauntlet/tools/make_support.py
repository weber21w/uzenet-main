"""Portable packaging/file helpers; compilation belongs to default/Makefile."""
import json
from pathlib import Path
import re
import shutil
import hashlib
import struct
import subprocess
import sys
import zlib
def main(args):
    action,*args=args
    if action in ('tas-config','uzenet-config','link-cable-config','preview-config','password-config','bl5-config','diagnostics-config','test-preset-config'):
        name,value=args
        if value not in ('0','1'):raise ValueError(action+' must be 0 or 1')
        path=Path(name);content=value+'\n'
        if not path.exists() or path.read_text()!=content:path.write_text(content)
    elif action=='mkdir':
        out=Path(args[0]);out.mkdir(parents=True,exist_ok=True);(out/'.directory').touch()
    elif action=='publish-smb3':
        source,target=map(Path,args)
        rom=source/(source.name+'.uze')
        data=source/'SCROLL.DAT'
        if not rom.is_file() or not data.is_file():raise ValueError('Scrolling build is incomplete')
        target.mkdir(parents=True,exist_ok=True)
        shutil.copy2(rom,target/'SMB3.UZE')
        files=sorted(source.glob('*.DAT'))
        for path in files:shutil.copy2(path,target/path.name)
        published={}
        for src,dst in [(rom,target/'SMB3.UZE')]+[(p,target/p.name) for p in files]:
            content=dst.read_bytes()
            if content!=src.read_bytes():raise ValueError('Published file differs: '+str(dst))
            published[dst.name]=dict(bytes=len(content),sha256=hashlib.sha256(content).hexdigest())
        (source/'published-checks.json').write_text(json.dumps(published,indent=2)+'\n')
        print(f'Published {target/"SMB3.UZE"} and {len(files)} companion SD files')
    elif action=='publish':
        source,target=map(Path,args)
        # Publish companion SD files too: opening the convenient ROM directly
        # must have the same assets available as the development build.
        files=sorted(source.glob('*.DAT'))+sorted(source.glob('*.GBR'))
        rom=source/'combat.uze'
        if not rom.is_file() or not files:raise ValueError('Playable build is incomplete')
        target.mkdir(parents=True,exist_ok=True)
        for path in files:shutil.copy2(path,target/path.name)
        shutil.copy2(rom,target/'LINKAWAK.UZE')
        print(f'Published {target/"LINKAWAK.UZE"} and {len(files)} SD asset files')
    elif action=='pack':
        source,target,profile=args;data=Path(source).read_bytes()
        import os
        bl5=profile=='Gauntlet' and (Path(source).parent/'.bl5-config').exists() and (Path(source).parent/'.bl5-config').read_text().strip()=='1'
        limit=65536 if os.environ.get('GAUNTLET_ALLOW_OVERSIZE')=='1' and profile=='Gauntlet' and not bl5 else 61440
        if len(data)>limit:raise ValueError('Program exceeds application flash limit; resident BL5 reserves the top 4 KiB' if bl5 else 'Program exceeds application flash limit; GAUNTLET_ALLOW_OVERSIZE=1 permits a 64 KiB Gauntlet emulator accuracy build without resident BL5')
        header=bytearray(512);header[:8]=b'UZEBOX\x01\x00'
        struct.pack_into('<IH',header,8,len(data),2026)
        name=b"Link's Awakening DX" if profile in ('game','ladx','combat') else profile.encode()
        header[14:14+len(name)]=name
        _icp=Path(__file__).resolve().parents[1]/'icon.raw'
        if _icp.exists():
            _ic=_icp.read_bytes()
            header[78:334]=bytes(((_ic[i*3]&0xE0)>>5)|((_ic[i*3+1]&0xE0)>>2)|(_ic[i*3+2]&0xC0) for i in range(256))
        struct.pack_into('<I',header,334,zlib.crc32(data))
        if profile in ('game','ladx','music','hybrid','tilebench','sprites','combat','scroll240','scroll240sprites','smb3','Gauntlet'):header[338]=16;header[409]=2
        description=b'Native port development; see README.md'
        header[339:339+len(description)]=description
        if bl5:
            from uze_assets import trailer,verify,find
            saves=None
            if Path(target).exists():
                old=Path(target).read_bytes()
                try:
                    _,at,count=find(old,'SAVES.DAT')
                except KeyError:pass
                else:
                    if count!=3072 or at+count>len(old):raise ValueError('Invalid existing save extent; preserve this UZE for recovery')
                    saves=old[at:at+count]
            assets=trailer(Path(source).parent,saves)
            struct.pack_into('<I',header,405,len(assets))
            # packrom owns dependency padding/concatenation. Runtime needs only
            # the resulting cartridge; these inputs are build intermediates.
            import tempfile
            root=Path(__file__).resolve().parents[1]
            pack_source=root/'tools/packrom.cpp'
            pack_tool=root/'build/packrom/packrom'
            if not pack_tool.exists() or pack_tool.stat().st_mtime<pack_source.stat().st_mtime:
                pack_tool.parent.mkdir(parents=True,exist_ok=True)
                subprocess.run(['g++','-O2',str(pack_source),'-o',str(pack_tool)],check=True)
            with tempfile.TemporaryDirectory(prefix='gauntlet-pack-') as scratch:
                scratch=Path(scratch)
                (scratch/'program.uze').write_bytes(header+data)
                (scratch/'payload.dat').write_bytes(assets)
                (scratch/'rom.properties').write_text('dependency=payload.dat\n')
                subprocess.run([str(pack_tool),'program.uze','packed.uze','rom.properties'],cwd=scratch,
                               check=True,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
                image=(scratch/'packed.uze').read_bytes()
            assert image==header+data+bytes([255])*(61440-len(data))+assets,'packrom changed cartridge metadata'

            report=verify(image,Path(source).parent)
            Path(target).write_bytes(image)
            Path(target).with_suffix('.assets.json').write_text(json.dumps(report,indent=2)+'\n')
        else:Path(target).write_bytes(header+data)
    elif action=='size':
        source,tool,profile=args
        text=subprocess.check_output([tool,'-A',source],text=True)
        sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',text,re.M)}
        flash=sizes.get('.text',0)+sizes.get('.data',0)
        sram=sum(sizes.get(k,0) for k in ('.video','.data','.bss','.noinit'))
        print(f'Application flash: {flash}/61440 bytes; static SRAM including raster: {sram}/4096 bytes; stack space: {4096-sram} bytes')
        import os
        bl5=profile=='Gauntlet' and (Path(source).parent/'.bl5-config').exists() and (Path(source).parent/'.bl5-config').read_text().strip()=='1'
        limit=65536 if os.environ.get('GAUNTLET_ALLOW_OVERSIZE')=='1' and profile=='Gauntlet' and not bl5 else 61440
        if flash>limit or sram>4096:raise ValueError('Application memory budget exceeded')
        Path(source).with_name('memory.json').write_text(json.dumps(dict(profile=profile,
            flash=flash,sram=sram,application_flash_budget=61440,flash_remaining=61440-flash,
            sram_remaining_for_stack=4096-sram),indent=2)+'\n')
    elif action=='clean':
        directory,game,*objects=args
        out=Path(directory).resolve();root=Path(__file__).resolve().parents[1]/'default'
        if out!=root and root not in out.parents:raise ValueError('Clean target outside default')
        names=[game+s for s in ('.elf','.hex','.eep','.bin','.lss','.sym','.map','.uze')]
        if game=='Gauntlet':names+=['GAUNT128.UZE','GAUNT128.assets.json']
        names+=objects+[str(Path(o).with_suffix('.d')) for o in objects]+['memory.json','.directory']
        for name in names:
            if Path(name).name!=name:raise ValueError('Unexpected clean filename')
            (out/name).unlink(missing_ok=True)
    else:raise ValueError(action)
if __name__=='__main__':main(sys.argv[1:])
