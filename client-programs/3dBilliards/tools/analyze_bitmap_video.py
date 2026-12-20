#!/usr/bin/env python3
"""Inspect every recorded video field for table/pocket instability and dropouts.

This catches display-wide ball losses and unstable pocket cores; it complements
(the separate) independent pixel-oracle compositor test. It is not a proof that
arbitrary overlapping ball contours can always be distinguished in lossy video.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import zlib
import numpy as np


def analyze(path,reference=None,palette_values=None):
    info=json.loads(subprocess.check_output(['ffprobe','-v','error','-select_streams','v:0','-show_entries',
        'stream=width,height,r_frame_rate,duration,nb_frames','-of','json',str(path)],text=True))['streams'][0]
    width,height=info['width'],info['height']
    first=subprocess.check_output(['ffmpeg','-v','error','-i',str(path),'-frames:v','1','-f','rawvideo','-pix_fmt','rgb24','pipe:1'])
    frame=np.frombuffer(first,dtype=np.uint8).reshape(height,width,3)
    yy,xx=np.where(np.max(frame,axis=2)>35)
    left,right,top,bottom=int(xx.min()),int(xx.max()+1),int(yy.min()),int(yy.max()+1)
    assert right-left>400 and bottom-top>250,'No complete game picture in video'
    if palette_values is None:
        palette_values=[0x00,0x49,0x58,0x60,0xf3,0x0a,0x1c,0x6e,0xff,0x37,0xd1,0x0f,0x8d,0x1f,0x2a,0]
    assert len(palette_values)==16 and all(isinstance(v,int) and 0<=v<=255 for v in palette_values)
    palette=np.array(palette_values)
    rgb=np.stack([(palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85],axis=1)
    levels=np.arange(32,dtype=np.int32)*8+4
    r,g,b=np.meshgrid(levels,levels,levels,indexing='ij')
    colors=np.stack([r.ravel(),g.ravel(),b.ravel()],axis=1)
    nearest=np.argmin(np.sum((colors[:,None,:]-rgb[None,:,:])**2,axis=2),axis=1).astype(np.uint8)
    template=None
    if reference:
        ref_info=json.loads(subprocess.check_output(['ffprobe','-v','error','-select_streams','v:0','-show_entries','stream=duration','-of','json',str(reference)],text=True))['streams'][0]
        when=max(0,float(ref_info['duration'])-2)
        ref=subprocess.check_output(['ffmpeg','-v','error','-ss',str(when),'-i',str(reference),'-vf',
            f'crop={right-left}:{bottom-top}:{left}:{top},scale=192:136:flags=neighbor','-frames:v','1','-f','rawvideo','-pix_fmt','rgb24','pipe:1'])
        ref=np.frombuffer(ref,dtype=np.uint8).reshape(136,192,3).astype(np.uint16)
        ix=((ref[:,:,0]>>3)<<10)|((ref[:,:,1]>>3)<<5)|(ref[:,:,2]>>3)
        template=nearest[ix][8:16,24:80]==8
    proc=subprocess.Popen(['ffmpeg','-v','error','-i',str(path),'-vf',
        f'crop={right-left}:{bottom-top}:{left}:{top},scale=192:136:flags=neighbor',
        '-vsync','0','-f','rawvideo','-pix_fmt','rgb24','pipe:1'],stdout=subprocess.PIPE)
    cores=[(4,36),(96,36),(188,36),(4,124),(96,124),(188,124)]
    previous_cores=None;changes=[];areas=[];frames=0;rolling=[];pictures=[]
    try:
        while True:
            raw=bytearray()
            while len(raw)<192*136*3:
                part=proc.stdout.read(192*136*3-len(raw))
                if not part:break
                raw.extend(part)
            if not raw:break
            assert len(raw)==192*136*3
            image=np.frombuffer(raw,dtype=np.uint8).reshape(136,192,3).astype(np.uint16)
            index=((image[:,:,0]>>3)<<10)|((image[:,:,1]>>3)<<5)|(image[:,:,2]>>3)
            quant=nearest[index]
            pocket=np.concatenate([quant[y-1:y+1,x-1:x+1].ravel()for x,y in cores])
            if previous_cores is None:previous_cores=pocket.copy()
            elif not np.array_equal(previous_cores,pocket):
                changes.append(frames)
            interior=quant[41:119,9:183]
            balls=(interior<=1)|(interior>=8)
            areas.append(int(np.count_nonzero(balls)))
            if template is not None:
                rolling.append(bool(np.mean((quant[8:16,24:80]==8)==template)>=.95))
                pictures.append(zlib.crc32(quant[41:119,9:183].tobytes()))
            frames+=1
    finally:
        proc.stdout.close()
    assert proc.wait()==0
    dropouts=[i for i in range(1,len(areas)-1)if min(areas[i-1],areas[i+1])>80 and areas[i]<.65*min(areas[i-1],areas[i+1])]
    sequences=[];start=None
    for i,value in enumerate(rolling+[False]):
        if value and start is None:start=i
        if not value and start is not None:
            if i-start>=8:
                longest=hold=1;end=min(i,start+max(1,(i-start)//2),start+120)
                for j in range(start+1,end):
                    hold=hold+1 if pictures[j]==pictures[j-1] else 1
                    longest=max(longest,hold)
                sequences.append(dict(start_frame=start,end_frame=i,frames=i-start,early_motion_max_identical_fields=longest))
            start=None
    return dict(video=str(path),sha256=hashlib.sha256(path.read_bytes()).hexdigest(),frames_checked=frames,
        video_info=info,palette_bbgggrrr=palette_values,game_crop=[left,top,right-left,bottom-top],pocket_core_change_frames=changes,
        isolated_mass_ball_dropout_frames=dropouts,ball_area_range=[min(areas),max(areas)],
        passed=not changes and not dropouts,
        rolling_sequences=sequences,scope='Every recorded field; stable six pocket cores and no isolated mass ball dropout. Independent host pixel oracle checks complete object rendering.')


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('videos',type=Path,nargs='+');p.add_argument('--output',type=Path,required=True)
    p.add_argument('--rolling-reference',type=Path)
    p.add_argument('--palette-json',type=Path,help='Exact 16-entry BBGGGRRR palette; default is the original table')
    a=p.parse_args();palette=json.loads(a.palette_json.read_text()) if a.palette_json else None
    result=[analyze(v,a.rolling_reference,palette)for v in a.videos]
    a.output.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps([{k:r[k]for k in ('video','frames_checked','pocket_core_change_frames','isolated_mass_ball_dropout_frames','passed')}for r in result]))
    if not all(r['passed']for r in result):raise SystemExit(1)

if __name__=='__main__':main()
