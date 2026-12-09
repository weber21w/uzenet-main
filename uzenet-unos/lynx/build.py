"""Build pinned Lynx with direct UNOS TEXT output and HTTPS."""
from pathlib import Path
import argparse,hashlib,shutil,subprocess
from prepare import PIN,prepare

def run(*args,**kw):subprocess.run(list(map(str,args)),check=True,**kw)
def build(source,out,archive):
    source=source.resolve();out=out.resolve()
    if archive and hashlib.sha256(archive.read_bytes()).hexdigest()!=PIN:raise ValueError('Lynx release checksum mismatch')
    prepare(source)
    # Upstream's dependency list does not know about our new include.
    (source/'src/LYCurses.c').touch()
    here=Path(__file__).resolve().parent
    run('cc','-O2','-Wall','-Wextra','-Werror','-c',here/'network.c','-o',source/'unos_network.o')
    flags='-Wl,--wrap=connect '+str(source/'unos_network.o')
    run('./configure','--with-screen=ncurses','--with-ssl','--disable-nls','--disable-color-style',
        '--disable-persistent-cookies','--disable-prettysrc','--disable-news','--disable-gopher',
        '--disable-idna','--with-zlib',cwd=source)
    run('make','-j2','LDFLAGS='+flags,cwd=source)
    (out/'bin').mkdir(parents=True,exist_ok=True);(out/'share').mkdir(exist_ok=True)
    shutil.copyfile(source/'lynx',out/'bin/unos-lynx');run('strip',out/'bin/unos-lynx')
    (out/'bin/unos-lynx').chmod(0o755)
    shutil.copyfile(source/'COPYING',out/'share/COPYING')
    print('Built',out/'bin/unos-lynx')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--source',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True);p.add_argument('--archive',type=Path)
    a=p.parse_args();build(a.source,a.output,a.archive)
