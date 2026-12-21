"""Conservative identity for deterministic AVR rules, assets and build paths."""
import hashlib,json,os

def identity(root,payload,full_roster=None,height=128,source_records=None):
    digest=hashlib.sha256(b'SFA2 lockstep 1\0')
    if source_records is None:
        source_records=((p.relative_to(root/'fifo_display').as_posix(),p.read_bytes())
                        for p in sorted((root/'fifo_display').rglob('*')) if p.is_file())
    for name,data in source_records:
        digest.update(name.encode()+b'\0'+data)
    digest.update(payload)
    digest.update((full_roster if full_roster is not None else os.environ.get('SFA2_FULL_ROSTER','0')).encode())
    default_asm='1' if height==128 and os.environ.get('SFA2_PLAYABLE','1')=='1' else '0'
    defaults={'SFA2_CUSTOM_KERNEL':'1','SFA2_ASM_AUDIO':'1','SFA2_ASM_BUS':'1','SFA2_ASM_NETWORK':'1','SFA2_ROLLBACK':'1','SFA2_ASM_ROW':default_asm,'SFA2_ASM_SPAN':default_asm,'SFA2_PIPELINED_BG':default_asm}
    profile={key:os.environ.get(key,value) for key,value in sorted(defaults.items())}
    profile['SFA2_ASM_AUDIO_EVENTS']=os.environ.get('SFA2_ASM_AUDIO_EVENTS',profile['SFA2_ASM_AUDIO'])
    profile['SFA2_ASM_NET_SESSION']=os.environ.get('SFA2_ASM_NET_SESSION',profile['SFA2_ASM_NETWORK'])
    profile['SFA2_ASM_DISK']=os.environ.get('SFA2_ASM_DISK','1')
    profile['SFA2_ASM_SEQUENCE_DISPATCH']=os.environ.get('SFA2_ASM_SEQUENCE_DISPATCH','1')
    profile['SFA2_ASM_FAT_FILE']=os.environ.get('SFA2_ASM_FAT_FILE','1')
    profile['SFA2_ASM_FAT_MOUNT']=os.environ.get('SFA2_ASM_FAT_MOUNT',profile['SFA2_ASM_FAT_FILE'])
    profile['SFA2_ASM_LOADER']=os.environ.get('SFA2_ASM_LOADER','1')
    profile['SFA2_ASM_PRESENTATION']=os.environ.get('SFA2_ASM_PRESENTATION','1')
    profile['SFA2_ASM_SCENE']=os.environ.get('SFA2_ASM_SCENE',profile['SFA2_ASM_PRESENTATION'])
    profile['SFA2_ASM_MAIN']=os.environ.get('SFA2_ASM_MAIN',profile['SFA2_ASM_SCENE'])
    profile['SFA2_ASM_GAME_CORE']=os.environ.get('SFA2_ASM_GAME_CORE',profile['SFA2_ASM_MAIN'])
    profile['SFA2_ASM_COMMANDS']=os.environ.get('SFA2_ASM_COMMANDS',profile['SFA2_ASM_GAME_CORE'])
    profile['SFA2_ASM_SEQUENCE_EXEC']=os.environ.get('SFA2_ASM_SEQUENCE_EXEC',profile['SFA2_ASM_COMMANDS'])
    profile['SFA2_ASM_COMBAT_SUPPORT']=os.environ.get('SFA2_ASM_COMBAT_SUPPORT',profile['SFA2_ASM_SEQUENCE_EXEC'])
    profile['SFA2_ASM_HIT_RESOLUTION']=os.environ.get('SFA2_ASM_HIT_RESOLUTION',profile['SFA2_ASM_COMBAT_SUPPORT'])
    profile['SFA2_ASM_THROWS']=os.environ.get('SFA2_ASM_THROWS',profile['SFA2_ASM_HIT_RESOLUTION'])
    profile['SFA2_ASM_GAME_SCHEDULER']=os.environ.get('SFA2_ASM_GAME_SCHEDULER',profile['SFA2_ASM_THROWS'])
    profile['SFA2_ASM_STEP_FINISH']=os.environ.get('SFA2_ASM_STEP_FINISH',profile['SFA2_ASM_GAME_SCHEDULER'])
    profile['SFA2_ASM_STEP_PREPARE']=os.environ.get('SFA2_ASM_STEP_PREPARE',profile['SFA2_ASM_GAME_SCHEDULER'])
    profile['SFA2_ASM_STEP_FIGHTER']=os.environ.get('SFA2_ASM_STEP_FIGHTER','1'if profile['SFA2_ASM_STEP_PREPARE']=='1'and profile['SFA2_ASM_STEP_FINISH']=='1'else'0')
    digest.update(b'\0'+json.dumps(profile,sort_keys=True,separators=(',',':')).encode())
    return digest.digest()[:4]
