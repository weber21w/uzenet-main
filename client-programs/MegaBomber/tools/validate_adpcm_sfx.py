#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile
R=Path(__file__).resolve().parents[1]
sfx=['bell','pickup','explode1','explode2','explode3','bounce','kick','plant','pause','select','back','cursor','teleport','cartmove','cartstop','jump']
archived=['teleport2','sb5-81']
voices=['stuckvoice','hurryupvoice','drawgamevoice','deathvoice','throwvoice']
assert {p.stem for p in (R/'data/sfx').glob('*.wav')}==set(sfx+archived) and not (R/'data/sfx/throw.wav').exists()
assert {p.stem for p in (R/'data/voice').glob('*.wav')}==set(voices)
with tempfile.TemporaryDirectory() as td:
    dat=Path(td)/'a.dat'; inc=Path(td)/'a.inc'
    subprocess.check_call(['python3',str(R/'tools/build_adpcm_music.py'),'--data-dir',str(R/'data/music'),'--sfx-dir',str(R/'data/sfx'),'--voice-dir',str(R/'data/voice'),'--output',str(dat),'--header',str(inc)],stdout=subprocess.DEVNULL)
    assert dat.read_bytes()==(R/'data/MBADPCM.DAT').read_bytes(); assert inc.read_bytes()==(R/'data/adpcm_music.inc').read_bytes()
ac=(R/'adpcm_audio.c').read_text(); asm=(R/'scanlineMixer/soundMixerSpiRamAdpcm.s').read_text(); logic=(R/'logic.h').read_text(); gui=(R/'gui.h').read_text()
expected={'BELL':(500,10),'PICKUP':(220,4),'EXPLODE1':(650,9),'EXPLODE2':(650,9),'EXPLODE3':(650,9),'BOUNCE':(140,5),'KICK':(250,5),'PLANT':(70,3),'PAUSE':(300,10),'SELECT':(160,4),'BACK':(160,4),'CURSOR':(40,1),'TELEPORT':(350,6),'CARTMOVE':(80,2),'CARTSTOP':(100,5),'JUMP':(180,6)}
for k,(ms,p) in expected.items(): assert f'SFXDEF({k},{ms},{p})' in ac,k
vexp={'STUCK':(650,6),'HURRYUP':(700,10),'DRAWGAME':(900,10),'DEATH':(420,15),'THROW':(180,4)}
for k,(ms,p) in vexp.items(): assert f'VOICEDEF({k},{ms},{p})' in ac,k
assert 'volatile u8 spiram_adpcm_music_fifo[2];' in ac and 'volatile u8 spiram_adpcm_sfx_fifo[2];' in ac and 'mix_buf' not in ac
assert '.extern spiram_adpcm_music_fifo' in asm and '.extern spiram_adpcm_sfx_fifo' in asm and 'SPDR_IO' in asm
assert 'aux_protect_left' in ac and 'clip_may_start' in ac and 'trigger_aux' in ac
assert 'MB_SFX_THROW' not in ac+logic and 'MbAdpcmTriggerVoice(MB_VOICE_THROW,255,true);' in logic
for t in ['MB_SFX_KICK','MB_SFX_BOUNCE','MB_SFX_PICKUP','MB_SFX_TELEPORT']: assert t in logic,t
assert 'MB_SFX_TELEPORT2' not in (R/'adpcm_sfx_ids.h').read_text() and 'MB_SFX_SB5_81' not in (R/'adpcm_sfx_ids.h').read_text()
for t in ['MB_SFX_PAUSE','MB_SFX_SELECT','MB_SFX_BACK','MB_SFX_CURSOR']: assert t in gui,t
assert 'MB_SFX_SB5_81' not in logic+gui
print('PASS: 16 live SFX + 5 voices regenerate byte-identically; TELEPORT2/SB5_81 remain archived but non-resident')
print('PASS: music and one shared prioritized/protected SFX/voice channel decode directly in scanline assembly')
