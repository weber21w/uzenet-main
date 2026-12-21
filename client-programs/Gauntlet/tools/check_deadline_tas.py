"""Protected TAS input sections retain the original instructions."""
import json,shlex,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/deadline-optimization'
prefix=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
lines=(root/'build/health-clock/build.log').read_text().splitlines()
files={
 'monsters.c':['HealthTick','DemonFire','Move','MonstersTick','FireballsTick','PlayerTick','ShotsTick','PlayerHurt','StateCopy','FireballPut','LobWrite','Damage','EraseObject','BumpObject','CollectAt','Touch','CollectGhost','InitContents','EraseDoor','DoorNeighbor','OpenKeyDoors','OpenNextDoor','PlayerResults'],
 'Gauntlet.c':['PlayerSpritesDraw','Prepare','LoadWorld','HeroesLoad','PauseTransfer'],
 'actor-probes.S':['MoveMask','PlayerObstruction','Get','Put','PlayerRelink','ObjectFree','ContactAt'],
 'foreground.S':['PlayerSpritesRestore','HudDraw','HeroSlots','ComposeProjectile','DrawShots','ActorTimers'],
 'video-init.S':['ComposeHeroRow','ReadDescriptors','NesCachePair'],
 'audio/game_audio.c':['GameSound','GameAudioTick','GameAudioStart','GameHurtVoice'],
 'nes-cache.S':['NesCache','NesCacheAccess']}
sizes={}
for file,sections in files.items():
    args=shlex.split(next(s for s in lines if ' -c ../'+file+' ' in s))
    args=[x.replace('-DGAUNTLET_TAS_COMPAT=0','-DGAUNTLET_TAS_COMPAT=1').replace('-DGAUNTLET_PASSWORDS=0','-DGAUNTLET_PASSWORDS=1').replace('-DGAUNTLET_BL5=1','-DGAUNTLET_BL5=0') for x in args]
    args+=['-I../audio','-DPF_USE_LSEEK=1']
    before=out/'before'/Path(file).name
    if not before.exists():before=out/'pre-persistent'/Path(file).name
    objects=[]
    for label,source in [('before',before),('after',root/file)]:
        command=args[:];command[command.index('-c')+1]=str(source)
        obj=out/(Path(file).stem+'-tas-'+label+'.o');command[command.index('-o')+1]=str(obj)
        p=subprocess.run(command,cwd=root/'default',text=True,capture_output=True)
        (out/(Path(file).stem+'-tas-'+label+'.log')).write_text(p.stdout+p.stderr);p.check_returncode();objects.append(obj)
    for name in sections:
        blobs=[]
        for label,obj in zip(['before','after'],objects):
            path=out/(name+'-tas-'+label+'.bin')
            subprocess.run([str(prefix/'avr-objcopy.exe'),'-O','binary','-j','.text.'+name,str(obj),str(path)],check=True);blobs.append(path.read_bytes())
        assert blobs[0] and blobs[0]==blobs[1],(file,name,len(blobs[0]),len(blobs[1]))
        sizes[name]=len(blobs[0])
r=dict(passed=True,tas_sections_byte_identical=sizes)
(out/'tas-proof.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
