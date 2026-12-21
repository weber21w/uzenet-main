"""Replay recovered phase rules against original controller-driven captures."""
import hashlib
import json
from pathlib import Path
from air_throw_reference import AirThrow,word
from capture_missing_mechanics import ROOT,OUT

source=json.loads((ROOT/'assets/resources/combat/air-throws.json').read_text())
cases=updates=0
for name,record in source['fighters'].items():
    for folder in sorted(OUT.glob('air-'+name+'-seeded-v5-*')):
        p=folder/'frames.bin';e=folder/'eligibility.bin'
        viewport=folder/'viewport.bin';handler=folder/'handler.bin'
        if not p.exists() or not e.exists() or not viewport.exists() or not handler.exists():continue
        plan=json.loads((folder/'plan.json').read_text());period=plan['period']
        from import_air_throws import ORIGINAL_IDS
        victim_identity=ORIGINAL_IDS.index(plan.get('victim_original_id') or 0)
        raw=p.read_bytes();eligible=e.read_bytes();views=viewport.read_bytes();handlers=handler.read_bytes()
        assert len(raw)==len(plan['cases'])*period*576 and len(eligible)==len(raw)//288
        for case in range(len(plan['cases'])):
            rows=[raw[i*576:(i+1)*576] for i in range(case*period,(case+1)*period)]
            active=[i for i,r in enumerate(rows) if r[4+5]==4]
            if not active:continue
            first=active[0];initial=rows[first][4:260]
            machine=AirThrow(name,record,initial)
            # Source screen bounds are environment input. Compare the original
            # air handler and its common victim correction in those bounds.
            pc=word(initial,26)+(initial[238]-126)*65536
            snapshots=list(folder.glob(f'script-*-{pc:06x}.wram'))
            camera=word(snapshots[0].read_bytes(),0x1589)
            for t in range(first+1,active[-1]+2):
                row=rows[t];a=row[4:260];b=row[260:516]
                if eligible[(case*period+t)*2+1]:
                    index=case*period+t
                    before=handlers[index*512:index*512+256]
                    after=handlers[index*512+256:(index+1)*512]
                    # Shared world/body/camera placement surrounds the character
                    # handler. Feed its measured entry position, then compare
                    # the intrinsic handler result before those shared systems.
                    machine.x=int.from_bytes(before[8:11],'little')
                    machine.y=int.from_bytes(before[11:14],'little')
                    machine.step();updates+=1
                    assert (machine.x,machine.y)==(int.from_bytes(after[8:11],'little'),int.from_bytes(after[11:14],'little')),(folder.name,case,t,'intrinsic position',(machine.x,machine.y),after[8:14].hex())
                if machine.held and eligible[(case*period+t)*2]&2:
                    camera=int.from_bytes(views[(case*period+t)*2:(case*period+t+1)*2],'little')
                    attached=machine.attach(victim_identity,camera,a[136],b[136])
                    expected=(word(b,9),word(b,12),b[19],None)
                    assert attached[:3]==expected[:3],(folder.name,case,t,'victim',attached,expected)
                assert machine.active==(a[5]==4),(folder.name,case,t,'active',machine.phase,a[5:8].hex())
                if not machine.active:break
                assert (machine.phase,machine.pc,machine.wait,machine.flags)==(a[7],word(a,26),a[30],a[31]),(
                    folder.name,case,t,'phase/script',machine.phase,machine.pc,machine.wait,machine.flags,a[7],word(a,26),a[30],a[31])
                actual_velocity=tuple(int.from_bytes(a[i:i+2],'little',signed=True) for i in (50,52,54,56))
                assert (machine.vx,machine.vy,machine.ax,machine.ay)==actual_velocity,(folder.name,case,t,'velocity',actual_velocity,(machine.vx,machine.vy,machine.ax,machine.ay))
                if machine.held:
                    assert (machine.x>>8,machine.y>>8)==(word(a,9),word(a,12)),(folder.name,case,t,'attached position',(machine.x>>8,machine.y>>8),(word(a,9),word(a,12)))
                machine.x=int.from_bytes(a[8:11],'little')
                machine.y=int.from_bytes(a[11:14],'little')
            cases+=1
    print(name,'original phase replays passed',flush=True)
assert cases>=14,(cases,'Capture coverage incomplete')
report=dict(passed=True,cases=cases,eligible_handler_updates=updates,
            original_animations_physics_and_attachment_tables=True,
            video_fields_without_original_actor_updates_excluded=True,
            source_resource_sha256=hashlib.sha256((ROOT/'assets/resources/combat/air-throws.json').read_bytes()).hexdigest())
(ROOT/'build/missing-mechanics/air-throw-reference-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
