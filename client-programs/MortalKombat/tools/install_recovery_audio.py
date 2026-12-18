"""Install the recorded secondary Raiden sweep sound without changing poses."""
import json
from pathlib import Path
from capture_reference import EXPECTED

def generate(out):
 out=Path(out);m=json.loads((out/'assets.json').read_text())
 reference=json.loads((out/'sweep-recovery-reference.json').read_text());assert reference['source_sha256']==EXPECTED
 case=reference['cases'][4];assert case['fighter']=='raiden'
 event=next(e for e in case['events'] if e['sound']==71)
 field=event['field']-case['contact'];assert field==17 and event['bank']>>9==71
 layout=json.loads((out/'sweep-recovery-layout.json').read_text())
 address=layout['tables']['addresses'][4][3]+32+field
 cues=json.loads((out/'audio-cues.json').read_text());clip=next(c for c in cues['clips'] if c['native_id']==71)
 assert clip['runtime_id']==64 and clip['source_kind']=='native-pcm'
 data=bytearray((out/'MK.DAT').read_bytes());before=data[address];after=(before&15)|((clip['runtime_id']-57)<<4)
 record=dict(source_sha256=EXPECTED,fighter=4,mode=3,field=field,native_id=71,runtime_id=64,address=address,old=before&15,new=after)
 if m.get('native_recovery_audio'):
  assert m['native_recovery_audio']==record and before==after,'Recovery sound installation changed'
  return
 assert before>>4==0,'An existing recovery sound would be overwritten'
 data[address]=after;m['native_recovery_audio']=record
 (out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2))
 print('Installed source recovery sound 71 at contact +17')

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
