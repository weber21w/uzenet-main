"""Protected TAS audio/collision input sections remain byte-identical."""
import json,shlex,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/hot-asm'
prefix=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
lines=(out/'build.log').read_text().splitlines();sizes={}
for file,sections in [('actor-probes.S',['MoveMask','PlayerObstruction']),('audio/game_audio.c',['GameAudioTick','GameAudioStart'])]:
    line=next(s for s in lines if ' -c ../'+file+' ' in s)
    args=shlex.split(line);args=[x.replace('-DGAUNTLET_TAS_COMPAT=0','-DGAUNTLET_TAS_COMPAT=1') for x in args]
    args+=['-I../audio'];objects=[]
    for label,path in [('before',out/'before'/Path(file).name),('after',root/file)]:
        command=args[:];command[command.index('-c')+1]=str(path)
        target=out/(Path(file).stem+'-tas-'+label+'.o');command[command.index('-o')+1]=str(target)
        subprocess.run(command,cwd=root/'default',check=True,capture_output=True);objects.append(target)
    for name in sections:
        contents=[]
        for label,obj in zip(('before','after'),objects):
            target=out/f'{name}-tas-{label}.bin'
            subprocess.run([str(prefix/'avr-objcopy.exe'),'-O','binary','-j','.text.'+name,str(obj),str(target)],check=True)
            contents.append(target.read_bytes())
        assert contents[0] and contents[0]==contents[1],name;sizes[name]=len(contents[0])
result=dict(passed=True,tas_sections_byte_identical=sizes)
(out/'tas-hot.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
