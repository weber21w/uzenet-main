"""Import captured guard/reaction art and compact original reaction scripts."""
import json,struct,hashlib
from pathlib import Path
from PIL import Image
from graphics import sprite_canvas,palette
from export_motion_profiles import key
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/recovered-combat'
SELECTORS=[12,13,19,20,21,22,23,24,25,34,1,2,3,4,5,6,7,8,9,18,31]
def w(b,p):return int.from_bytes(b[p:p+2],'little')
def main():
    source=json.loads((OUT/'reactions/reactions.json').read_text())
    motion=json.loads((OUT/'motion-pose-mapping.json').read_text())
    anchors={};profiles=[];frames=[];shapes=[];mapping_report={};proof={}
    for char,name in enumerate(('ryu','ken')):
        data=source['fighters'][name];lib=ROOT/f'build/extracted/{name}'
        poses=json.loads((lib/'poses.json').read_text());known={key(Image.open(lib/f'pose-{p["id"]:03}.png').convert('RGBA')):p['id'] for p in reversed(poses)}
        mapping={int(p.split('/')[1]):v['library_pose'] for p,v in motion.items() if p.startswith(name+'/')}
        def add(pose,im,dx,dy,evidence):
            k=key(im)
            if k not in known:
                idx=len(poses);known[k]=idx;im.save(lib/f'pose-{idx:03}.png')
                poses.append(dict(id=idx,frame=int(Path(evidence).stem),scenario=0,width=im.width,height=im.height,source_original_pose=pose,source_capture=evidence))
            idx=known[k];mapping[pose]=idx;anchors[f'{name}/{idx}']=dict(dx=dx,dy=dy)
        needed={e['pose'] for s in SELECTORS for e in data['scripts'][str(s)]['entries']}
        for pose,v in data['poses'].items():
            if int(pose) not in needed:continue
            p=OUT/'reactions'/v['image'];add(int(pose),Image.open(p).convert('RGBA'),v['dx'],v['dy'],v['source']);proof[str(p.relative_to(ROOT))]=hashlib.sha256(p.read_bytes()).hexdigest()
        folder=ROOT/f'build/reference-timing/guards-{name}'
        paths=sorted(folder.glob('*.json'));pal=palette(paths[0].with_suffix('.cgram'))
        for p in paths:
            o=json.loads(p.read_text())['draw_origins'][1]
            if o[2] not in (13,14):continue
            im=sprite_canvas(p.with_suffix(''),{7},pal);box=im.getbbox();im=im.crop(box);dx=box[0]-o[0]
            if not o[3]&64:im=im.transpose(Image.Transpose.FLIP_LEFT_RIGHT);dx=o[0]-box[2]+1
            add(o[2],im,dx,box[1]-o[1],str(p.relative_to(ROOT)))
            for suffix in ('.json','.vram','.oam','.cgram'):
                q=p.with_suffix(suffix);proof[str(q.relative_to(ROOT))]=hashlib.sha256(q.read_bytes()).hexdigest()
        for extra in ('airguard','crouchhurt','super-roll'):
            paths=sorted((ROOT/f'build/reference-timing/{extra}-{name}').glob('*.json'))
            if not paths:continue
            pal=palette(paths[0].with_suffix('.cgram'))
            for p in paths:
                o=json.loads(p.read_text())['draw_origins'][1]
                if o[2] not in needed:continue
                im=sprite_canvas(p.with_suffix(''),{7},pal);box=im.getbbox();im=im.crop(box);dx=box[0]-o[0]
                if not o[3]&64:im=im.transpose(Image.Transpose.FLIP_LEFT_RIGHT);dx=o[0]-box[2]+1
                add(o[2],im,dx,box[1]-o[1],str(p.relative_to(ROOT)))
                for suffix in ('.json','.vram','.oam','.cgram'):
                    q=p.with_suffix(suffix);proof[str(q.relative_to(ROOT))]=hashlib.sha256(q.read_bytes()).hexdigest()
        assert not needed-mapping.keys(),(name,needed-mapping.keys())
        for p in poses:
            if 'frame' not in p:p.update(frame=int(Path(p['source_capture']).stem),scenario=0)
        (lib/'poses.json').write_text(json.dumps(poses,indent=2)+'\n');mapping_report[name]=mapping
        ram=(ROOT/f'build/reference-timing/reactions-clean-{name}/initial.wram').read_bytes();b=ram[0x980:0xa80]
        rom=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes();base=w(b,0xf6)+w(rom,0x1f9f92+char*2)
        for selector in SELECTORS:
            entries=data['scripts'][str(selector)]['entries'];profiles.append([len(frames),len(entries)])
            for e in entries:
                desc=ram[65536+base+e['descriptor']*16:][:16];boxes=[]
                for slot in range(3):
                    p=65536+w(b,0xd6+slot*2)+desc[slot]*4
                    boxes.append(list(struct.unpack_from('bbbB',ram,p)) if desc[slot] else [0]*4)
                shape=[sum(1<<s for s in range(3) if desc[s]),boxes+[[0]*4]]
                if shape not in shapes:shapes.append(shape)
                frames.append([e['duration'],mapping[e['pose']],shapes.index(shape)])
    assert len(frames)<256
    h=['/* Generated original guard/launch/recovery/wake-up scripts. */','#ifndef SFA2_REACTION_DATA_H','#define SFA2_REACTION_DATA_H','#include "normal_moves.h"',
       '#define REACTION_SCRIPT_COUNT '+str(len(SELECTORS)),
       'typedef struct {uint8_t first,count;} ReactionProfile;',
       'typedef struct {uint8_t duration,pose,shape;} ReactionFrame;',
       'static const ReactionProfile reaction_profiles[] NORMAL_STORAGE={'+','.join('{'+','.join(map(str,x))+'}' for x in profiles)+'};',
       'static const ReactionFrame reaction_frames[] NORMAL_STORAGE={'+','.join('{'+','.join(map(str,x))+'}' for x in frames)+'};',
       'static const NormalShape reaction_shapes[] NORMAL_STORAGE={'+','.join('{{'+','.join('{'+','.join(map(str,b))+'}' for b in boxes)+'},'+str(mask)+'}' for mask,boxes in shapes)+'};','#endif','']
    (ROOT/'fifo_display/reaction_data.h').write_text('\n'.join(h))
    (OUT/'reaction-anchors.json').write_text(json.dumps(anchors,indent=2)+'\n')
    (OUT/'reaction-runtime.json').write_text(json.dumps(dict(selectors=SELECTORS,profiles=profiles,frames=frames,shapes=shapes,mapping=mapping_report,proof=proof),indent=2)+'\n')
    count=len(json.loads((ROOT/'build/extracted/ryu/poses.json').read_text()))
    (ROOT/'fifo_display/pose_counts.h').write_text(f'#ifndef SFA2_POSE_COUNTS_H\n#define SFA2_POSE_COUNTS_H\n#define G_RYU_POSES {count}\n#define G_KEN_POSES {len(json.loads((ROOT/"build/extracted/ken/poses.json").read_text()))}\n#endif\n')
    print('Reaction frames',len(frames),'shapes',len(shapes),'Ryu poses',count)
if __name__=='__main__':main()
