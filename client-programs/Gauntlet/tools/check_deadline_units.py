"""AVR checks of persistent HUD glyphs and packed sound dispatch."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/deadline-optimization'
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
def section(file,name):
    s=(root/file).read_text();a=s.index('.section '+name+',');b=s.find('.section ',a+1)
    return s[a:b if b>=0 else len(s)]
(out/'hud-cache.S').write_text('#define HUD_COUNT r17\n'+section('foreground.S','.bss.hud_glyph_cache').split('#endif')[0]+section('foreground.S','.text.HudDraw').split('#undef HUD_COUNT')[0])
s=(root/'audio/game_audio.h').read_text();a=s.index('#define SFX_TELEPORT');b=s.index('void GameAudioStart',a)
header=s[a:b]+(root/'audio/nes_audio.h').read_text()
(out/'sound-reference.inc').write_text(header+'\nextern const u8 *effect;extern u8 effect_mask,effect_wait,effect_state[8],game_sfx,SpeechEnabled;\nvoid SpeechStart(u8);\n')
s=(out/'before/game_audio.c').read_text();a=s.index('void GameSound(');b=s.index('extern u8 EffectByte',a)
reference=s[a:b].replace('void GameSound(','void ReferenceGameSound(',1)
s=(root/'audio/game_audio.c').read_text();a=s.index('static const struct');b=s.index('#else',a)
(out/'sound-functions.inc').write_text(reference+s[a:b])
(out/'sound.S').write_text(section('hot-orchestration.S','.text.GameSound').replace('#endif','')+section('video-init.S','.text.GameHurtVoice').split('#endif')[0]+section('frame-helpers.S','.text.PlayerHurt').split('#endif')[0])
reports={}
for name,test,assembly,count in [('hud-cache','hud_cache_test.c','hud-cache.S',8192),('sound','sound_dispatch_test.c','sound.S',14848)]:
    elf=base+'/build/deadline-optimization/'+name+'.elf'
    subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-mcall-prologues','-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',base+'/tests/'+test,base+'/build/deadline-optimization/'+assembly,'-o',elf],check=True)
    p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n",(unsigned char)passed,(unsigned short)failure,(unsigned short)cases'],text=True,capture_output=True,timeout=180)
    (out/(name+'.log')).write_text(p.stdout+p.stderr);p.check_returncode()
    assert re.search(r'RESULT 1 0 '+str(count)+r'\b',p.stdout),p.stdout+p.stderr
    reports[name]=dict(passed=True,cases=count)
(out/'units.json').write_text(json.dumps(reports,indent=2)+'\n');print(reports)
