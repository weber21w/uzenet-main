"""Compare packed old/new presentation poses and holds, including loop edges."""
import hashlib,json,os,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=Path(os.environ['SFA2_NET_TEST_OUT']);B=R/'build/voice-audit16-release'
def bank(path):
    m=json.loads((path/'assets.json').read_text());data=(path/'WALK.DAT').read_bytes()
    return data[m['presentation_offset']:m['presentation_offset']+m['presentation_bytes']]
old,new=bank(B),bank(O)
def run(data,sequence,width):
    cursor=struct.unpack_from('<H',data,sequence*2)[0];wait=0;pose=None;active=True;events=[];trace=[]
    def enter(cursor,tick):
        duration,pose,next_id=struct.unpack_from('<BHH',data,72+cursor*width)
        if width==6 and data[72+cursor*width+5]!=255:events.append((tick,data[72+cursor*width+5],pose))
        return duration,pose,next_id
    wait,pose,cursor=enter(cursor,0)
    for tick in range(1200):
        trace.append(pose if active else None)
        if active:
            wait=(wait-1)&255
            if not wait:
                if cursor==65535:active=False
                else:wait,pose,cursor=enter(cursor,tick+1)
    return trace,events
for sequence in range(36):
    a,_=run(old,sequence,5);b,events=run(new,sequence,6)
    assert a==b,sequence
    assert len(events)==1,(sequence,events)
    if sequence==15*2:assert events[0][0:2]==(21,10)
    elif sequence==13*2:assert events[0][0:2]==(62,10)
    else:assert events[0][0:2]==(0,10+sequence%2),(sequence,events)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(passed=True,sequences=36,matched_pose_ticks=36*1200,voice_events=36,
    code_sha256=sha(O/'SFA2-walk.bin'),rom_sha256=sha(O/'SFA2.uze'),
    reference_rom_sha256=sha(B/'SFA2.uze'),presentation_header_sha256=sha(R/'fifo_display/presentation.h'),
    voice_cue_source_sha256=sha(R/'assets/presentation-voices.json'))
(O/'presentation-timeline-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS: 43,200 packed presentation poses/holds match Build 16; each intro/victory emits one voice event.')
