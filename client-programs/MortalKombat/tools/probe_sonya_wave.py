"""Real Sonya square-wave inputs, including a controller-driven jumping target.

Forward, then hold Back continuously while pressing either punch. Releasing
and repressing Back inserts another Back into the native direction history.
Only initial roots and health are WRAM setup; target jumps use actual inputs.
"""
import argparse
import ctypes as C
import json
import hashlib
import struct
from pathlib import Path
from capture_reference import capture, EXPECTED

R=Path(__file__).resolve().parents[1];O=R/'build/actors'
parser=argparse.ArgumentParser();parser.add_argument('--quick',action='store_true');parser.add_argument('--art-only',action='store_true');args=parser.parse_args()
cases=[]
tag='native-sonya-wave'+('-art' if args.art_only else '-quick' if args.quick or args.art_only else '')
def experiment(core,advance,saved,device):
    core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p
    mem=core.retro_get_memory_data(2)
    def word(a): return int.from_bytes(C.string_at(mem+a,2),'little')
    def put(a,v): C.memmove(mem+a,struct.pack('<H',v&65535),2)
    for _ in range(180): advance([])
    base=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(base,len(base))
    for face in ((0,) if args.quick or args.art_only else (0,1)):
      for phase in ((0,) if args.quick or args.art_only else range(3)):
       for hp in ((120,) if args.quick or args.art_only else (1,120)):
        for gap in ((140,) if args.art_only else (80,140)):
         for jump in ((None,28) if args.art_only else (None,24,28,32,36)):
          assert core.retro_unserialize(base,len(base))
          for port in (0,1): core.retro_set_controller_port_device(port,device)
          for a,v in ((0xcab6,120),(0xcbb6,hp),(0xcb48,442+gap if face else 442),
                      (0xcb4a,0),(0xcc48,442 if face else 442+gap),(0xcc4a,0)): put(a,v)
          trace=[];frames=[];folder=tag+('-miss' if jump is None else '-hit') if args.art_only else None
          if folder: (R/'build'/folder).mkdir(exist_ok=True)
          forward=6 if face else 7;back=7 if face else 6
          for t in range(150):
            local=t-phase
            keys=[forward] if 12<=local<17 else [back] if 18<=local<28 else []
            if 24<=local<28: keys.append(10)
            target=[4] if jump is not None and jump<=local<jump+3 else []
            image=advance(keys,target)
            if folder and 20<=t<=115:
                raw=C.create_string_buffer(core.retro_serialize_size());assert core.retro_serialize(raw,len(raw))
                off=16+65536+8192+1+4+16;vdp=raw.raw[off:off+66848];dest=R/'build'/folder
                (dest/f'{t:06}.vdp').write_bytes(vdp);(dest/f'{t:06}.wram').write_bytes(raw.raw[16:65552])
                image.save(dest/f'{t:06}.png')
                frames.append(dict(field=t,vdp_sha256=hashlib.sha256(vdp).hexdigest()))
            sp=word(0xca94)
            trace.append(dict(field=t,hp=word(0xcbb6),pending=word(0xcbb8),lethal=word(0xab28),
                              x=word(0xcb48),xf=word(0xcb4a),y=word(0xcb4c),yf=word(0xcb4e),
                              floor_y=word(0xcafe),camera_y=word(0xab9e),pose=word(0xcaf6),dispatch=word(0xcab4),action=word(0xcafc),
                              pc=word(sp+60)*65536+word(sp+62),wait=word(sp+2),
                              target_x=word(0xcc48),target_y=word(0xcc4c),target_pose=word(0xcbf6),
                              target_action=word(0xcbfc),camera=word(0xab9a),video=word(0x8892)))
          active=next((q['field'] for q in trace if q['dispatch']==0xb770 and q['pose']==0x978),None)
          assert active is not None,(face,phase,hp,gap,jump,'wave command rejected')
          ready=next((q['field'] for q in trace[active+1:] if q['dispatch']==0xb7ac),None)
          contact=next((q['field'] for q in trace if q['pending'] or q['hp']<hp),None)
          damage=hp-min(q['hp'] for q in trace)
          c=dict(facing=face,phase=phase,initial_hp=hp,gap=gap,target_jump=jump,
                 active=active,ready=ready,contact=contact,damage=damage,folder=folder,frames=frames,trace=trace)
          cases.append(c);print(face,phase,hp,gap,jump,'active',active,'contact',contact,'damage',damage,'ready',ready,flush=True)

capture(end=0,start=0 if args.art_only else 999999,output=tag,resume=R/'build/strikes-sonya/final.state',six_button=True,experiment=experiment)
(O/(tag+'-reference.json')).write_text(json.dumps(dict(source_sha256=EXPECTED,method=__doc__,
    provenance=json.loads((R/'build'/tag/'capture.json').read_text()),cases=cases),indent=2))
