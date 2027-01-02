"""Replace reachable MK1 audio with PS1 MK3, reusing the sibling codecs/ABI."""
import hashlib,json,re,struct,subprocess,sys
from pathlib import Path
import numpy as np
from psx_assets import Disc
from psx_audio import SoundBank
from source_audio import cd_segments,NATIVE_FIGHTERS

ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors';BASE=ROOT.parent/'MortalKombat/build/actors'
# One sample per hardware line, including the9 full-line vertical slots.
# 28.63636MHz /1820 cycles =15734.2637Hz; round for the resampler.
RATE=15734

def main():
    sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
    from audio_codec import encode_precedent,decode_precedent,decode_adpcm4_fast16
    from audio_encode4 import encode4_continuous
    sys.path.pop(0) # Keep later build imports on this project's SD loader/helper paths.
    disc=Disc(next((ROOT/'assets/ps1-data').glob('*Track 01*.bin')));bank=SoundBank(disc)
    labels={n:int(v) for n,v in re.findall(r'^#define\s+(\w+)\s+(\d+)\s*$',(ROOT/'build/reference/umk3/src/MK3SND.H').read_text(),re.M)}
    lcds={name:bank.validate_lcd(disc.get(name)) for name in (
        'KANO/KANO.LCD','SUBZERO/SUBZERO.LCD','SONYA/SONYA.LCD','ROBO1/ROBO1.LCD','ROBO2/ROBO2.LCD','LKANG/LIUKANG.LCD','SWAT/SWAT.LCD','SNDDATA/SELECT.LCD')}
    effects={3:'TS_P1_CURS',4:'TS_P1_PICKED',5:'TS_P2_CURS',6:'TS_COIN_SND',7:'RSND_MSM1',8:'RSND_BSM1',
        12:'TS_SK_KANO',13:'TS_SK_SUBZERO',14:'TS_SK_SONYA',15:'TS_SK_CYRAX',16:'TS_SK_LKANG',17:'TS_SK_SEKTOR',33:'ST_ROBO_NET',
        26:'TS_SK_FIN_HIM',27:'TS_SK_FIN_HER',28:'TS_SK_FLAWLESS',44:'TS_SK_FATALITY',
        30:'ST_KANO_SKNIFE',31:'ST_SZ_ICE_UP',32:'ST_SONYA_RINGS',34:'ST_LK_FIRE',
        54:'ST_SZ_ICE_HIT2',55:'ST_SZ_ICE_DECOY',51:'ST_SZ_ICE_DOWN',52:'ST_SZ_ICE_HIT',53:'ST_SZ_ICE_BLOCK',50:'ST_LK_BIKE',46:'RSND_GND1',47:'RSND_GND2',48:'RSND_GND3',49:'RSND_GND4',45:'RSND_BWHSH1',35:'ST_SONYA_BIKE',36:'ST_SONYA_BIKE_VOICE',43:'ST_KANO_AX',37:'ST_KANO_BALL',38:'ST_SZ_SLIDE',39:'ST_SONYA_FLY',40:'ST_ROBO_DROP',41:'ST_LK_FLY_YELL',42:'ST_ROBO_DROP',
        56:'ST_ROBO_CHEST_OPEN',57:'ST_ROBO_FAST_ROCKET',58:'ST_ROBO_CRUISE_ROCKET',59:'ST_ROBO_BALL_BOOM',
        60:'ST_ROBO_ARM_OUT',61:'ST_ROBO_ARM_THROW',62:'ST_ROBO_ARM_IN',63:'ST_ROBO_CLANG1',64:'ST_ROBO_CLANG2',
        # Stryker is fighter 7: base+7 lands on Johnny Cage's unused wins, then
        # on fight, the bike voice and the swipe, which move to the end.
        18:'TS_SK_STRYKER',36:'ST_SWAT_BOMB_THROW',43:'ST_SWAT_STICK',66:'ST_SONYA_BIKE_VOICE',67:'ST_KANO_AX',68:'ST_SWAT_BOMB_EXP',
        # Smoke is fighter 8: his name, wins, spear and teleport follow the
        # table (MK_SMOKE_SFX); the spear opens his chest like Sektor's.
        69:'TS_SK_SMOKE',71:'ST_ROBO_CHEST_OPEN',72:'ST_ROBO_DROP',
        # Stryker's baton toss: st_swat 2 as he sets off, 4 when it connects.
        73:'ST_SWAT_ZOOM',74:'ST_SWAT_ZOOM_THROW'}
    from source_run import audio as run_audio,RUN_VOICE_BASE,FOOTSTEP_BASE
    run=run_audio()
    effects.update({RUN_VOICE_BASE+n:label for n,label in enumerate(run['voices'])})
    effects.update({FOOTSTEP_BASE+n:label for n,label in enumerate(run['footsteps'])})
    from source_movement import jump_audio,JUMP_VOICE_BASE
    jump=jump_audio()
    effects.update({JUMP_VOICE_BASE+n:label for n,label in enumerate(jump['voices']) if label is not None})
    flip_base=JUMP_VOICE_BASE+len(jump['voices'])
    effects.update({flip_base:'TS_WHOOSH3',flip_base+1:'TS_WHOOSH1'})
    assert 2 not in run['groups'] and run['groups']==jump['groups']
    from source_quick_audio import audio as quick_audio,VOICE_BASE
    quick=quick_audio()
    effects.update({VOICE_BASE+n:quick['voices'][n] for n in quick['reachable']})
    from source_wasted_audio import audio as wasted_audio,VOICE_BASE as WASTED_BASE
    wasted=wasted_audio()
    effects.update({WASTED_BASE+n:wasted['voices'][n] for n in wasted['reachable']})
    cds=cd_segments(disc.get('MK3.EXE'))
    cue=next((ROOT/'assets/ps1-data').glob('*.cue'));tracks={};current=None
    for line in cue.read_text().splitlines():
        if m:=re.fullmatch(r'\s*FILE "([^"]+)" BINARY',line):filename=m[1]
        elif m:=re.fullmatch(r'\s*TRACK (\d+) (\S+)',line):
            current=int(m[1]);tracks[current]=dict(file=filename,mode=m[2])
        elif m:=re.fullmatch(r'\s*INDEX 01 (\d+):(\d+):(\d+)',line):
            minute,second,frame=map(int,m.groups());tracks[current]['start']=(minute*60*75+second*75+frame)*2352
    old=json.loads((BASE/'audio.json').read_text());old_blob=(BASE/'AUDIO.DAT').read_bytes()
    records=old['clips'];records.extend(dict(name=n) for n in ('sonya-leg-whoosh','ground-1','ground-2','ground-3','ground-4','liu-bicycle','subzero-ice-down','subzero-ice-hit','subzero-ice-block','subzero-clone-burst','subzero-clone-freeze',
        'sektor-chest','sektor-rocket','sektor-homing-rocket','sektor-explosion','sektor-arm-out','sektor-arm-throw','sektor-arm-in','cyrax-bomb-clang-1','cyrax-bomb-clang-2'));records[17]['name']='name-sektor';records[15]['name']='name-cyrax';records[22]['name']='wins-cyrax';records[33]['name']='shot-cyrax';records[24]['name']='wins-sektor';records[42]['name']='rush-sektor';records[43]['name']='kano-swipe';records[35]['name']='sonya-bike';records[36]['name']='sonya-bike-voice'
    records.extend([dict(records[25]),dict(records[36]),dict(records[43]),dict(name='stryker-grenade-blast')])
    for n,name in ((18,'name-stryker'),(25,'wins-stryker'),(36,'shot-stryker'),(43,'rush-stryker')):records[n]=dict(name=name)
    records.extend(dict(name=n) for n in ('name-smoke','wins-smoke','shot-smoke','rush-smoke','stryker-zoom','stryker-zoom-throw'))
    assert len(records)==RUN_VOICE_BASE
    records.extend(dict(name='run-'+label.lower()) for label in run['voices'])
    assert len(records)==FOOTSTEP_BASE
    records.extend(dict(name='footstep-'+str(n)) for n in range(1,5))
    assert len(records)==JUMP_VOICE_BASE
    records.extend(dict(name='jump-'+label.lower() if label else 'jump-silent-robot') for label in jump['voices'])
    records.extend(dict(name=n) for n in ('flip-whoosh-player1','flip-whoosh-player2'))
    assert len(records)==VOICE_BASE
    records.extend(dict(name='attack-'+label.lower() if label else 'attack-silent-robot-'+str(n)) for n,label in enumerate(quick['voices']))
    assert len(records)==WASTED_BASE
    records.extend(dict(name='wasted-'+label.lower()) for label in wasted['voices'])
    encoded=[];segments=[];track_rules=[[255]*3 for _ in records]
    cache=OUT/'audio-cache';cache.mkdir(exist_ok=True)
    reference=OUT/'audio-reference';reference.mkdir(exist_ok=True)
    changed=[]
    for index,r in enumerate(records):
        a=None;source={}
        if VOICE_BASE<=index<WASTED_BASE and index-VOICE_BASE not in quick['reachable']:
            name=r['name'];r.clear();r.update(name=name,kind='omitted',bytes=0,samples=0,source_rule='Unreachable voice group2 or source gs_attack robot silence')
            encoded.append(b'');continue
        if index>=WASTED_BASE and index-WASTED_BASE not in wasted['reachable']:
            name=r['name'];r.clear();r.update(name=name,kind='omitted',bytes=0,samples=0,source_rule='Fixed roster does not use voice group2')
            encoded.append(b'');continue
        if index in (11,29,44,RUN_VOICE_BASE+2,JUMP_VOICE_BASE+2,JUMP_VOICE_BASE+jump['silent_group']):
            # No Cage slot or fatality controller exists in this roster.
            # Retain numeric IDs, but do not load unreachable inherited audio.
            name=r['name'];r.clear();r.update(name=name,kind='omitted',bytes=0,samples=0,
                source_rule='Fixed roster does not use voice group2' if index in (RUN_VOICE_BASE+2,JUMP_VOICE_BASE+2) else 'Native gs_jump robot group is silent (0xffff)' if index>=JUMP_VOICE_BASE else 'Omitted fighter/fatality controller is unreachable')
            encoded.append(b'');continue
        if index in effects:
            label=effects[index];a,source=bank.pcm(labels[label],rate=RATE);source.update(kind='sfx',event=label,source='SNDDATA/MK3SND.DAT')
        elif index in cds:
            number,sector,seconds=cds[index];track=tracks[number];assert track['mode']=='AUDIO'
            path=cue.parent/track['file']
            with path.open('rb') as f:f.seek(track['start']+sector*2352);raw=f.read(round(seconds*44100)*4)
            assert len(raw)>0 and len(raw)%4==0
            if index!=65:assert len(raw)==round(seconds*44100)*4
            a=np.frombuffer(subprocess.run(['ffmpeg','-v','error','-f','s16le','-ar','44100','-ac','2','-i','pipe:0',
                '-ac','1','-ar',str(RATE),'-f','s16le','-'],input=raw,capture_output=True,check=True).stdout,'<i2').astype(float)
            source=dict(kind='music' if index in (0,1,2,9,10) else 'sfx',source=track['file'],cd_track=number,cue_start_bytes=track['start'],cd_sector_offset=sector,
                source_rule='MKBONUS.C:winner_wait/plain wins' if index in NATIVE_FIGHTERS else 'MKMAIN.C:start_tune/gameplay excerpt' if index<3 else 'MKSOUND.H:CD track')
            source.update(source_segment_sha256=hashlib.sha256(raw).hexdigest(),source_segment_bytes=len(raw))
            if source['kind']=='sfx':
                used=np.flatnonzero(np.abs(a)>max(40,np.max(np.abs(a))*.003))
                if len(used):a=a[max(0,used[0]-RATE//100):min(len(a),used[-1]+RATE//10)]
        if a is None:
            encoded.append(old_blob[r['disk_offset']:r['disk_offset']+r['bytes']]);continue
        assert len(a)>0
        a*=60/max(1,float(np.max(np.abs(a))))
        fade=min(64,len(a)//2);a[:fade]*=np.linspace(0,1,fade);a[-fade:]*=np.linspace(1,0,fade)
        pcm=np.clip(np.rint(a)+128,0,255).astype(np.uint8).tobytes();pcm+=bytes([128])*((-len(pcm))%8)
        music=source['kind']=='music';codec='adpcm4-fast16' if music else 'adpcm2-precedent'
        key=hashlib.sha256(codec.encode()+pcm).hexdigest();cached=cache/(key+'.bin')
        if cached.exists():packed=cached.read_bytes()
        else:
            packed=b''.join(encode4_continuous(pcm[n:n+240000]) for n in range(0,len(pcm),240000)) if music else encode_precedent(pcm,2)
            cached.write_bytes(packed)
        decoded=b''.join(decode_adpcm4_fast16(packed[n:n+120000],len(packed[n:n+120000])*2) for n in range(0,len(packed),120000)) if music else decode_precedent(packed,2,len(pcm))
        (reference/(r['name']+'.pcm')).write_bytes(decoded)
        name=r['name'];r.clear();r['name']=name
        r.update(source,sample_rate=RATE,codec=codec,pcm_sha256=hashlib.sha256(pcm).hexdigest(),decoded_sha256=hashlib.sha256(decoded).hexdigest(),
                 bytes=len(packed),samples=len(pcm),seconds=len(pcm)/RATE,origin='supplied PS1 MK3')
        encoded.append(packed);changed.append(index)
    blob=bytearray();base=((len((OUT/'MK.DAT').read_bytes())+511)//512)*512;shared={};shared_bytes=0
    # Keep the established resident SFX ordering and music slot. New victim
    # voices live in framebuffer tails, with their disk bytes after the tracks.
    for i in range(3,WASTED_BASE):
        r=records[i];r['disk_offset']=len(blob);key=encoded[i]
        if r['kind']=='sfx' and key in shared:
            previous=shared[key];r['disk_offset']=records[previous]['disk_offset'];r['shared_with']=previous;shared_bytes+=len(key)
        else:
            blob.extend(key)
            if r['kind']=='sfx':shared[key]=i
        r['offset']=base+r['disk_offset']
    effect_table=base+len(blob)
    music_table=effect_table+6*len(records)
    resident=len(blob)+6*len(records)+48 # Eight validated six-byte music segments.
    from frame_tail_audio import place
    far_blob,far_regions=place(records,encoded,range(WASTED_BASE,len(records)),resident+sum(map(len,encoded[:3])))
    effects=b''.join(struct.pack('<IH',r['offset'],r['bytes']//2) if r['kind']=='sfx' else bytes(6) for r in records)
    blob.extend(effects);blob.extend(bytes(48));assert len(blob)==resident
    for i in range(3):
        records[i]['disk_offset']=len(blob);blob.extend(encoded[i])
    assert len(blob)==resident+sum(map(len,encoded[:3]))
    blob.extend(far_blob)
    slot=((base+resident+1023)//1024)*1024
    for i in range(3):records[i]['offset']=slot
    for i,r in enumerate(records):
        if r['kind']!='music':continue
        mine=[]
        for start in range(0,len(encoded[i]),120000):
            chunk=encoded[i][start:start+120000];assert len(chunk)%4==0
            mine.append(dict(address=r['offset']+start,quads=len(chunk)//4))
        # The stage tunes share one SPI slot: equal lengths give equal runs, stored once.
        first=next((k for k in range(len(segments)-len(mine)+1) if segments[k:k+len(mine)]==mine),len(segments))
        if first==len(segments):segments.extend(mine)
        track_rules[i]=[first,first+len(mine),first]
    music_metadata=b''.join(r['address'].to_bytes(3,'little')+(r['quads']*4).to_bytes(3,'little') for r in segments)
    assert len(music_metadata)==48
    blob[music_table-base:music_table-base+48]=music_metadata
    end=slot+max(r['bytes'] for r in records[:3]);assert end<61*65536
    world_slot=int(re.search(r'#define MK_WORLD_SLOT (\d+)UL',(OUT/'world_assets.h').read_text())[1]);assert end<=world_slot
    assert len({r['bytes'] for r in records[:3]})==1,'Unequal stage themes need per-track loading sizes'
    assert all(r['disk_offset']==resident+i*records[0]['bytes'] for i,r in enumerate(records[:3])), 'Stage music loader requires contiguous equal-sized tracks'
    assert track_rules[:11]==[[0,3,0]]*3+[[255,255,255]]*6+[[3,6,3],[6,8,6]], 'Compact native music selector requires the validated segment layout'
    (OUT/'AUDIO.DAT').write_bytes(blob)
    header=(OUT/'audio_assets.h').read_text()
    # Inherited MK1 metadata must describe the bank we actually resampled.
    header=re.sub(r'(#define MK_AUDIO_RATE )\d+',r'\g<1>'+str(RATE),header)
    header+='\n#define MK_FIGHT_MUSIC_BYTES %dUL\n'%records[0]['bytes']
    header=re.sub(r'(#define AUDIO_SFX_COUNT )\d+',r'\g<1>'+str(len(records)),header)
    for name,value in [('MK_AUDIO_BASE',base),('MK_AUDIO_BYTES',len(blob)),('MK_AUDIO_RESIDENT_BYTES',resident),('MK_MUSIC_SLOT',slot)]:
        header=re.sub(r'(#define '+name+r' )\d+UL',r'\g<1>'+str(value)+'UL',header)
    replacements={
        'mk_audio_offsets':'static const u32 mk_audio_offsets[] PROGMEM={'+','.join(str(r['offset'])+'UL' for r in records)+'};',
        'mk_audio_lengths':'static const u32 mk_audio_lengths[] PROGMEM={'+','.join(str(r['bytes'])+'UL' for r in records[:3])+'};',
        'mk_audio_disk_offsets':'static const u32 mk_audio_disk_offsets[] PROGMEM={'+','.join(str(r['disk_offset'])+'UL' for r in records[:3])+'};',
        'mk_music_segments':'#define MK_MUSIC_SEGMENT_TABLE %dUL'%music_table,
        'mk_music_tracks':'static const u8 mk_music_tracks[][3] PROGMEM={'+','.join('{'+','.join(map(str,r))+'}' for r in track_rules[:11])+'};',
        'mk_effects':'#define MK_EFFECT_TABLE %dUL'%effect_table}
    lines=header.splitlines()
    for i,line in enumerate(lines):
        for name,replacement in replacements.items():
            if re.search(r'\b'+name+r'\[',line) or name=='mk_effects' and line.startswith('#define MK_EFFECT_TABLE '):lines[i]=replacement;break
    # The five-fighter roster cannot use the inherited spear-pull slot.
    lines=[line for line in lines if not line.startswith('#define MK_SPEAR_PULL_SFX ')]
    lines=[line for line in lines if not line.startswith('#define MK_FIGHT_SFX ')]
    lines.extend(['#define MK_FIGHT_SFX 65','#define MK_GRENADE_BLAST_SFX 68','#define MK_KANO_SWIPE_SFX 67','#define MK_SONYA_BIKE_SFX 35','#define MK_SONYA_BIKE_VOICE_SFX 66','#define MK_SONYA_LEG_SFX 45','#define MK_ZOOM_SFX 73','#define MK_ZOOM_THROW_SFX 74','#define MK_LIU_BIKE_SFX 50\n#define MK_SKY_DOWN_SFX 51\n#define MK_SKY_HIT_SFX 52\n#define MK_CLONE_BURST_SFX 54\n#define MK_CLONE_FREEZE_SFX 55','#define MK_ROCKET_CAST_SFX 56','#define MK_ROCKET_FIRE_SFX 57','#define MK_ROCKET_BOOM_SFX 59','#define MK_ARM_SFX 60','#define MK_BOMB_CLANG_SFX 63','#define MK_SMOKE_SFX 69'])
    (OUT/'audio_assets.h').write_text('\n'.join(lines)+'\n')
    with (OUT/'audio_assets.h').open('a') as h:h.write(f'#define MK_RUN_VOICE_BASE {RUN_VOICE_BASE}\n#define MK_FOOTSTEP_BASE {FOOTSTEP_BASE}\n#define MK_JUMP_VOICE_BASE {JUMP_VOICE_BASE}\n#define MK_JUMP_SILENT_GROUP {jump["silent_group"]}\n#define MK_NATIVE_MUSIC_LAYOUT 1\n#define MK_FLIP_WHOOSH_BASE {flip_base}\n#define MK_QUICK_VOICE_BASE {VOICE_BASE}\n')
    assert len(far_regions)==2
    with (OUT/'audio_assets.h').open('a') as h:
        h.write(f'#define MK_WASTED_VOICE_BASE {WASTED_BASE}\n')
        for n,r in enumerate(far_regions):
            for field in ('disk_offset','address','bytes'):
                h.write(f'#define MK_VOICE_REGION{n}_{field.upper()} {r[field]}UL\n')
    report=dict(sample_rate=RATE,base=base,bytes=len(blob),resident_bytes=resident,music_slot=slot,end=end,shared_sample_bytes_saved=shared_bytes,
        far_voice_regions=far_regions,far_voice_bytes=len(far_blob),wasted_audio=wasted,contiguous_end=end,
        free_before_framebuffers=61*65536-end,clips=records,segments=segments,tracks=track_rules,ps1_clip_indices=changed,
        segment_table=dict(format="u24-position/u24-remaining",address=music_table,disk_offset=music_table-base,bytes=48,records=8,sha256=hashlib.sha256(music_metadata).hexdigest()),
        effect_table=dict(address=effect_table,disk_offset=effect_table-base,bytes=len(effects),record_bytes=6,sha256=hashlib.sha256(effects).hexdigest()),
        wmd_sha256=hashlib.sha256(bank.wmd).hexdigest(),dat_sha256=hashlib.sha256(bank.data).hexdigest(),lcd_validation=lcds,
        limitations='Mono/resampled/recompressed. Music uses looping excerpts. PS1 ADSR/reverb/sequencer are not emulated. Disabled Cage/fatality slots are empty; identical compressed effects share storage. Victim voices occupy only unused framebuffer tails and are appended inside the single UZE payload.')
    (OUT/'audio.json').write_text(json.dumps(report,indent=2)+'\n');disc.file.close()
    print(json.dumps(dict(ps1_audio_clips=len(changed),audio_bytes=len(blob),resident_bytes=resident)))

if __name__=='__main__':main()
