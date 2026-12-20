#!/usr/bin/env python3
"""Create a lossless-palette contact sheet covering every flagged pocket field.

Identical 16x16 pocket images are grouped, with every source field retained.
This prepares evidence for human review; it never changes a pass/fail result.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import numpy as np
from PIL import Image,ImageDraw

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('analysis',type=Path);p.add_argument('--output',type=Path,required=True)
    args=p.parse_args();args.output.mkdir(parents=True,exist_ok=True)
    report=json.loads(args.analysis.read_text())[0];video=Path(report['video'])
    assert hashlib.sha256(video.read_bytes()).hexdigest()==report['sha256']
    fields=[0]+report['pocket_core_change_frames'];selection='+'.join(f'eq(n\\,{n})'for n in fields)
    left,top,width,height=report['game_crop']
    raw=subprocess.check_output(['ffmpeg','-v','error','-i',str(video),'-vf',
        f'select={selection},crop={width}:{height}:{left}:{top},scale=192:136:flags=neighbor',
        '-vsync','0','-f','rawvideo','-pix_fmt','rgb24','pipe:1'])
    assert len(raw)==len(fields)*192*136*3
    palette=np.array(report.get('palette_bbgggrrr',[0x00,0x49,0x58,0x60,0xf3,0x0a,0x1c,0x6e,0xff,0x37,0xd1,0x0f,0x8d,0x1f,0x2a,0]))
    rgb=np.stack([(palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85],axis=1)
    levels=np.arange(32,dtype=np.int32)*8+4;r,g,b=np.meshgrid(levels,levels,levels,indexing='ij')
    colors=np.stack([r.ravel(),g.ravel(),b.ravel()],axis=1)
    nearest=np.argmin(np.sum((colors[:,None,:]-rgb[None,:,:])**2,axis=2),axis=1).astype(np.uint8)
    cores=[(4,36),(96,36),(188,36),(4,124),(96,124),(188,124)]
    boxes=[(0,32),(88,32),(176,32),(0,112),(88,112),(176,112)]
    labels=['TL','TM','TR','BL','BM','BR'];groups={};baseline=None;unsupported=[]
    for frame,image in zip(fields,np.frombuffer(raw,dtype=np.uint8).reshape(-1,136,192,3)):
        im=image.astype(np.uint16);index=((im[:,:,0]>>3)<<10)|((im[:,:,1]>>3)<<5)|(im[:,:,2]>>3);q=nearest[index]
        if baseline is None:baseline=q.copy();continue
        for pocket,(x,y)in enumerate(cores):
            core=q[y-1:y+1,x-1:x+1]
            if np.array_equal(core,baseline[y-1:y+1,x-1:x+1]):continue
            if np.any((core==2)|(core==3)):unsupported.append(dict(frame=frame,pocket=labels[pocket],core=core.tolist()))
            bx,by=boxes[pocket];crop=q[by:by+16,bx:bx+16].copy();key=(pocket,crop.tobytes())
            if key not in groups:groups[key]=dict(pocket=labels[pocket],frames=[],crop=crop)
            groups[key]['frames'].append(frame)
    rows=(len(groups)+7)//8;sheet=Image.new('RGB',(8*104,max(1,rows)*88),'#202530');draw=ImageDraw.Draw(sheet)
    records=[]
    for n,group in enumerate(groups.values()):
        x=n%8*104;y=n//8*88;crop=Image.fromarray(rgb[group['crop']].astype(np.uint8)).resize((64,64),Image.Resampling.NEAREST)
        sheet.paste(crop,(x+16,y));draw.text((x+2,y+66),f'{n+1} {group["pocket"]} {group["frames"][0]}',fill='white')
        records.append(dict(pocket=group['pocket'],frames=group['frames']))
    sheet_path=args.output/(video.stem+'-pocket-review.png');sheet.save(sheet_path)
    result=dict(video_sha256=report['sha256'],flagged_fields=report['pocket_core_change_frames'],
        unique_pocket_images=records,background_colored_core_samples=unsupported,
        evidence=sheet_path.name,evidence_sha256=hashlib.sha256(sheet_path.read_bytes()).hexdigest())
    (args.output/(video.stem+'-review.json')).write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(dict(groups=len(groups),flagged_fields=len(fields)-1,background_colored_samples=len(unsupported),sheet=str(sheet_path))))

if __name__=='__main__':main()
