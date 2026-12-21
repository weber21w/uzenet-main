"""Read-only OFS inventory/extraction of the user-supplied Amiga reference disk."""
from pathlib import Path
import argparse,hashlib,json,struct

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('image',type=Path)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args();data=a.image.read_bytes();out=a.output.resolve();out.mkdir(parents=True,exist_ok=True)
assert len(data)==901120 and data[:4]==b'DOS\0', 'Expected an 880 KiB OFS image'
seen=set();files=[];directories=0

def block(n):
    assert 0<n<1760
    raw=data[n*512:(n+1)*512];words=struct.unpack('>128I',raw)
    assert sum(words)&0xffffffff==0, ('Block checksum',n)
    return raw,words

def walk(n,path=()):
    global directories
    while n:
        assert n not in seen, ('Directory cycle or duplicate block',n)
        seen.add(n);raw,w=block(n)
        name=raw[433:433+raw[432]].decode('latin1')
        assert name and name not in ('.','..') and '/' not in name and '\\' not in name
        if w[-1]==0xfffffffd:
            body=bytearray();at=w[4];chain=set()
            while at:
                assert at not in chain
                chain.add(at);b,v=block(at)
                assert v[0]==8 and v[1]==n and v[3]<=488 and v[2]==len(chain)
                body+=b[24:24+v[3]];at=v[4]
            assert len(body)==w[81]
            dest=out/'extracted'/Path(*path,name)
            assert dest.resolve().is_relative_to(out)
            dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(body)
            files.append(dict(path='/'.join((*path,name)),size=len(body),sha256=hashlib.sha256(body).hexdigest(),header=n))
        else:
            assert w[-1]==2
            directories+=1
            for ptr in w[6:78]:walk(ptr,(*path,name))
        n=w[-4]

raw,root=block(880)
assert root[0]==2 and root[-1]==1
for n in root[6:78]:walk(n)
checksum=0
for word in struct.unpack('>256I',data[:1024]):
    checksum+=word;checksum=(checksum&0xffffffff)+(checksum>>32)
assert checksum==0xffffffff, 'Bootblock checksum'
report=dict(image=str(a.image.resolve()),sha256=hashlib.sha256(data).hexdigest(),bytes=len(data),format='Amiga OFS DOS0',
    volume=raw[433:433+raw[432]].decode('latin1'),files=files,directories=directories,checksums_verified=True,
    startup_sequence=(out/'extracted/s/startup-sequence').read_text())
(out/'disk.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='files'},indent=2))
