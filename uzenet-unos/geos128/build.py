"""Build only the pinned C128 executable and install a small private runtime.

Requires C/C++, autotools, flex, bison, xa65, zlib and libcap development headers.
xa65 may be unpacked with `apt-get download xa65; dpkg-deb -x ... tools` and its
usr/bin added to PATH; a system installation is not required.
"""
from pathlib import Path
import argparse,hashlib,json,os,shutil,subprocess
PIN='46b1bc4393251f838ce3dadd241c1f567d9371d1'
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--checkout',type=Path,required=True);ap.add_argument('--prefix',type=Path,required=True);ap.add_argument('--jobs',type=int,default=4)
    args=ap.parse_args();checkout=args.checkout.resolve();prefix=args.prefix.resolve()
    def run(*cmd,cwd=None):subprocess.run(list(map(str,cmd)),cwd=cwd,check=True)
    if not checkout.exists():
        run('git','clone','--depth','1','https://github.com/VICE-Team/svn-mirror.git',checkout)
        run('git','fetch','--depth','1','origin',PIN,cwd=checkout);run('git','checkout','--detach',PIN,cwd=checkout)
    run('python3',Path(__file__).with_name('prepare.py'),checkout)
    vice=checkout/'vice'
    if not (vice/'configure').exists():run('./autogen.sh',cwd=vice)
    flags=['--enable-headlessui','--disable-html-docs','--disable-pdf-docs','--disable-cpuhistory','--disable-realdevice','--disable-rs232','--disable-openmp',
        '--without-alsa','--without-pulse','--without-oss','--without-sun','--without-resid','--without-residfp','--without-libcurl','--without-libusb','--without-png']
    run('./configure','--prefix='+str(prefix),*flags,cwd=vice)
    run('make','-C','src/lib/linenoise-ng','-j'+str(args.jobs),cwd=vice)
    run('make','-C','src','-j'+str(args.jobs),'x128-program',cwd=vice)
    (prefix/'bin').mkdir(parents=True,exist_ok=True)
    run('strip','--strip-unneeded','-o',prefix/'bin/unos-geos128',vice/'src/x128')
    run('ca65',Path(__file__).with_name('input.s'),'-o',prefix/'bin/unos-input.o')
    run('ld65','-C',Path(__file__).with_name('input.cfg'),prefix/'bin/unos-input.o','-o',prefix/'bin/unos-input.bin')
    for name in ('C128','DRIVES','PRINTER'):
        dst=prefix/'share/vice'/name;dst.mkdir(parents=True,exist_ok=True)
        for p in (vice/'data'/name).iterdir():
            if p.is_file() and p.name not in ('Makefile','Makefile.am','Makefile.in'):shutil.copyfile(p,dst/p.name)
    binary=prefix/'bin/unos-geos128'
    (prefix/'build.json').write_text(json.dumps({'upstream':PIN,'configure':flags,'binary_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),'bytes':binary.stat().st_size,'guest_image_included':False},indent=2)+'\n')
    print((prefix/'build.json').read_text())
if __name__=='__main__':main()
