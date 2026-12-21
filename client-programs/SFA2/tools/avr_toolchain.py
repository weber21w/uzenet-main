"""Resolve the AVR 7.3 compiler used by the size-constrained rollback build."""
import hashlib,os,subprocess,tarfile,urllib.request
from pathlib import Path
URL='https://downloads.arduino.cc/tools/avr-gcc-7.3.0-atmel3.6.1-arduino7-x86_64-pc-linux-gnu.tar.bz2'
SHA256='bd8c37f6952a2130ac9ee32c53f6a660feb79bee8353c8e289eb60fdcefed91e'
def directory(root):
    if os.environ.get('AVR_BIN'):return os.environ['AVR_BIN']
    if os.name=='nt':
        path=Path.home()/'AppData/Local/Arduino15/packages/arduino/tools/avr-gcc/7.3.0-atmel3.6.1-arduino7/bin'
        if not (path/'avr-gcc.exe').is_file():
            raise SystemExit('Install Arduino AVR GCC 7.3.0 or set AVR_BIN to its bin directory.')
        return path
    path=Path(root)/'build/toolchains/avr/bin'
    if (path/'avr-gcc').is_file():return path
    # A native pinned installation needs no download. Older AVR GCC emits a
    # ROM over the 60 KiB limit, so do not silently fall back to it.
    system=Path('/usr/bin/avr-gcc')
    if system.exists() and subprocess.check_output([str(system),'-dumpversion'],text=True).strip()=='7.3.0':return system.parent
    target=path.parent.parent;target.mkdir(parents=True,exist_ok=True)
    archive=target/'avr-gcc-7.3.tar.bz2'
    print('Installing pinned AVR GCC 7.3 (38 MB) under build/toolchains.',flush=True)
    urllib.request.urlretrieve(URL,archive)
    if hashlib.sha256(archive.read_bytes()).hexdigest()!=SHA256:
        raise RuntimeError('AVR toolchain archive checksum mismatch')
    base=target.resolve()
    with tarfile.open(archive) as tar:
        for member in tar.getmembers():
            dest=(base/member.name).resolve()
            if base not in dest.parents:raise RuntimeError('Unsafe toolchain archive path')
            if member.issym() or member.islnk():
                link=((dest.parent if member.issym() else base)/member.linkname).resolve()
                if base not in link.parents:raise RuntimeError('Unsafe toolchain archive link')
        tar.extractall(base)
    archive.unlink()
    assert (path/'avr-gcc').is_file()
    return path
