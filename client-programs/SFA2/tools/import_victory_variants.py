"""Import executed original victory scripts, PPU pixels and DSP phrases."""
import csv,hashlib,io,json,subprocess,wave
from pathlib import Path
import numpy as np
from PIL import Image
from graphics import sprite_canvas
R=Path(__file__).resolve().parents[1];O=R/'build/victory-variants-forced';RATE=15180
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
source=R/'assets/resources/combat/presentation.json';data=json.loads(source.read_text())
anchors_path=R/'assets/resources/combat/presentation-anchors.json';anchors=json.loads(anchors_path.read_text())
known_anchors={}
for file in sorted((R/'assets/resources/combat').glob('*-anchors.json')):known_anchors.update(json.loads(file.read_text()))
known_anchors.update(anchors)
catalog_path=R/'assets/sfx/voice_catalog.json';catalog=json.loads(catalog_path.read_text())
rom=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
scope={'__file__':str(R/'tools/audit_voice_samples.py')}
exec((R/'tools/audit_voice_samples.py').read_text().split('catalog=json.loads',1)[0],scope)
proof=dict(source_rom_sha256=hashlib.sha256(rom).hexdigest(),selection_table=0x1fdbbe,
           method='Original C1:E809-E993 selector, scripts, CPU queue calls and PPU/DSP capture; valid choice index controlled for coverage',fighters={},clips=[])
audio_cache={};unique_phrases={}
existing_proof=json.loads((R/'assets/resources/audio/missing-voices.json').read_text())
for c in existing_proof['clips']:
 key=tuple((p['rom_offset'],p['pitch'],p['frame'])for p in c['components'])
 unique_phrases[key]=c['source_sha256']
def sample(folder,row):
 key=(str(folder),row[11])
 if key not in audio_cache:
  spc=(folder/row[11]).read_bytes();ram,dsp=spc[256:65792],spc[65792:65920]
  at=dsp[93]*256+int(row[3])*4;pcm,brr=scope['decode'](ram,int.from_bytes(ram[at:at+2],'little'))
  offset=rom.find(brr);assert offset>=0
  audio_cache[key]=(pcm,dict(rom_offset=offset,brr_bytes=len(brr),brr_sha256=hashlib.sha256(brr).hexdigest(),
      pitch=int(row[4]),capture=str(folder.relative_to(R)),field=int(row[1]),snapshot=row[11],channel=7,srcn=int(row[3])))
 return audio_cache[key]
for folder in sorted(p for p in O.iterdir()if p.is_dir()and(p/'complete').exists()):
 name=folder.name;plan=json.loads((folder/'plan.json').read_text());period=plan['period']
 steps=list(csv.reader((folder/'steps.csv').open()));commands=list(csv.reader((folder/'commands.csv').open()))
 events=[r for r in csv.reader((folder/'events.csv').open())if r[0]=='combat'and r[2]=='7'and int(r[3])>=20]
 lib=R/f'assets/resources/fighters/{name}';poses=json.loads((lib/'poses.json').read_text())
 images={}
 for p in poses:
  im=Image.open(lib/f"pose-{p['id']:03}.png").convert('RGBA');images.setdefault((im.size,im.tobytes()),[]).append(p['id'])
 old_count=len(poses);variants=[]
 for index in range(len(plan['cases'])):
  rows=[r for r in steps[index*period:(index+1)*period]if bytes.fromhex(r[1])[5:7]==b'\x08\x06']
  assert rows,(name,index,'No original KO victory')
  actor=bytes.fromhex(rows[0][1]);start=int.from_bytes(actor[26:28],'little');first_field=int(rows[0][0]);base=int.from_bytes(actor[246:248],'little')
  captures=sorted(folder.glob(f'v-{index}-*.json'),key=lambda p:json.loads(p.read_text())['field']);assert captures
  initial_origin=json.loads(captures[0].read_text())['draw_origins'][0]
  ram=captures[0].with_suffix('.wram').read_bytes();p=start;entries=[]
  for _ in range(256):
   entry=list(ram[p:p+4]);entries.append(entry);p+=4
   if entry[1]&128:break
  else:raise AssertionError((name,index,'Unterminated script'))
  target=int.from_bytes(ram[p:p+2],'little')+base;loop=(target-start)//4
  assert (target-start)%4==0 and 0<=loop<len(entries),(name,index,start,target)
  mapping={}
  for original in set(e[2]for e in entries):
   candidates=[f for f in captures if json.loads(f.read_text())['draw_origins'][0][2]==original]
   if not candidates:
    candidates=[f for f in folder.glob('v-*.json')if json.loads(f.read_text())['draw_origins'][0][2]==original]
   if candidates:
    f=candidates[0];m=json.loads(f.read_text());origin=m['draw_origins'][0]
    im=sprite_canvas(f.with_suffix(''),{6});box=im.getbbox()
    if box is None:
     im=Image.new('RGBA',(1,1));dx=dy=0
    else:
     im=im.crop(box);dx,dy=box[0]-initial_origin[0],box[1]-initial_origin[1]
    # P1 begins facing right. Retain any animation's own orientation in its
    # actual pixels, rather than asking the renderer to invent pose flags.
    options=images.get((im.size,im.tobytes()),[])
    pose=next((v for v in options if poses[v].get('purpose')=='original victory variant'),None)
    if pose is None:pose=next((v for v in options if known_anchors.get(f'{name}/{v}')==dict(dx=dx,dy=dy)),None)
    if pose is None:
     pose=len(poses);im.save(lib/f'pose-{pose:03}.png');images.setdefault((im.size,im.tobytes()),[]).append(pose)
     poses.append(dict(id=pose,frame=m['field'],scenario=0,width=im.width,height=im.height,
       source_original_pose=original,source_capture=str(f.with_suffix('').relative_to(R)),purpose='original victory variant'))
     anchors[f'{name}/{pose}']=dict(dx=dx,dy=dy)
    if poses[pose].get('purpose')=='original victory variant':anchors[f'{name}/{pose}']=dict(dx=dx,dy=dy)
   else:
    pose=next((v['id']for v in poses if v.get('source_original_pose')==original),None)
    assert pose is not None,(name,index,'Missing original PPU pose',original)
   mapping[original]=pose
  frames=[[1 if e[0]==255 else e[0],mapping[e[2]]]for e in entries]
  total=sum(f[0]for f in frames);voice_commands=[r for r in commands if r[0]=='combat'and r[2]=='c06309'and int(r[4],16)&255==0 and first_field<=int(r[1])<min((index+1)*period,first_field+max(total,160))]
  selected=[]
  for row in events:
   at=int(row[1])
   if not first_field<=at<min((index+1)*period,first_field+max(total,160)):continue
   # One CPU request can start several later DSP syllables. Retain the
   # complete executed phrase, including Birdie's second word 40 fields on.
   cmd=next((c for c in reversed(voice_commands)if int(c[1])<=at),None)
   if cmd is None:continue
   pcm,component=sample(folder,row);component=dict(component,command=int(cmd[3],16)&255,
       command_field=int(cmd[1]),original_pose=int(cmd[12]))
   selected.append((at,pcm,component))
  cue=None
  if selected:
   first=min(at for at,_,_ in selected);key=tuple((c['rom_offset'],c['pitch'],at-first)for at,_,c in selected)
   digest=unique_phrases.get(key)
   if digest is None:
    output=bytearray();components=[]
    for at,pcm,c in selected:
     stream=io.BytesIO()
     with wave.open(stream,'wb')as w:
      w.setparams((1,2,round(32000*c['pitch']/4096),len(pcm),'NONE','not compressed'));w.writeframes(np.clip(pcm*32768,-32768,32767).astype('<i2').tobytes())
     raw=subprocess.check_output(['ffmpeg','-v','error','-i','pipe:0','-ac','1','-ar',str(RATE),'-f','s16le','-'],input=stream.getvalue())
     position=round((at-first)*RATE/60)*2
     if position<len(output):del output[position:]
     output.extend(bytes(position-len(output)));output.extend(raw)
     components.append(dict(c,frame=at-first,start_sample=position//2))
    fighter=next(f['name']for f in json.loads((R/'assets/fighters.json').read_text())if f.get('key',f['name'].lower())==name)
    sound_folder='MBison'if name=='m-bison'else fighter
    path=R/f'assets/sfx/{sound_folder}/snes-victory-{index}.wav'
    with wave.open(str(path),'wb')as w:w.setparams((1,2,RATE,len(output)//2,'NONE','not compressed'));w.writeframes(output)
    digest=sha(path);unique_phrases[key]=digest
    record=dict(fighter=fighter,number=1000+index,source_sha256=digest,event=None,resident_extension=True,
       presentation_only=True,source=str(path.relative_to(R)),assignment_evidence='Original victory CPU commands and exact DSP BRR/pitch; assets/resources/combat/victory-variants.json')
    catalog['clips']=[c for c in catalog['clips']if(c['fighter'],c['number'])!=(fighter,1000+index)]+[record]
    proof['clips'].append(dict(record,components=components,source=str(path.relative_to(R))))
   tick=max(0,int(selected[0][2]['command_field'])-first_field)
   if tick>=total:
    if entries[-1][0]==255:
     frames[-1][0]+=tick-total+1
    else:
     while sum(f[0]for f in frames)<=tick:frames.extend([list(f)for f in frames[loop:len(entries)]])
   assert max(f[0]for f in frames)<=255,(name,index,tick)
   cue=dict(tick=tick,clip_sha256=digest)
  variant=dict(frames=frames,loop=loop,voice_cues=[]if cue is None else[cue],
    source=dict(address=start,entries=entries,loop_target=target,source=str(captures[0].with_suffix('.wram').relative_to(R)),
                source_sha256=sha(captures[0].with_suffix('.wram')),original_choice=index))
  variants.append(variant)
 data[name]['victories']=variants
 proof['fighters'][name]=dict(original_id=plan['original_id'],random_choices=rom[0x1fdbbe+plan['original_id']]+1,
     variants=len(variants),new_art_poses=sum(p.get('purpose')=='original victory variant'for p in poses),scripts=[v['source']for v in variants])
 (lib/'poses.json').write_text(json.dumps(poses,indent=2)+'\n')
 print(name,len(variants),'scripts',len(poses)-old_count,'new poses',flush=True)
source.write_text(json.dumps(data,indent=2)+'\n');anchors_path.write_text(json.dumps(anchors,indent=2)+'\n')
used={c['clip_sha256']for f in data.values()for s in f.get('victories',[])for c in s.get('voice_cues',[])}
for c in catalog['clips']:
 if c.get('presentation_only'):c['resident_extension']=c['source_sha256']in used
catalog_path.write_text(json.dumps(catalog,indent=2)+'\n')
(R/'assets/resources/combat/victory-variants.json').write_text(json.dumps(proof,indent=2)+'\n')
