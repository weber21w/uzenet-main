"""Give each emulator SD root one exact UZE without duplicating its payload."""
import hashlib,os,shutil,tempfile
from pathlib import Path

def install_rom(source,destination,pool):
    source=Path(source);destination=Path(destination);pool=Path(pool);pool.mkdir(parents=True,exist_ok=True)
    blob=source.read_bytes();digest=hashlib.sha256(blob).hexdigest();stored=pool/(digest+'.UZE')
    if not stored.exists():
        temporary=None
        try:
            with tempfile.NamedTemporaryFile(dir=pool,delete=False) as f:
                temporary=Path(f.name);f.write(blob)
            try:os.link(temporary,stored)
            except FileExistsError:pass
        finally:
            if temporary is not None:temporary.unlink(missing_ok=True)
    assert stored.read_bytes()==blob,'Hash-named emulator ROM changed'
    if destination.exists() and os.path.samefile(stored,destination):return
    destination.unlink(missing_ok=True)
    try:os.link(stored,destination)
    except OSError:shutil.copy2(stored,destination)
    assert destination.stat().st_size==len(blob)
