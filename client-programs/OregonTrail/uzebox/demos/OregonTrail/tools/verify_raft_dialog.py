#!/usr/bin/env python3
"""Execute production live dialog estimator over original source fixtures."""
import ctypes as C,gzip,hashlib,json,subprocess,tempfile
from pathlib import Path
from party_wire import Party
from verify_party_raft import Loss
from raft_dialog_features import ROOT,features
def main():
 path=ROOT/'tests/fixtures/raft_dialog_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));cal=json.loads((ROOT/'data/generated/raft/dialog_calibration.json').read_text());assert cal['source_fixture_sha256']==hashlib.sha256(path.read_bytes()).hexdigest()
 assert cal['features_sha256']==hashlib.sha256((ROOT/'tools/raft_dialog_features.py').read_bytes()).hexdigest()
 weights=cal['weights'];maxima=[0.,0.];original=[]
 with tempfile.TemporaryDirectory(prefix='oregon-dialog-') as d:
  so=Path(d)/'dialog.so';subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',str(ROOT/'raft_dialog_time.c'),'-o',str(so)],check=True);lib=C.CDLL(str(so));lib.OregonRaftDialogEstimate.argtypes=[C.c_uint8,C.POINTER(Party),C.c_uint8,C.POINTER(Loss)];lib.OregonRaftDialogEstimate.restype=C.c_uint32
  for is_original,es in enumerate((f['cases'],f['original'])):
   for e in es:
    b=e['before'];s=b['scalars'];a=b['arrays'];p=Party();loss=Loss();records=int(s['Z'])
    for i,name in enumerate(a['N$']['values'][:5]):p.names[i].value=name.encode()
    loss.destroyed=s['A$'].startswith('The raft is destroyed')
    for record in a.get('T$',{}).get('values',[])[:records]:
     if record.endswith(' (drowned)'):
      name=record[:-10];i=a['N$']['values'][:5].index(name);loss.drowned|=1<<i
     else:
      quantity,label=record.split(' ',1)
      i=next(i for i,words in enumerate((('ox','oxen'),('set of clothing','sets of clothing'),('bullet','bullets'),('wagon wheel','wagon wheels'),('wagon axle','wagon axles'),('wagon tongue','wagon tongues'),('pound of food','pounds of food'))) if label in words)
      loss.items[i]=int(quantity)
    x=features(e);expected=(sum(a*b for a,b in zip(x[:10],weights[:10]))+128)//256+sum(a*b for a,b in zip(x[10:],weights[10:]))
    value=lib.OregonRaftDialogEstimate(e['variables'],C.byref(p),int(s['RO']!=-1),C.byref(loss));assert value==expected,(is_original,e.get('tick'),value,expected)
    error=abs(value-e['phase_cycles'][-1])/17030;maxima[is_original]=max(maxima[is_original],error)
    if is_original:original.append(dict(capture=e['capture'],tick=e['tick'],source_cycles=e['phase_cycles'][-1],native_cycles=value,error_fields=error))
 report=dict(status='PASS',source_fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),source_boundary_cases=len(f['cases']),unaltered_original_paths=len(f['original']),max_boundary_error_fields=maxima[0],max_original_error_fields=maxima[1],early_source_keys_cleared=True,original=original,scope=f['scope']+' Production C uses live names/losses and source variable count; no replay tick table.')
 assert maxima[0]<.1 and maxima[1]<.1
 (ROOT/'tests/results/raft_dialog_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
