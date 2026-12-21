"""AVR C-oracle checks for audio and HUD hot-path orchestration."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/hot-asm';out.mkdir(exist_ok=True)
s=(out/'before/game_audio.c').read_text();a=s.index('void GameAudioTick(')
(out/'audio-reference.inc').write_text(s[a:].replace('void GameAudioTick(','void ReferenceGameAudioTick(',1))
s=(root/'Gauntlet.c').read_text();a=s.index('    if(!hud_valid)join_notice=0;');b=s.index('\n#endif\n}',a)
reference=s[a:b].replace('(!hud_valid||','(hud_valid!=1||')
union='(hud_glyph_count>=1 && hud_glyph_count<=10 || hud_glyph_count>=11 && hud_glyph_count<=13 && hud_health==(u16)(health+1) && hud_glyph_ids[(s240_hud_map[4]>>2)-50]!=0)'
reference=reference.replace('RenderCheckpoint(14);','RenderCheckpoint(hud_valid==1 && !player_notice && '+union+' && hud_inventory==((player_keys<<4)|player_bombs) && hud_treasure==treasure ? 10 : 18);')
(out/'hud-reference.inc').write_text('static void HudUpdateReference(void){\n'+reference+'\n}\n')
s=(root/'foreground.S').read_text();a=s.index('.section .text.GameMusicDecode,');b=s.index('.section ',a+1)
(out/'music.S').write_text(s[a:b])
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/');elf=base+'/build/hot-asm/oracle.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-mcall-prologues',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-DGAUNTLET_TAS_COMPAT=0',
 base+'/tests/hot_orchestration_test.c',base+'/hot-orchestration.S',base+'/build/hot-asm/music.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],
 text=True,capture_output=True,timeout=180)
(out/'oracle.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 81920\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,audio_cases=65536,hud_cases=16384,ordered_spi_and_calls=True,
            paused_speech_and_channels=True,music_loops_and_bank_carry=True,hud_snapshots_across_handoffs=True)
(out/'oracle.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
