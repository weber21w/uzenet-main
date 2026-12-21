"""Recover original air-throw scripts, victim attachment tables and physics.

The reference stores original units. Runtime conversion is a separate step.
"""
import hashlib
import json
from pathlib import Path
import struct
from capture_missing_mechanics import ROOT,OUT
from export_special_impacts import impact
from original_mechanics_art import retain_poses

ORIGINAL_IDS=[0,1,11,3,4,17,7,12,10,8,2,16,15,5,6,13,9,14]
SOURCES={'ken':('air-ken-code',0),'charlie':('air-charlie-code',0),
         'chun-li':('air-chun-li-code26',0),'guy':('air-guy-code',0),
         'm-bison':('air-m-bison-code26',0)}
word=lambda b,p:int.from_bytes(b[p:p+2],'little')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    rom=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
    result=dict(schema=1,source_rom_sha256=hashlib.sha256(rom).hexdigest(),
                acquisition_table_offset=0x1fa522,common_acquisition_PC=0xc10699,
                minimum_height=48,Chun_Li_descending_minimum_height=32,weight_by_port_identity=[rom[0x1fa0e3+i] for i in ORIGINAL_IDS],fighters={})
    for name,(folder_name,case) in SOURCES.items():
        folder=OUT/folder_name;raw=(folder/'frames.bin').read_bytes()
        rows=[raw[i*576:(i+1)*576] for i in range(case*600,(case+1)*600)]
        first=next(i for i,r in enumerate(rows) if r[4+5]==4)
        end=next(i for i in range(first+1,600) if rows[i][4+5]!=4)
        a=rows[first][4:260];identity=a[162];bank=(a[238]-126)*65536
        # All animation and attachment directories are loaded in this fighter's
        # original WRAM bank, including the per-victim attachment rows.
        snapshots=list(folder.glob('script-*.wram'))
        first_script=word(a,26)+bank
        image=next(p for p in snapshots if p.name.endswith(f'-{first_script:06x}.wram'))
        ram=image.read_bytes();base=word(a,246)
        descriptor_base=base+word(rom,0x1f9f92+identity*2)
        roots={str(a[7]):word(a,26)}
        prior_phase=a[7]
        for row in rows[first+1:end]:
            actor=row[4:260]
            if actor[7]!=prior_phase:
                roots[str(actor[7])]=word(actor,26);prior_phase=actor[7]
        # Descending Chun-Li can land before the release cue and enter the
        # original grounded branch. Keep each observed phase entry script.
        for source_folder in OUT.glob('air-'+name+'*'):
            p=source_folder/'frames.bin'
            if not p.exists():continue
            captured=p.read_bytes()
            for offset in range(0,len(captured)-575,576):
                actor=captured[offset+4:offset+260]
                if actor[5]==4:roots.setdefault(str(actor[7]),word(actor,26))
        directory=word(a,248)+word(rom,0x1f9fe6+identity*2)
        nodes={}
        def visit(pc):
            if str(pc) in nodes:return
            duration,flags,pose,descriptor=ram[bank+pc:bank+pc+4]
            desc=ram[bank+descriptor_base+descriptor*16:bank+descriptor_base+descriptor*16+16]
            assert len(desc)==16,(name,pc,descriptor)
            boxes=[];attack=bytes(28)
            for slot in range(4):
                at=bank+word(a,214+slot*2)+desc[slot]*(28 if slot==3 else 4)
                box=list(struct.unpack_from('<bbbB',ram,at)) if desc[slot] else [0]*4
                if slot==3 and desc[3]:attack=ram[at:at+28]
                boxes.append(box)
            if not a[19]&64:
                for box in boxes:box[0]=-box[0]
            values=impact(attack) if desc[3] else [0]*13
            combat=b''.join(struct.pack('<bbbB',*box) for box in boxes)+bytes(
                [sum(1<<i for i in range(4) if desc[i])]+values[:8]+[values[12]]+values[8:12]+[desc[11]])
            attachments=[]
            for victim in ORIGINAL_IDS:
                table=word(a,248)+word(ram,bank+directory+victim*2)
                at=bank+table+desc[8]*4
                attachments.append(list(ram[at:at+4]))
            nxt=base+word(ram,bank+pc+4) if flags&128 else pc+4
            nodes[str(pc)]=dict(duration=duration,flags=flags,original_pose=pose,
                descriptor=descriptor,combat=combat.hex(),attachments=attachments,next=nxt)
            if nxt!=pc:visit(nxt)
        for pc in roots.values():visit(pc)
        mapping=retain_poses(name,{n['original_pose'] for n in nodes.values()},
                            [folder,*sorted(OUT.glob('air-'+name+'-*')),OUT/('air-'+name)])
        for n in nodes.values():n['pose']=mapping[n['original_pose']]
        # Jump-entry reconstruction is checked at every eligible original step.
        jump_folder=OUT/('jumps-'+name);jraw=(jump_folder/'frames.bin').read_bytes();jumps=[]
        for direction in range(3):
            records=[]
            for t in range(174,270):
                b=jraw[(direction*320+t)*576+4:(direction*320+t)*576+260]
                if b[6]!=6 and records:break
                height=word(b,76)*256-int.from_bytes(b[11:14],'little')
                records.append([height,*struct.unpack_from('<hhhh',b,50)])
            start=next(i for i,r in enumerate(records) if r[0]>0)
            vx,vy,ax,ay=records[start][1:]
            init=[start,records[start][0],vx-ax,vy-ay,ax,ay]
            jumps.append(dict(initializer=init,vectors=records))
        changes=[];last=144
        for t in range(first,end):
            hp=word(rows[t][260:516],62)
            if hp!=last:changes.append([t-first,last-hp]);last=hp
        assert len(changes)==1,(name,changes)
        released=next(t for t in range(first,end) if rows[t][260+5]!=6)
        b=rows[released][260:516];launch=b[69]&63
        launch_values=list(struct.unpack_from('<hhhh',rom,0x1fa8bc+launch*8))
        # Store axes in source table order VX,AX,VY,AY. The engine updates the
        # victim later in that source field, so its captured VY is one AY on.
        result['fighters'][name]=dict(original_id=identity,acquisition=list(struct.unpack_from('<bBbB',rom,0x1fa522+identity*4)),
            roots=roots,nodes=nodes,jumps=jumps,source_first=first,source_last=end-1,initial_camera=word(ram,0x1589),
            damage=changes[0][1],damage_update=changes[0][0],release_update=released-first,
            launch=launch,launch_velocity=launch_values,
            heavy_launch_velocity=list(struct.unpack_from('<hhhh',rom,0x1faa0c+launch*8)),
            softened_launch_velocity=list(struct.unpack_from('<hhhh',rom,0x1fa8bc+6*8)),
            softened_heavy_launch_velocity=list(struct.unpack_from('<hhhh',rom,0x1faa0c+6*8)),
            grounded_fallback_damage=rom[0x1fa0f8+15*32+16] if name=='chun-li' else None,
            source_sha256={str(p.relative_to(ROOT)):sha(p) for p in [folder/'frames.bin',image,jump_folder/'frames.bin']})
        print(name,len(nodes),'original script nodes',len(jumps),'jump vectors',flush=True)
    (ROOT/'assets/resources/combat/air-throws.json').write_text(json.dumps(result,indent=2)+'\n')

if __name__=='__main__':main()
