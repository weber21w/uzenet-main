"""Select and fingerprint the current local CUEX core for native checks."""
from pathlib import Path
import hashlib,os

CURRENT = Path('C:/cuzebox-dev-green-led/cuzebox-ex-main' if os.name=='nt' else '/mnt/c/cuzebox-dev-green-led/cuzebox-ex-main')

def select():
    source=Path(os.environ.get('CUZEBOX_SOURCE') or CURRENT).resolve()
    if not (source/'cu_avr.c').is_file():
        raise RuntimeError('CUEX source is missing: '+str(source))
    if source != CURRENT.resolve() and os.environ.get('CUZEBOX_ALLOW_SNAPSHOT')!='1':
        raise RuntimeError('Native checks require the current CUEX checkout at '+str(CURRENT)+'. Set CUZEBOX_ALLOW_SNAPSHOT=1 only when intentionally reproducing a historical snapshot.')
    return source

def fingerprint(source,names):
    files=sorted(set(names)|{p.name for p in source.glob('*.h')})
    return {'source_path':str(source),'current_checkout':str(CURRENT.resolve()),
            'uses_current_checkout':source==CURRENT.resolve(),
            'source_sha256':{name:hashlib.sha256((source/name).read_bytes()).hexdigest() for name in files}}

def unchanged(source,record):
    for name,expected in record['source_sha256'].items():
        if hashlib.sha256((source/name).read_bytes()).hexdigest()!=expected:
            raise RuntimeError('CUEX source changed while a check was running: '+name)
