"""Shared deterministic UZFILES1 packaging for local and catalog ROMs."""
import hashlib,re,struct

def archive(files):
    dependency=bytearray(struct.pack('<8sHH',b'UZFILES1',len(files),0));entries=[]
    for path in files:
        assert re.fullmatch(r'[A-Z0-9_]{1,8}\.[A-Z0-9_]{1,3}',path.name)
        data=path.read_bytes()
        dependency+=struct.pack('<12sI',path.name.encode(),len(data))+data
        entries.append(dict(name=path.name,size=len(data),sha256=hashlib.sha256(data).hexdigest()))
    return dependency,entries

def bundle(original,files):
    size=struct.unpack_from('<I',original,8)[0]
    assert original[:6]==b'UZEBOX' and len(original)==512+size and size<=61440
    dependency,entries=archive(files)
    header=bytearray(original[:512]);struct.pack_into('<I',header,405,len(dependency))
    blob=header+original[512:]+b'\xff'*(61440-size)+dependency
    assert blob[512:512+size]==original[512:]
    return blob,entries


INDEXED_LIMIT=104

def asset_key(name):
    key=5381
    for c in name.encode('ascii')[:12]:key=((key*33)^c)&0xffffffff
    return key

def indexed_archive(files):
    """Build a UZFILES2 directory and cluster-aligned payloads for AVR FAT reads."""
    if not 1 <= len(files) <= INDEXED_LIMIT:
        raise ValueError('Invalid bundled asset count')
    directory = bytearray(struct.pack('<8sHH', b'UZFILES2', len(files), 0))
    entries = []
    payload = bytearray();keys=set()
    for path in files:
        if not re.fullmatch(r'[A-Z0-9_]{1,8}\.[A-Z0-9_]{1,3}', path.name):
            raise ValueError(f'Invalid bundled filename {path.name}')
        key=asset_key(path.name)
        if key in keys:raise ValueError(f'Duplicate asset name or lookup-key collision: {path.name}')
        keys.add(key)
        data = path.read_bytes()
        if not data:
            raise ValueError(f'Empty bundled asset {path.name}')
        directory += struct.pack('<12sI', path.name.encode(), len(data))
        payload += b'\xff' * (-len(payload) % 65536)
        payload += data
        entries.append(dict(name=path.name, size=len(data), sha256=hashlib.sha256(data).hexdigest()))
    directory += b'\xff' * (65536 - 61952 - len(directory))
    return directory + payload, entries
