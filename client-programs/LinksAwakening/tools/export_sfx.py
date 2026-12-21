"""Run the original SFX driver offline and store frame-timed oscillator commands.
Music retains its live register state while these commands borrow one channel.
"""
import json,os,shutil,subprocess
from pathlib import Path
from export_music import GB,call,encode
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/combat'
EFFECTS=[('MOVE',0,0x0a),('VALIDATE',0,0x13),('PAGE',0,0x15),('PUSH',0,0x3e),('JUMP',0,0x0d),('HIT',0,3),('SWORD',2,2),('HURT',1,3),('POKE',0,7),('TREASURE',0,1),('CUT',2,5),('SMASH',2,9),('RUPEE',1,5),('HEART',1,6),('FLAP',2,0x2d),('BUZZ',2,0x1c),('SPLASH',0,0x0e),('POWDER',0,5),('BURN',0,0x2f)]
EFFECTS.append(('SHIELD',0,0x16))
LIMITS={} # Repeating source effects may explicitly end at their retrigger cadence.
def main():
    exe=OUT/'render_sfx.exe'
    compiler=shutil.which('gcc') or ('C:/mingw32/bin/gcc.exe' if os.name=='nt' else 'cc')
    subprocess.run([compiler,'-std=c99','-O2',str(ROOT/'tools/render_sfx.c'),str(ROOT/'registers.c'),str(ROOT/'stream.c'),'-o',str(exe)],check=True)
    rom=(ROOT/'assets/linksawakening.gbc').read_bytes();data=bytearray();records=[]
    effects=EFFECTS+([('FAIRY',1,1),('FALL',0,8),('ARROW',2,0x0a),('BUMP',0,0x0b),('EXPLODE',2,0x13),('BARK',1,0x18),('TORCH',2,0x12),('SWITCH',1,0x0e)] if OUT.name=='combat' else [])
    reference=bytearray()
    for name,channel,request in effects:
        g=GB(rom);call(g,0x4000,0x1f);initial=[(a&255,v) for _,a,v in g.audio_writes];g.mem[0xfffe]=1
        g.mem[(0xd360,0xd370,0xd378)[channel]]=request;frames=[]
        for i in range(240):
            g.audio_writes=[];call(g,0x4006,0x1f)
            frames.append((initial if i==0 else [])+[(a&255,v) for _,a,v in g.audio_writes])
        temp=OUT/'sfx-source.gbr';temp.write_bytes(encode(frames,239))
        raw=subprocess.check_output([str(exe),str(temp),'240']);assert len(raw)==240*28
        start,size=(0,4) if channel==0 else (4,21) if channel==1 else (25,3)
        values=[raw[i*28+start:i*28+start+size] for i in range(240)]
        audible=lambda v: v[3] if channel==0 else v[2] and v[3] if channel==1 else v[1]
        assert any(audible(v) for v in values),(name,raw[:28].hex(),frames[:2])
        end=max(i for i,v in enumerate(values) if audible(v))+1
        if name in LIMITS:end=min(end,LIMITS[name])
        assert end<239,(name,'did not end')
        record=dict(name=name,channel=channel,request=request,offset=len(data),frames=end,reference_offset=len(reference))
        reference.extend(b''.join(values[:end]))
        if channel==1:
            wave=values[0][4:20]
            assert all(v[4:20]==wave for v in values[:end]),(name,'Variable waveform needs a stream codec')
            data.extend(wave)
            data.extend(b''.join(v[:2]+bytes([v[2]|(128 if v[20] else 0)])+v[3:4] for v in values[:end]))
            record['wave_prefix']=16
        else:data.extend(b''.join(values[:end]))
        records.append(record)
    base=0xf4e0 if OUT.name=='combat' else 0
    bank=0 if OUT.name=='combat' else 1
    assert len(data)<=(0xb20 if OUT.name=='combat' else 0x1000),'Effects overlap the next SPI asset'
    (OUT/'sfx-frames.bin').write_bytes(reference)
    (OUT/'SFX.DAT').write_bytes(data);(OUT/'sfx.json').write_text(json.dumps(records,indent=2))
    header=f'#define SFX_BYTES {len(data)}U\n#define SFX_BASE {base}U\n#define SFX_BANK {bank}U\n'
    header+=''.join(f'#define SFX_{r["name"]} {i}\n' for i,r in enumerate(records))
    header+='typedef struct { u16 offset; u8 frames,channel; } SfxRecord;\n'
    common=[r for r in records if r['name']!='SWITCH']
    header+='static const SfxRecord sfx_index[] PROGMEM={'+','.join('{'+f'{r["offset"]},{r["frames"]},{r["channel"]}'+'}' for r in common)
    for r in records:
        if r['name']=='SWITCH':
            # Root has only two free flash bytes. Its unused private effect
            # stays in the shared payload without adding a Root lookup entry.
            header+='\n#if CHAIN_IMAGE == 6\n,'+'{'+f'{r["offset"]},{r["frames"]},{r["channel"]}'+'}\n#endif\n'
    header+='};\n'
    (OUT/'sfx.h').write_text(header);print('SFX bytes',len(data),'frames',sum(r['frames'] for r in records))
if __name__=='__main__':main()

