"""Convert supplied audio using SFA2's ADPCM4/ADPCM2 codecs and music banks.

Only implemented events are assigned sounds. Supplied hit-sound variations
provide punch and kick contacts; selection names and round winners use announcer clips.
"""
import hashlib,json,re,subprocess,struct,sys
from audio_encode4 import encode4_continuous
from audio_codec import encode_precedent,decode_precedent,decode_adpcm4_fast16
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw,ImageFont
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors'
PRESERVE_EXISTING='--preserve-existing' in sys.argv
# SPI reads carry across banks; 1 KiB alignment avoids wasting whole banks.
RATE=15180;BASE=((max((OUT/'MK.DAT').stat().st_size,(OUT/'FRONT.DAT').stat().st_size)+1023)//1024)*1024
cue=ROOT/'assets/music/segacd/Mortal Kombat (USA).cue'
cd_tracks={};current=None
for line in cue.read_text().splitlines():
    if m:=re.fullmatch(r'\s*FILE "([^"]+)" BINARY',line):filename=m[1]
    elif m:=re.fullmatch(r'\s*TRACK (\d+) (\S+)',line):
        current=int(m[1]);cd_tracks[current]=dict(file=filename,mode=m[2])
    elif m:=re.fullmatch(r'\s*INDEX 01 (\d+):(\d+):(\d+)',line):
        minute,second,frame=map(int,m.groups());cd_tracks[current]['start']=(minute*60*75+second*75+frame)*2352
# Physical disc track 1 is data; soundtrack list numbers start at disc track 2.
# https://www.vgmpf.com/Wiki/index.php?title=Mortal_Kombat_(SCD)
sources=[('court',3),('lair',6),('pit',4),
         ('move','sfx/ui/mk1-00163.mp3'),('confirm','sfx/ui/mk1-00164.mp3'),('back','sfx/ui/mk1-00178.mp3'),('open','sfx/ui/mk1-00168.mp3'),
         ('punch-hit','sfx/hitsounds/mk1-00048.mp3'),('kick-hit','sfx/hitsounds/mk1-00049.mp3'),
         ('select',2),('title',12)]
name_cuts=[('johnny-cage',372,.96),('kano',369,.60),('sub-zero',374,1.21),
           ('sonya',380,.83),('raiden',371,.65),('liu-kang',370,.96),('scorpion',373,1.07)]
# Name endpoints precede the shared 'wins' waveform (cross-correlation > .98).
# Labels: https://www.mortalkombatwarehouse.com/mk1/sounds/
sources += [('name-'+name,f'sfx/announcer/mk1-{ident:05d}.mp3') for name,ident,end in name_cuts]
sources += [('wins-'+name,f'sfx/announcer/mk1-{ident:05d}.mp3') for name,ident,end in name_cuts]
sources += [('fight','sfx/announcer/mk1-00368.mp3'),('finish-him','sfx/announcer/mk1-00378.mp3'),('finish-her','sfx/announcer/mk1-00382.mp3'),('flawless','sfx/announcer/mk1-00376.mp3')]
sources += [('shot-'+name,'sfx/specialfx/mk1-%05d.mp3'%ident) for name,ident in zip(['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion'],[81,82,157,83,84,81,151])]
sources += [('rush-'+name,path) for name,path in zip(['johnny-cage','kano','sub-zero','sonya','raiden','liu-kang','scorpion'],['sfx/johnnycage/mk1-00329.mp3','sfx/specialfx/mk1-00179.mp3','sfx/specialfx/mk1-00207.mp3','sfx/sonya/mk1-00432.mp3','sfx/raiden/mk1-00244.mp3','sfx/liukang/mk1-00224.mp3','sfx/scorpion/mk1-00446.mp3'])]
sources += [('spear-pull','sfx/scorpion/get over here.wav')]
sources += [('fatality','sfx/announcer/mk1-00375.mp3')]
cues=json.loads((ROOT/'tools/audio_cues.json').read_text())
assert len(cues['clips'])==24 and cues['boss_cast_clip_ids']==[54,55] and cues['skull_impact_clip_id']==56 and cues['landing_native_id']==3,'Regenerate base, boss, reaction, uppercut and sweep cue manifests'
assert [c['runtime_id'] for c in cues['clips']]==list(range(45,69))
(OUT/'audio-cues.json').write_text(json.dumps(cues,indent=2))
sources += [(c['name'],c['source']) for c in cues['clips']]
blob=bytearray();records=[];encoded=[];segments=[];tracks=[[255,255,255] for _ in sources]
reference=OUT/"audio-reference";reference.mkdir(exist_ok=True)
prior=json.loads((OUT/'audio.json').read_text()) if (OUT/'audio.json').exists() else {'clips':[]}
prior_blob=(OUT/'AUDIO.DAT').read_bytes() if (OUT/'AUDIO.DAT').exists() else b''
for name,relative in sources:
    extra={};data=None;args=[]
    cue_entry=next((c for c in cues['clips'] if c['name']==name),None)
    if isinstance(relative,int):
        track=cd_tracks[relative];assert track['mode']=='AUDIO'
        p=cue.parent/track['file'];data=p.read_bytes()
        assert len(data)%2352==0 and 0<=track['start']<len(data)
        extra=dict(cd_track=relative,cue_start_bytes=track['start'],kind='music')
        data=data[track['start']:]
        args=['-f','s16le','-ar','44100','-ac','2']
        relative=p.relative_to(ROOT/'assets').as_posix()
    else:
        p=ROOT/'assets'/relative;extra['kind']='sfx'
        if cue_entry and cue_entry.get('source_kind')=='native-pcm':
            original=p.read_bytes();assert hashlib.sha256(original).hexdigest()==cue_entry['source_sha256']
            a=cue_entry['native_address'];data=original[a:a+cue_entry['native_bytes']]
            assert hashlib.sha256(data).hexdigest()==cue_entry['native_pcm_sha256']
            args=['-f','s8','-ar',str(cue_entry['native_rate']),'-ac','1'];extra['source_kind']='native-pcm'
    raw=subprocess.run(['ffmpeg','-v','error',*args,'-i','pipe:0' if data is not None else str(p),'-ac','1','-ar',str(RATE),'-f','s16le','-'],input=data,stdout=subprocess.PIPE,check=True).stdout
    a=np.frombuffer(raw,'<i2').astype(np.float64)
    if cue_entry:
        assert hashlib.sha256(p.read_bytes()).hexdigest()==cue_entry['source_sha256']
        a=a[round(cue_entry['trim_start_seconds']*RATE):round(cue_entry['trim_end_seconds']*RATE)]
        extra.update({k:cue_entry[k] for k in ('native_id','waveform_correlation','trim_start_seconds','trim_end_seconds')})
    if name.startswith('name-'):
        end=next(end for fighter,ident,end in name_cuts if name=='name-'+fighter)
        a=a[:round(end*RATE)];extra.update(trim_start_seconds=0,trim_end_seconds=end)
    if name=='rush-sub-zero':
        # Five seconds of fading hiss for a one-second slide: keep what plays.
        a=a[:round(1.35*RATE)]*np.linspace(1,0,round(1.35*RATE))**.5;extra.update(trim_start_seconds=0,trim_end_seconds=1.35)
    # Limit each source before SFA2's volume scaling and saturating three-way mix.
    peak=max(1,float(np.max(np.abs(a))));a*=60/peak
    fade=min(64,len(a)//2);a[:fade]*=np.linspace(0,1,fade);a[-fade:]*=np.linspace(1,0,fade)
    pcm=np.clip(np.rint(a)+128,0,255).astype(np.uint8).tobytes()
    parts=[];decoded=bytearray();raw_samples=len(pcm)
    prior_clip=next((c for c in prior['clips'] if c['name']==name),None)
    padded=pcm if extra['kind']=='music' else pcm+bytes([128])*((-len(pcm))%8)
    reuse=prior_clip and prior_clip['pcm_sha256']==hashlib.sha256(padded).hexdigest()
    if PRESERVE_EXISTING and prior_clip and (name!='rush-sub-zero' or prior_clip.get('trim_end_seconds')==1.35):
        assert prior_clip['source']==relative and prior_clip['source_sha256']==hashlib.sha256(p.read_bytes()).hexdigest()
        assert all(prior_clip.get(k)==extra.get(k) for k in ('kind','trim_start_seconds','trim_end_seconds','native_id','source_kind'))
        reuse=True
    if extra['kind']=='music':
        for start in range(0,len(pcm),240000):
            chunk=pcm[start:start+240000]
            packed=prior_blob[prior_clip['disk_offset']+start//2:prior_clip['disk_offset']+min(start//2+120000,prior_clip['bytes'])] if reuse and prior_clip['bytes']%4==0 else encode4_continuous(chunk)
            parts.append(packed)
            decoded.extend(decode_adpcm4_fast16(packed,len(packed)*2))
    else:
        pcm=padded;parts=[prior_blob[prior_clip['disk_offset']:prior_clip['disk_offset']+prior_clip['bytes']] if reuse else encode_precedent(pcm,2)]
        decoded.extend(decode_precedent(parts[0],2,len(parts[0])*4))
    encoded.append(parts);packed=b''.join(parts)
    (reference/(name+'.pcm')).write_bytes(decoded)
    records.append(dict(name=name,source=relative,source_sha256=hashlib.sha256(p.read_bytes()).hexdigest(),offset=0,bytes=len(packed),samples=len(decoded),source_samples=raw_samples,seconds=len(decoded)/RATE,pcm_sha256=prior_clip['pcm_sha256'] if reuse else hashlib.sha256(pcm).hexdigest(),decoded_sha256=hashlib.sha256(decoded).hexdigest(),codec='adpcm4-fast16' if extra['kind']=='music' else 'adpcm2-precedent',**extra))
    print(name,len(packed),flush=True)
# SFA2's permanent frontend/effects bank plus a reusable stage-music slot.
resident_ids=list(range(3,45))+cues['resident_clip_ids']
for i in resident_ids:
    r=records[i];r['disk_offset']=len(blob)
    r['offset']=BASE+len(blob)
    blob.extend(b''.join(encoded[i]))
effect_table=len(blob)
cue_slot=cues['cues_slot']
cue_disk=effect_table+len(records)*8
cue_payload=bytearray()
for i in range(45,len(records)):
    if i in resident_ids:continue
    records[i]['offset']=cue_slot+len(cue_payload);records[i]['disk_offset']=cue_disk+len(cue_payload)
    cue_payload.extend(b''.join(encoded[i]))
blob.extend(b''.join(struct.pack('<IHBB',r['offset'],r['bytes']//2,encoded[i][0][0],encoded[i][0][1]) if r['kind']=='sfx' else bytes(8) for i,r in enumerate(records)))
resident=len(blob)
assert resident==cue_disk
blob.extend(cue_payload)
for i in range(3):
    records[i]['disk_offset']=len(blob);blob.extend(b''.join(encoded[i]))
music_slot=((BASE+resident+1023)//1024)*1024
for i in range(3):records[i]['offset']=music_slot
for i,r in enumerate(records):
    if r['kind']!='music':continue
    first=len(segments);offset=r['offset']
    for packed in encoded[i]:
        segments.append(dict(address=offset,quads=len(packed)//4));offset+=len(packed)
    tracks[i]=[first,len(segments),first]
end=music_slot+max(r['bytes'] for r in records[:3])
tracks=tracks[:1+max(i for i,r in enumerate(records) if r['kind']=='music')]
assert end<61*65536,'Audio overlaps framebuffer banks'
(OUT/'AUDIO.DAT').write_bytes(blob)
h=['#pragma once','#define MK_AUDIO_BASE %dUL'%BASE,'#define MK_AUDIO_BYTES %dUL'%len(blob),'#define MK_AUDIO_RATE %d'%RATE,
   '#define MK_AUDIO_RESIDENT_BYTES %dUL'%resident,'#define MK_MUSIC_SLOT %dUL'%music_slot,
   '#define MK_MUSIC_TRACK_COUNT %d'%len(tracks),
   '#define MK_SELECT_MUSIC 9','#define MK_TITLE_MUSIC 10','#define MK_NAME_SFX_BASE 11','#define MK_WINS_SFX_BASE 18',
   '#define MK_SPECIAL_SFX_BASE 29','#define MK_RUSH_SFX_BASE 36','#define MK_SPEAR_PULL_SFX 43','#define MK_FATALITY_SFX 44',
   '#define MK_JUMP_SFX_BASE 45','#define MK_FLOOR_SFX 53',
   '#define MK_BOSS_CAST_SFX_BASE 54','#define MK_SKULL_HIT_SFX 56',
   'static const u8 mk_uppercut_sfx[7] PROGMEM={'+','.join(map(str,cues['uppercut_clip_ids']))+'};',
   'static const u8 mk_knee_sfx[7] PROGMEM={'+','.join(map(str,cues['knee_clip_ids']))+'};',
   '#define MK_AUDIO_EFFECT_TABLE %dUL'%(BASE+effect_table),
   '#define MK_AUDIO_CUES_DISK %dUL'%cue_disk,'#define MK_AUDIO_CUES_SLOT %dUL'%cue_slot,'#define MK_AUDIO_CUES_BYTES %dUL'%len(cue_payload),
   'static const u8 mk_jump_sfx[7] PROGMEM={'+','.join(map(str,cues['jump_clip_ids']))+'};',
   'static const u8 mk_effort_sfx[7] PROGMEM={'+','.join(map(str,cues['effort_clip_ids']))+'};',
   '#define MK_FIGHT_SFX 25','#define MK_FINISH_HIM_SFX 26','#define MK_FINISH_HER_SFX 27','#define MK_FLAWLESS_SFX 28',
   '#define AUDIO_SFX_COUNT %d'%len(records),
   'static const u32 mk_audio_offsets[] PROGMEM={'+','.join(str(r['offset'])+'UL' for r in records)+'};',
   'static const u32 mk_audio_lengths[] PROGMEM={'+','.join(str(r['bytes'])+'UL' for r in records)+'};',
   'static const u32 mk_audio_disk_offsets[] PROGMEM={'+','.join(str(r['disk_offset'])+'UL' for r in records)+'};',
   'static const struct {u32 address;u16 quads;} mk_music_segments[] PROGMEM={'+','.join('{%dUL,%d}'%(r['address'],r['quads']) for r in segments)+'};',
   'static const u8 mk_music_tracks[][3] PROGMEM={'+','.join('{'+','.join(map(str,t))+'}' for t in tracks)+'};']
# A small 1-bit pause panel stays in flash; the frozen frame is kept in bank 63.
im=Image.new('1',(128,64));d=ImageDraw.Draw(im);d.fontmode='1';font=ImageFont.load_default(size=9)
d.rectangle((0,0,127,63),outline=1)
for y,label in [(4,'PAUSED'),(20,'BACK'),(33,'CHARACTER SELECT'),(46,'QUIT TO TITLE')]:d.text((16,y),label,font=font,fill=1)
bits=np.packbits(np.asarray(im,dtype=np.uint8),axis=1).tobytes()
rows=[bits[y*16:(y+1)*16] for y in range(64)]
unique=list(dict.fromkeys(rows));ids=[unique.index(row) for row in rows]
assert b''.join(unique[i] for i in ids)==bits
h.append('static const u8 mk_pause_row_ids[64] PROGMEM={'+','.join(map(str,ids))+'};')
h.append('static const u8 mk_pause_rows[] PROGMEM={'+','.join(map(str,b''.join(unique)))+'};')
(OUT/'audio_assets.h').write_text('\n'.join(h)+'\n')
report=dict(sample_rate=RATE,format='SFA2 ADPCM4 music + two ADPCM2 effects lanes',base=BASE,bytes=len(blob),resident_bytes=resident,music_slot=music_slot,end=end,free_before_framebuffers=61*65536-end,clips=records,segments=segments,tracks=tracks,
            effect_table_disk=effect_table,effect_table_address=BASE+effect_table,effect_record_bytes=8,
            cues_disk=cue_disk,cues_slot=cue_slot,cues_bytes=len(cue_payload),
            resident_clip_ids=cues['resident_clip_ids'],
            frontend_music='Sega CD: Title Screen (title), Choose Your Player (selection)',
            cue_sha256=hashlib.sha256(cue.read_bytes()).hexdigest(),
            unmapped_sfx=len(list((ROOT/'assets/sfx').rglob('*.mp3')))-len({r['source'] for r in records if r['kind']=='sfx' and Path(r['source']).suffix.lower()=='.mp3'}))
(OUT/'audio.json').write_text(json.dumps(report,indent=2));print(json.dumps({k:v for k,v in report.items() if k!='clips'},indent=2))
