"""Validate every exported stream, then replay it with the actual C frontend."""
import hashlib
import json
import subprocess
from export_music import OUT,decode

def expected(frames,loop,ticks):
    index=0;writes=0;checksum=0;loops=0
    for _ in range(ticks):
        if index==len(frames):index=loop;loops+=1
        for addr,value in frames[index]:
            writes+=1;checksum=((checksum*33+addr)*33+value)&65535
        index+=1
    return index,writes,checksum,loops

def test():
    manifest=json.loads((OUT/'manifest.json').read_text())
    assert not manifest['errors'] and len(manifest['tracks'])==97
    cases=[]
    for track in manifest['tracks']:
        path=OUT/track['file'];raw=path.read_bytes()
        assert hashlib.sha256(raw).hexdigest()==track['sha256']
        frames,loop=decode(raw)
        assert all(0x10<=a<=0x3F and 0<=v<=255 for f in frames for a,v in f)
        ticks=len(frames)+(len(frames)-loop)+3
        result=subprocess.check_output([str(OUT/'check_gb_frontend.exe'),str(path),str(ticks)],text=True)
        assert tuple(map(int,result.split()))==expected(frames,loop,ticks),track['name']
        cases.append(dict(id=track['id'],frames=ticks))
    report=dict(tracks=len(cases),replayed_frames=sum(c['frames'] for c in cases),
                total_bytes=manifest['total_bytes'],largest_bytes=manifest['largest_bytes'],passed=True)
    (OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':test()
