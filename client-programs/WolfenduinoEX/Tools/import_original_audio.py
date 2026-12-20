"""Import locally owned Wolf3D WL6 audio; render original AdLib offline.

Reads GOG resources without modifying them. Original PCM/IMF and provenance are
kept in build/original-audio; mapped WAV replacements go in Assets/Audio.
Requires a native C compiler, FFmpeg, and NumPy. Nuked OPL3 is tool-only LGPL.
"""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,struct,subprocess,wave
import numpy as np
import make_wolfpak as pak
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/original-audio'
RATE=15180

def wav(path,pcm,rate,width):
    path.parent.mkdir(parents=True,exist_ok=True)
    with wave.open(str(path),'wb') as f:
        f.setnchannels(1);f.setsampwidth(width);f.setframerate(rate);f.writeframes(pcm)

def extract_vswap(data):
    count,sprites,start=struct.unpack_from('<HHH',data)
    if not 0<sprites<start<count:raise ValueError('Invalid VSWAP header')
    offsets=struct.unpack_from(f'<{count}I',data,6)
    sizes=struct.unpack_from(f'<{count}H',data,6+count*4)
    def page(i):
        if not start<=i<count or not offsets[i] or offsets[i]+sizes[i]>len(data):raise ValueError('Invalid sound page')
        return data[offsets[i]:offsets[i]+sizes[i]]
    directory=page(count-1)
    if len(directory)%4:raise ValueError('Invalid digitized directory')
    sounds=[]
    for first,length in struct.iter_unpack('<HH',directory):
        parts=[];remaining=length;i=start+first
        while remaining:
            if i>=count-1:raise ValueError('Sample overlaps directory')
            chunk=page(i);parts.append(chunk[:remaining]);remaining-=min(remaining,len(chunk));i+=1
        sounds.append(b''.join(parts))
    return sounds

def audio_chunks(header,data):
    if len(header)%4:raise ValueError('Invalid AUDIOHED')
    offsets=struct.unpack('<'+'I'*(len(header)//4),header)
    chunks=[]
    for a,b in zip(offsets,offsets[1:]):
        if a>b or b>len(data):raise ValueError('Invalid audio bounds')
        chunks.append(data[a:b])
    return chunks

def main():
    p=argparse.ArgumentParser();p.add_argument('--game-dir',type=Path,default=Path('C:/Program Files (x86)/GOG Galaxy/Games/Wolfenstein 3D'))
    p.add_argument('--sfx-only',action='store_true',help='Refresh SFX, preserving validated existing music WAVs')
    args=p.parse_args();OUT.mkdir(parents=True,exist_ok=True)
    mapping=json.loads((ROOT/'Tools/wolf_original_audio.json').read_text())
    sources={n:(args.game_dir/n).read_bytes() for n in ('VSWAP.WL6','AUDIOHED.WL6','AUDIOT.WL6')}
    samples=extract_vswap(sources['VSWAP.WL6']);chunks=audio_chunks(sources['AUDIOHED.WL6'],sources['AUDIOT.WL6'])
    assert len(samples)==46 and len(chunks)==288,'Requires registered WL6 data'
    cc=os.environ.get('HOST_CC','C:/MinGW/bin/gcc.exe' if os.name=='nt' else 'cc')
    env=dict(os.environ);env['PATH']=str(Path(cc).parent)+os.pathsep+env.get('PATH','')
    exe=OUT/('render_opl.exe' if os.name=='nt' else 'render_opl')
    subprocess.run([cc,'-O2',str(ROOT/'Tools/render_opl.c'),str(ROOT/'Tools/vendor/nuked-opl3/opl3.c'),'-o',str(exe)],check=True,env=env)
    ffmpeg=shutil.which('ffmpeg');assert ffmpeg,'FFmpeg is required for filtered resampling'
    def render(mode,source,dest):
        pcmfile=OUT/'render.pcm'
        run=subprocess.run([str(exe),mode,str(source),str(pcmfile)],check=True,capture_output=True,text=True,env=env)
        raw=subprocess.run([ffmpeg,'-v','error','-f','s16le','-ar','45540','-ac','1','-i',str(pcmfile),'-ar',str(RATE),'-f','s16le','-'],check=True,capture_output=True).stdout
        values=np.frombuffer(raw,'<i2').astype(np.float64)
        peak=float(np.max(np.abs(values)));assert peak>0,f'Silent render: {source}'
        # Common peak ceiling leaves headroom in the 8-bit ADPCM source.
        gain=(0.50 if mode=='sfx' else 0.80)*32767/peak
        pcm=np.rint(values*gain).clip(-32768,32767).astype('<i2').tobytes()
        wav(dest,pcm,RATE,2)
        boundaries=[round(int(n)/3) for n in run.stdout.split()]
        return dict(frames=len(pcm)//2,rate=RATE,peak_gain=gain,boundaries=boundaries)
    report=dict(game_directory=str(args.game_dir),sources={n:hashlib.sha256(d).hexdigest() for n,d in sources.items()},digitized_count=len(samples),sfx=[],music=[])
    if args.sfx_only:
        previous=json.loads((OUT/'import.json').read_text())
        assert previous['sources']==report['sources'],'Source files changed; run a full import'
        assert len(previous['music'])==23
        for row in previous['music']:
            assert hashlib.sha256((ROOT/row['wav']).read_bytes()).hexdigest()==row['sha256']
        report['music']=previous['music']
    for i,pcm in enumerate(samples):wav(OUT/'digitized'/f'{i:02}.wav',pcm,7000,1)
    names=pak._parse_patch_table_stream_names((ROOT/'DataHeaders/Data_Audio.h').read_text(),'Data_Audio.h')[20:]
    for name in dict.fromkeys(names):
        event=name.removeprefix('wolf_sfx_');dest=ROOT/'Assets/Audio/sfx'/f'{event}.wav'
        if event in mapping['digitized']:
            index=mapping['digitized'][event];pcm=samples[index]
            # Leave headroom for the modulo accumulator in the 2-bit decoder.
            values=(np.frombuffer(pcm,np.uint8).astype(float)-128)*0.8*256
            wav(dest,np.rint(values).astype('<i2').tobytes(),7000,2)
            row=dict(event=event,kind='digitized',index=index,frames=len(pcm),rate=7000,peak_gain=0.8)
        else:
            index=mapping['sound_ids'][event];source=OUT/'adlib'/f'{event}.bin';source.parent.mkdir(exist_ok=True);source.write_bytes(chunks[87+index])
            row=dict(event=event,kind='original AdLib',index=index,**render('sfx',source,dest))
        row['wav']=str(dest.relative_to(ROOT));row['sha256']=hashlib.sha256(dest.read_bytes()).hexdigest();report['sfx'].append(row)
        print(f'SFX {event}: {row["kind"]}',flush=True)
    for event,index in mapping['music_ids'].items():
        source=OUT/'imf'/f'{event}.imf';source.parent.mkdir(exist_ok=True)
        data=chunks[261+index];size=struct.unpack_from('<H',data)[0]
        assert size%4==0 and size+2<=len(data)
        source.write_bytes(data[:size+2])
    for slot,event in ([] if args.sfx_only else mapping['music_slots'].items()):
        source=OUT/'imf'/f'{event}.imf';dest=ROOT/'Assets/Audio/music'/f'{slot}.wav'
        row=render('imf',source,dest)
        # Keep initial chip attack as intro; loop the subsequent complete pass.
        loop=row['boundaries'][0];assert 0<loop<row['frames']
        dest.with_suffix('.json').write_text(json.dumps(dict(loop_sample=loop,rate=RATE,source=event))+'\n')
        report['music'].append(dict(slot=slot,event=event,index=mapping['music_ids'][event],wav=str(dest.relative_to(ROOT)),sha256=hashlib.sha256(dest.read_bytes()).hexdigest(),**row))
        print(f'Music {slot}: {event}, {row["frames"]/RATE:.2f}s (intro + full loop)',flush=True)
    (OUT/'import.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f'Imported {len(report["sfx"])} unique effects and {len(report["music"])} music slots.')

if __name__=='__main__':main()
