#!/usr/bin/env python3
"""Run the actual AVR ROM in CUzeBox; optionally connect two cores by UART pipes."""
from pathlib import Path
import os,re,struct,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
EMU=Path(os.environ.get('CUZEBOX_ROOT','/home/datastream/dev/cuzebox-ex'))
WORK=ROOT/'build/emulator'

def build(online=False,features=False,audio=False,tactics=False,stats=False,rules=False,baseball=False):
    WORK.mkdir(parents=True,exist_ok=True)
    makeflags=subprocess.check_output(['make','-s','SOCCER_UART_BAUD='+os.environ.get('SOCCER_UART_BAUD','57600'),'--eval=print:;@echo $(COMMON)','print'],cwd=ROOT,text=True).strip().split()
    subprocess.run(['avr-g++',*makeflags,'-std=gnu++11','-Wno-invalid-offsetof','-c',str(ROOT/'tests/layout.cpp'),'-o',str(WORK/'layout.o')],cwd=ROOT,check=True)
    subprocess.run(['avr-objcopy','-O','binary','-j','.rodata.layout',str(WORK/'layout.o'),str(WORK/'layout.bin')],check=True)
    names='FRAMECOUNT GAMESTATE RENDERER MENU PEOPLE ENG_ADDR_SIZE MODE CONNECTING TEAMS TEAM_SIZE SELECTED SECOND BALL PERSON_SIZE WIDTH HEIGHT BUFFER_SIZE CAMERA CONTROLLER COOPERATIVE PERSON_X PERSON_Y INPUTS SETTINGS CONFIGURED TEAM_MASK READY MATCH MATCH_STATE TIME_STATE MATCH_TIMER OWNER LAST_OWNER VX VY VZ CHARGE MESSAGE_COUNT PERSON_STATE DIRECTION SCORE RADAR_STYLE SESSION_PLAYERS PERSON_Z ANIMATION_FRAME PRESSING COVERING RUNNER RUN_TICKS MATCH_HALF ROLL_X ROLL_Y BACKSPIN QUEUED_STATE LAST_PROGRESS WAITING_SHOWN ELECTED_TEAM ELECTED_KICKER STATS POSSESSION FLIGHT LOBBY_SELECTION ICING OFFSIDE RULE ENTRY_OWNER TOUCH BOX PENALTY_TICKS LAST_PUCK_Y BB_PHASE BB_HALF BB_OUTS BB_BALLS BB_STRIKES BB_BASES BB_ACTIVE BB_FORCED BB_GROUNDED BB_SWING BB_KIND BB_OWNER BB_THROW BB_SELECTED BB_ORDER BB_START_BASES BB_START_SCORE BB_PITCH_LENGTH BB_REPEAT BB_REACHED BB_AIM BB_TICKS BB_RUNNER BB_TARGET BB_SETTLE BB_AIM_Y BB_BAT_X BB_BAT_Y BB_BEND BB_WIND BB_SWING_TICK BB_CLOSE BB_PITCH_KIND BB_MESSAGE BB_TIRED BB_RELIEF BB_BOBBLE BB_RNG BB_HOMER BB_LONGEST'.split()
    data=(WORK/'layout.bin').read_bytes()
    defines=dict(zip(names,struct.unpack('<'+'H'*len(names),data)))
    symbols={line.split()[-1]:int(line.split()[0],16) for line in subprocess.check_output(['avr-nm',str(ROOT/'build/ArduBaseball.elf')],text=True).splitlines() if len(line.split())>=3}
    defines.update(RADAR=symbols['radarPixels']-0x800000,RADAR_MODE=symbols['radarMode']-0x800000,VSYNC=symbols['vsync_counter']-0x800000,HUD=symbols['hudTiles']-0x800000,HUD_FONT=symbols['hudFont'],HUD_PIXEL_PC=symbols['HudRowPixels']//2,HUD_PIXEL_END_PC=symbols['HudRowPixelsEnd']//2,ENG_ADDR=symbols['engine']-0x800000,PLATFORM=symbols['Platform']-0x800000,UPDATE_PC=symbols['_ZN6Engine6updateEv']//2,DISPLAY_PC=symbols['Display']//2,BUFFER=symbols['sBuffer']-0x800000,FRONT=symbols['sBuffer']-0x800000,GRASS=symbols['colourGrass']-0x800000,PALETTE=symbols['colourPalette']-0x800000,PAINT_PC=symbols['ColourPaintBegin']//2,SCAN_PC=symbols['sub_video_mode_23']//2,ROW_PC=symbols['render_row']//2,PIXEL_PC=symbols['ColourRowPixels']//2,PIXEL_END_PC=symbols['ColourRowPixelsEnd']//2,DRAW_PC=symbols['_ZN8Baseball4drawEv']//2,COMPLETE_PC=symbols['SoccerFrameComplete']//2,DATA_END=symbols['__bss_end']-0x800000)
    subprocess.run(['avr-gcc',*makeflags,'-std=gnu99','-c',str(ROOT/'tests/net_layout.c'),'-o',str(WORK/'net_layout.o')],cwd=ROOT,check=True)
    subprocess.run(['avr-objcopy','-O','binary','-j','.rodata.netlayout',str(WORK/'net_layout.o'),str(WORK/'net_layout.bin')],check=True)
    defines.update(zip('NS_PRODUCED NS_ACCEPTED NS_CONSUMED NS_REMOTE NS_CAPTURE NS_ERROR NS_STREAM NS_RX NS_REQUEST NS_SIZE'.split(),struct.unpack('<10H',(WORK/'net_layout.bin').read_bytes())))
    defines.update(NET=symbols['Network_workspace']-0x800000,NET_FAULT_PC=symbols['SoccerNetFault']//2,NET_CAPTURE_PC=symbols['SoccerInputCaptured']//2,NET_QUEUED_PC=symbols['SoccerInputQueued']//2,NET_APPLIED_PC=symbols['SoccerInputApplied']//2,NET_CONFIRMED_PC=symbols['SoccerInputConfirmed']//2,CONTROLLER_PC=symbols['SoccerControllerLatched']//2)
    defines['SAMPLE_FIELD']=symbols['SoccerInputSampleField']-0x800000
    defines['QUEUED_ACTIONS']=symbols['queuedActions']-0x800000
    if online:
        defines.update(AUDIO_PENDING=symbols['soccerAudioPending']-0x800000,
            AUDIO_GAIN=symbols['soccerCrowdGain']-0x800000)
    if features:
        defines['LARGE_FONT_MAP']=symbols['_ZL12largeFontMap']
        defines.update(ENGINE_DRAW_PC=symbols['_ZN6Engine4drawEv']//2,TEXT_PC=symbols['_ZN8Renderer8drawTextERK4FontPKciihb']//2,
            MAIN_MENU=symbols['_ZL8mainMenu']-0x800000,NET_MENU=symbols['_ZL7netMenu']-0x800000,
            OPTIONS_MENU=symbols['_ZL11optionsMenu']-0x800000,RECORDS_MENU=symbols['_ZL11recordsMenu']-0x800000)
    if audio:
        defines.update(AUDIO_VOICES=symbols['soccerAudioVoices']-0x800000,AUDIO_PHASE=symbols['soccerAudioPhase']-0x800000,
            AUDIO_LUT=symbols['soccerAudioDecode'],AUDIO_CLIPS=symbols['audioClips'],
            AUDIO_MIX_PC=symbols['update_sound']//2,AUDIO_RETURN_PC=symbols['SoccerAudioMixerReturn']//2,
            AUDIO_PLAY_PC=symbols['SoccerAudioPlay']//2,AUDIO_STOP_PC=symbols['SoccerAudioStop']//2,
            AUDIO_PENDING=symbols['soccerAudioPending']-0x800000,AUDIO_SERVICE_PC=symbols['SoccerAudioServiceComplete']//2,
            AUDIO_GAIN=symbols['soccerCrowdGain']-0x800000,AUDIO_FIELDS=symbols['soccerCrowdFields']-0x800000,
            AUDIO_BOOT_PC=symbols['SoccerAudioBootComplete']//2)
    if tactics or stats or rules or baseball:
        calls={'BB_RESET':'_ZN8Baseball5resetEv','BB_SEAT':'_ZN8Baseball4seatEhh','BB_PITCH':'_ZN8Baseball5pitchEh','BB_CONTACT':'_ZN8Baseball7contactEhj','BB_AWARD':'_ZN8Baseball5awardEh','BB_OUT':'_ZN8Baseball3outEhb','BB_RUNNERS':'_ZN8Baseball7runnersEj','BB_NEXT':'_ZN8Baseball10nextBatterEv','BB_UPDATE':'_ZN8Baseball6updateEv','BB_FIELD':'_ZN8Baseball8fieldersEv','BB_DUEL':'_ZN8Baseball4duelEv','BB_THROW':'_ZN8Baseball7throwToEh','RULES':'_ZN5Match5rulesEv','CLEAR_ICE':'_ZN5Match11recordClearEv','PENALIZE':'_ZN5Match8penalizeEP6Person','RELEASE':'_ZN5Match7releaseEh','STRENGTH':'_ZN5Match8strengthEh','RULE_HUD':'_ZN5Match12drawRulesHudEv','FACEOFF':'_ZN5Match7faceoffEiih','PASS_TO':'_ZN6Person6passToEPS_h','TRY_PASS':'_ZN6Person7tryPassEhh',
          'CONTROL':'_ZN6Person14controlActionsEjRjh','TAKE':'_ZN6Person8takeBallEv',
          'SWITCH':'_ZN4Team28calculateCycleSelectedPlayerEv','TACTICS':'_ZN4Team14prepareTacticsEv',
          'FORMATION':'_ZN4Team26calculateFormationPositionEhRiS0_','DIVE':'_ZN6Person10goalieDiveEv',
          'PERSON_UPDATE':'_ZN6Person6updateEv','LANDING':'_ZN4Ball12landingPointERiS0_',
          'TICK_QUEUE':'_Z17tickQueuedActionsv','CLEAR_QUEUE':'_Z18clearQueuedActionsv','BALL_ROLL':'_ZN4Ball4rollEii','PASS_TARGET':'_ZN6Person10passTargetEh','TRY_SHOOT':'_ZN6Person8tryShootEh',
          'GOAL':'_ZN5Match12onGoalScoredEP4Team','MATCH_UPDATE':'_ZN5Match6updateEv','MATCH_RESET':'_ZN5Match5resetEv','MATCH_SET_STATE':'_ZN5Match8setStateENS_5StateE',
          'SESSION_UPDATE':'_ZN6Engine13updateSessionEv','SESSION_DRAW':'_ZN6Engine11drawSessionEv','BALL_SET_OWNER':'_ZN4Ball8setOwnerEP6Person','BALL_UPDATE':'_ZN4Ball6updateEv','FACE_OFF':'_ZN5Match12setupKickOffEP4Team','CAMERA_FOCUS':'_ZN6Engine14setCameraFocusEii','MOVE':'_ZN6Person7tryMoveEii',
          'CLOCK':'_ZN5Match18getMatchTimeStringEv','WAITING':'_ZN14UzeboxPlatform7waitingEj','PLATFORM_UPDATE':'_ZN14UzeboxPlatform6updateEv',
          'DRAW_TARGETS':'_ZN8Renderer15drawPassTargetsEv','DRAW_INDICATORS':'_ZN8Renderer20drawPlayerIndicatorsEv'}
        defines.update({k+'_PC':symbols.get(v,0)//2 for k,v in calls.items()})
        defines['ACTION_QUEUE']=symbols['queuedActions']-0x800000
        defines.update(BALL_SPRITE=symbols.get('_ZL10ballSprite',0),BALL_MASK=symbols.get('_ZL14ballSpriteMask',0),BALL_POSES=symbols.get('_ZL12ballFrameMap',0),ENGINE_DRAW_PC=symbols['_ZN6Engine4drawEv']//2,BALL_DELTA_X=symbols.get('_ZN6Person10ballDeltaXE',0)-0x800000,BALL_DELTA_Y=symbols.get('_ZN6Person10ballDeltaYE',0)-0x800000)
    defines['BASEBALL']=symbols['baseball']-0x800000
    defines['BASEBALL_SIZE']=next(int(line.split()[1],16) for line in subprocess.check_output(['avr-nm','-S',str(ROOT/'build/ArduBaseball.elf')],text=True).splitlines() if line.split()[-1]=='baseball')
    defines['UART_BAUD']=next(int(f.split('=')[1]) for f in makeflags if f.startswith('-DSOCCER_UART_BAUD='))
    profile=[]
    for line in subprocess.check_output(['avr-nm','-S',str(ROOT/'build/ArduBaseball.elf')],text=True).splitlines():
        parts=line.split()
        if len(parts)==4 and parts[2] in ('t','T'):
            profile.append((int(parts[0],16)//2,int(parts[1],16)//2,parts[3]))
    (WORK/'profile.h').write_text('static const struct {unsigned at,size;const char*name;} profile_functions[]={'+','.join('{%d,%d,"%s"}'%p for p in profile)+'};\n')
    (WORK/'layout.h').write_text(''.join(f'#define {k} {v}u\n' for k,v in defines.items()))
    # This fixture only needs the emulator's header types, not SDL itself.
    (WORK/'include/SDL2').mkdir(parents=True,exist_ok=True)
    (WORK/'include/SDL2/SDL.h').write_text('''#include <stdint.h>
typedef uint32_t Uint32;typedef uint16_t Uint16;typedef uint8_t Uint8;typedef int32_t Sint32;typedef int32_t SDL_JoystickID;
static inline Uint32 SDL_GetMouseState(int*x,int*y){if(x)*x=0;if(y)*y=0;return 0;}
typedef union SDL_Event{Uint32 type;unsigned char pad[64];}SDL_Event;
#define SDL_QUIT 0x100u
static inline int SDL_PushEvent(SDL_Event*e){return 1;}
''')
    core=(EMU/'cu_avr.c').read_text();old='#else\n  cu_avr_exec();';assert core.count(old)==1
    (WORK/'cu_avr.c').write_text(core.replace(old,'#else\n  if(execution_hook)execution_hook(cpu_state.pc & 0x7fffU);\n  cu_avr_exec();'))
    cmd=['cc','-std=gnu17','-O2','-ffunction-sections','-fdata-sections','-DHEADLESS=1','-DFLAG_NOCONSOLE=1','-DFLAG_SELFCONT=1','-DENABLE_ESP=1','-I'+str(WORK/'include'),'-I'+str(WORK),'-I'+str(EMU),str(ROOT/('tests/baseball_smoke.c' if baseball else 'tests/rules_smoke.c' if rules else 'tests/stats_smoke.c' if stats else 'tests/tactics_smoke.c' if tactics else 'tests/audio_smoke.c' if audio else 'tests/features_smoke.c' if features else 'tests/online_smoke.c' if online else 'tests/emulator_smoke.c')),str(WORK/'cu_avr.c')]
    cmd += [str(EMU/n) for n in ['cu_avrc.c','cu_avrfg.c','cu_ctr.c','cu_multitap.c','cu_vdev.c','cu_uart.c']]
    if online:
        vendor=EMU/'third_party/uzenet'
        # Instrument private copies; never edit the shared emulator or SDK.
        (WORK/'cu_esp_uzenet.c').write_text((EMU/'cu_esp_uzenet.c').read_text())
        net_source=(EMU/'cu_esp_uzenet_net.inc').read_text();marker='    struct sockaddr_in endpoint={0};endpoint.sin_family=AF_INET;'
        assert net_source.count(marker)==1
        net_source=net_source.replace(marker,'    fixture_input_udp(packet);\n'+marker)
        (WORK/'cu_esp_uzenet_net.inc').write_text(net_source)
        endpoint=(vendor/'src/un_endpoint.c').read_text()
        marker='void ue_input_write(UnEndpoint *e,UrClient *c,const uint8_t *p,uint8_t n,uint32_t now){'
        assert marker in endpoint
        endpoint=endpoint.replace(marker,marker+'\n    extern void fixture_input_wire(const uint8_t*,uint8_t);fixture_input_wire(p,n);')
        (WORK/'un_endpoint.c').write_text(endpoint)
        cmd+=['-DENABLE_UZENET=1','-DENABLE_OPENSSL=1','-I'+str(vendor/'include')]+[str(WORK/'un_endpoint.c') if p.name=='un_endpoint.c' else str(p) for p in sorted((vendor/'src').glob('*.c'))]+['-lssl','-lcrypto']
    exe=WORK/('tactics' if tactics else 'audio' if audio else 'features' if features else 'online' if online else 'smoke');subprocess.run(cmd+['-Wl,--gc-sections','-o',str(exe)],check=True)
    return exe

def main():
    exe=build();rom=ROOT/'build/ArduBaseball.hex'
    if '--cable-only' not in sys.argv:
        subprocess.run([str(exe),str(rom),'single'],cwd=WORK,check=True,timeout=35)
        subprocess.run([str(exe),str(rom),'restart'],cwd=WORK,check=True,timeout=35)
        for scenario in ['stress','clipped','visibility']:
            subprocess.run([str(exe),str(rom),scenario],cwd=WORK,check=True,timeout=35)
    a,b=os.pipe();c,d=os.pipe();procs=[];logs=[]
    clock_work=tempfile.TemporaryDirectory(prefix='soccer-cable-clock-')
    clock_file=Path(clock_work.name)/'fields';clock_file.write_bytes(bytes(16))
    try:
        for role,rx,tx in [('server',a,d),('client',c,b)]:
            log=(WORK/f'{role}.log').open('w');logs.append(log)
            procs.append(subprocess.Popen([str(exe),str(rom),role,'0'],cwd=WORK,stdout=log,stderr=subprocess.STDOUT,pass_fds=(rx,tx),env=dict(os.environ,BONE_CABLE_RX=str(rx),BONE_CABLE_TX=str(tx),SOCCER_CABLE_CLOCK=str(clock_file),SOCCER_CABLE_CLOCK_SEAT=str(0 if role=='server' else 1),SOCCER_CABLE_DROP_READY_ACK=str(2 if '--drop-ready-ack='+role in sys.argv else 0))))
        for fd in [a,b,c,d]:os.close(fd)
        codes=[p.wait(timeout=50) for p in procs]
    finally:
        for p in procs:
            if p.poll() is None:p.kill();p.wait()
        for log in logs:log.close()
        clock_work.cleanup()
    texts=[(WORK/f'{role}.log').read_text() for role in ['server','client']]
    for t in texts:
        print(t,end='')
        assert 'PASS ' in t
    hashes=[re.findall(r'PASS .*hash=([0-9a-f]+) bad_r1=0 bad_video=0',t) for t in texts]
    assert not any(codes) and len(hashes[0])==1 and hashes[0]==hashes[1],hashes
    print('PASS cable consoles reached matching simulation state with shared video-field clock')
if __name__=='__main__':main()
