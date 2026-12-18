"""Stage immutable emulator fixtures without duplicating the large ROM image."""
from pathlib import Path
import shutil

def copy_fixture(source,destination):
    source=Path(source);destination=Path(destination)
    if source.name=='MORTALK1.UZE':
        assert source.resolve()!=destination.resolve()
        destination.unlink(missing_ok=True)
        destination.hardlink_to(source)
        return str(destination)
    if source.suffix.lower()=='.exe':
        import os
        if os.name!='nt':
            from project_paths import EMULATOR
            source=EMULATOR
            if not source.is_file() or source.read_bytes()[:4]!=b'\x7fELF':
                raise RuntimeError('Set MK_EMULATOR to the native Linux CUzeBox executable')
    return shutil.copy2(source,destination)

def startup_info():
    """Hide fixture windows on Windows; Linux Popen requires None."""
    import os,subprocess
    if os.name!='nt':return None
    info=subprocess.STARTUPINFO();info.dwFlags|=subprocess.STARTF_USESHOWWINDOW;info.wShowWindow=0
    return info
