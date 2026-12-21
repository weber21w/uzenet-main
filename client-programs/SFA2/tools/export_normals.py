"""Recover all six normals in four postures, including live boxes and anchors."""
import hashlib,json,struct,csv
from collections import Counter,defaultdict
from pathlib import Path
import numpy as np
from PIL import Image
from graphics import sprite_canvas
from recover_combat import fighter,sequence,word,ROM

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/recovered-combat'
def image_key(a):
    mask=a[:,:,3]>0
    return (a.shape,hashlib.sha256(mask.tobytes()+a[mask,:3].tobytes()).hexdigest())
def geometry(ram,base,index):
    record=ram[base+index*16:base+(index+1)*16]
    boxes=[]
    for slot in range(4):
        n=record[slot]
        p=word(ram,0x7d6+slot*2)+n*(28 if slot==3 else 4)
        boxes.append(list(struct.unpack('bbbB',ram[p:p+4])) if n else [0,0,0,0])
    return dict(boxes=boxes,mask=sum(1<<i for i,n in enumerate(record[:4]) if n),raw=record.hex())

def supplement_ken():
    # The old library missed this heavy-kick recovery pose. Keep existing IDs
    # stable; append it instead of renumbering every gameplay descriptor.
    source=ROOT/'build/reference-timing/normals-ken/002878'
    meta=json.loads(source.with_suffix('.json').read_text())
    assert meta['draw_origins'][0][2]==94
    im=sprite_canvas(source,{6});bbox=im.getbbox();im=im.crop(bbox)
    folder=ROOT/'build/extracted/ken';path=folder/'pose-077.png'
    records=json.loads((folder/'poses.json').read_text())
    if len(records)==77:
        im.save(path)
        records.append(dict(id=77,frame=2878,scenario=5,width=im.width,height=im.height,
                            x=bbox[0],y=bbox[1],source_capture=str(source),source_original_pose=94,
                            opaque=int((np.array(im)[:,:,3]>0).sum()),raw_bytes=(im.width*im.height+1)//2))
        (folder/'poses.json').write_text(json.dumps(records,indent=2)+'\n')
    else:
        assert records[77]['source_original_pose']==94
        assert image_key(np.array(im))==image_key(np.array(Image.open(path).convert('RGBA')))

def main():
    supplement_ken()
    report={'fighters':{},'passed':False}; all_moves=[];all_entries=[];all_shapes=[];vectors=[];anchors={}
    for char,name in enumerate(('ryu','ken')):
        folder=ROOT/f'build/reference-timing/normals-{name}'
        library=defaultdict(list)
        for path in (ROOT/f'build/extracted/{name}').glob('pose-*.png'):
            library[image_key(np.array(Image.open(path).convert('RGBA')))].append(int(path.stem[-3:]))
        candidates=defaultdict(Counter); examples={};scenarios=[];shapes={};unmatched=Counter()
        for phase in range(24):
            rows=[];prior=None
            for age in range(70):
                p=folder/f'{2400+phase*90+age:06}'
                ram=p.with_suffix('.wram').read_bytes();f=fighter(ram,0x700)
                meta=json.loads(p.with_suffix('.json').read_text());origin=meta['draw_origins'][0]
                if age>=11 and origin[2]==prior and origin[3]==64:
                    im=sprite_canvas(p,{6});bbox=im.getbbox()
                    if bbox:
                        a=np.array(im.crop(bbox));matches=library.get(image_key(a),[])
                        if matches:
                            value=(matches[0],bbox[0]-origin[0],bbox[1]-origin[1])
                            candidates[origin[2]][value]+=1;examples[(origin[2],value)]=int(p.name)
                        else:unmatched[origin[2]]+=1
                prior=origin[2];rows.append(f)
            first=rows[11]
            assert first['state'][2]==(6 if phase>=12 else 10),(name,phase,first['state'])
            ram=(folder/f'{2400+phase*90+11:06}.wram').read_bytes()
            base=word(ram,0x7f6)+word(ROM,0x1f9f92+char*2)
            entries=sequence(ram,first['animation'],base)
            assert entries[-1]['duration']==255 and all(not e['flags']&128 for e in entries[:-1])
            for e in entries:shapes[e['descriptor_index']]=geometry(ram,base,e['descriptor_index'])
            for index in (1,2,3):shapes[index]=geometry(ram,base,index)
            scenarios.append(dict(id=phase,entries=entries,frames=rows))
        needed={e['pose'] for s in scenarios for e in s['entries']}
        missing=sorted(needed-candidates.keys())
        print(name,'missing poses',missing,'unmatched',dict(unmatched),flush=True)
        mapping={}
        for pose in sorted(needed-candidates.keys()):mapping[pose]=None
        for pose in sorted(needed & candidates.keys()):
            value,count=candidates[pose].most_common(1)[0]
            mapping[pose]=dict(library_pose=value[0],dx=value[1],dy=value[2],observations=count,
                               frame=examples[(pose,value)],alternatives=[list(v)+[n] for v,n in candidates[pose].most_common()])
        report['fighters'][name]=dict(mapping=mapping,missing=missing,scenarios=scenarios,shapes=shapes)
    (OUT/'normals-recovery.json').write_text(json.dumps(report,indent=2)+'\n')
    assert all(not v['missing'] for v in report['fighters'].values()),'Unmapped graphics; inspect before importing'
    shape_ids={};neutral=[];checked=0
    def shape_id(shape):
        key=tuple([shape['mask']]+[n for b in shape['boxes'] for n in b])
        if key not in shape_ids:
            shape_ids[key]=len(all_shapes);all_shapes.append(shape)
        return shape_ids[key]
    for char,(name,c) in enumerate(report['fighters'].items()):
        neutral.append([shape_id(c['shapes'][i]) for i in (1,2,3)])
        for pose,m in c['mapping'].items():
            key=f'{name}/{m["library_pose"]}'
            value=dict(dx=m['dx'],dy=m['dy'])
            assert key not in anchors or anchors[key]==value
            anchors[key]=value
        for s in c['scenarios']:
            total=sum(e['duration'] for e in s['entries'][:-1]);assert total<254
            all_moves.append((len(all_entries),len(s['entries']),total))
            for e in s['entries']:
                all_entries.append((e['duration'],e['flags'],c['mapping'][e['pose']]['library_pose'],shape_id(c['shapes'][e['descriptor_index']])))
        # Validate the actual stable state presented to collision, not a mid-
        # interpreter video snapshot whose descriptor pointer can be temporary.
        for row in csv.reader((ROOT/f'build/reference-timing/normals-{name}/normal-dispatch.csv').open()):
            tick,state,sub,ptr,timer,flags,desc,pause=map(int,row[:8]);phase=(tick-2400)//90
            if not 0<=phase<24:continue
            entries=c['scenarios'][phase]['entries']
            index=next((i for i,e in enumerate(entries) if e['address']==ptr),None)
            if index is None:continue
            e=entries[index]
            assert row[9]==c['shapes'][e['descriptor_index']]['raw'],(name,phase,tick)
            assert bytes.fromhex(row[8])==bytes(e[k] for k in ('duration','flags','pose','descriptor_index'))
            age=1+sum(v['duration'] for v in entries[:index])+e['duration']-timer
            assert 1<=age<255
            vectors.append((char,phase,age,c['mapping'][e['pose']]['library_pose'],shape_id(c['shapes'][e['descriptor_index']]),flags))
            checked+=1
    assert len(all_shapes)<256
    header=['/* Generated from the supplied ROM by tools/export_normals.py. */',
            '#ifndef SFA2_NORMALS_DATA_H','#define SFA2_NORMALS_DATA_H',
            '#include "original_rules.h"',
            '#ifdef __AVR__','#include <avr/pgmspace.h>','#define NORMAL_STORAGE PROGMEM',
            '#else','#define NORMAL_STORAGE','#endif',
            'typedef struct {uint16_t first;uint8_t count,total;} NormalMove;',
            'typedef struct {OriginalBox boxes[4];uint8_t mask;} NormalShape;',
            'static const NormalMove normal_moves[48] NORMAL_STORAGE={']
    header += ['{'+','.join(map(str,v))+'},' for v in all_moves]
    header += ['};','static const OriginalNormalEntry normal_entries[] NORMAL_STORAGE={']
    header += ['{'+','.join(map(str,v))+'},' for v in all_entries]
    header += ['};','static const NormalShape normal_shapes[] NORMAL_STORAGE={']
    header += ['{{'+','.join('{'+','.join(map(str,b))+'}' for b in s['boxes'])+'},'+str(s['mask'])+'},' for s in all_shapes]
    header += ['};','static const uint8_t normal_neutral[2][3] NORMAL_STORAGE={'+','.join('{'+','.join(map(str,v))+'}' for v in neutral)+'};','#endif','']
    (ROOT/'fifo_display/normals_data.h').write_text('\n'.join(header))
    (OUT/'normals-vectors.txt').write_text(''.join(' '.join(map(str,v))+'\n' for v in vectors))
    (OUT/'normal-anchors.json').write_text(json.dumps(anchors,indent=2)+'\n')
    report.update(passed=True,stable_collision_records_checked=checked,entry_count=len(all_entries),
                  shape_count=len(all_shapes),data_bytes=48*4+len(all_entries)*4+len(all_shapes)*17+6,
                  rom_sha256=hashlib.sha256(ROM).hexdigest(),
                  evidence_sha256={name:hashlib.sha256((ROOT/f'build/reference-timing/normals-{name}/normal-dispatch.csv').read_bytes()).hexdigest() for name in ('ryu','ken')},
                  exporter_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
    (OUT/'normals-recovery.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Verified collision records:',checked,'entries:',len(all_entries),'shapes:',len(all_shapes),'data bytes:',report['data_bytes'])

if __name__=='__main__':main()
