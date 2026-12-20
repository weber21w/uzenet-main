"""Executed SMS retry rules and actual AVR pause, defeat and game-over flow.

Mission terminal states are explicit fixtures, not completed playthroughs.
"""
import ctypes as C
import hashlib,json
from check import Emulator,OUT,ROOT
from check_campaign import compile_reference
from check_campaign_avr import enter_stage,put
from check_game import Game
from check_game_30 import logical_diffs
from source_game import SourceGame

def source_checks():
    lib=compile_reference();lib.WolfGameRetry.argtypes=[C.POINTER(Game)]
    cases=[]
    for stage in range(4):
        s=SourceGame(stage=stage)
        for _ in range(12):s.tick(buttons=1)
        # $07e4 clears both camera bytes before the defeat/continue screens.
        # C05b=1 isolates the normal-mission retry from the ambush path.
        for off,v in ((0x05b,1),(0x103,0),(0x104,0),(0x105,27),(0x7b,2),(0x190,0x12),(0x191,0x34),
                      (0x192,0x56),(0x180,0x13),(0x300,1),(0x1a8,99),
                      (0x1b0,7),(0x116,0),(0x118,0),(0x119,0)):
            s.set(0xc000+off,v)
        game=Game();game.ram[:]=s.sms.ram[:0x580]
        # Original button-one handler clears damage before $083c.
        s.set(0xc105,0);cpu=s.cpu;cpu.clear_breakpoint(0xff00)
        cpu.set_breakpoint(0x04cf);cpu.pc=0x083c;cpu.sp=0xdfef
        for line in range(262*3600):
            s.sms.joy=0xef if line//262%30<2 else 0xff;s.sms.run_scanline()
            if cpu.pc==0x04cf:break
        else:raise AssertionError(('SMS retry did not return',stage,hex(cpu.pc)))
        lib.WolfGameRetry(C.byref(game))
        differences=logical_diffs(s.sms.ram[:0x580],game.ram)
        assert not differences,('SMS retry state',stage,differences[:30])
        assert game.ram[0x108]==1 and list(game.ram[0x116:0x11a])==[0x20,game.ram[0x117],5,5]
        assert game.ram[0x7b]==2 and game.ram[0x180]==0x13 and game.ram[0x300]==1
        cases.append({'stage':stage,'source_path':'$083c through $04cf','logical_state_matches':True})
    # Execute the actual offer/deny branches, independently of our UI.
    eligibility=[]
    for stage in range(6):
        for used in (0,1):
            s=SourceGame(False);s.set(0xc102,stage);s.set(0xc108,used)
            for target in (0x0818,0x0863):s.cpu.set_breakpoint(target)
            s.cpu.pc=0x0802;s.cpu.ticks_to_stop=1000;s.cpu.run()
            offered=s.cpu.pc==0x0818
            assert offered==(stage<4 and not used)
            eligibility.append({'stage':stage,'used':used,'offered':offered})
    for stage in range(1,5):
        for used in (0,1):
            s=SourceGame(False);s.set(0xc102,stage);s.set(0xc108,used);s.set(0xc05a,1)
            for target in (0x0818,0x0863):s.cpu.set_breakpoint(target)
            s.cpu.pc=0x0802;s.cpu.ticks_to_stop=1000;s.cpu.run()
            offered=s.cpu.pc==0x0818;assert offered==(not used)
            eligibility.append({'stage':stage,'ambush':True,'used':used,'offered':offered})
    s=SourceGame(False);s.cpu.set_breakpoint(0xff00)
    for buttons,grenade,timer,status in ((32,0,0,2),(32,4,0,1),(0,0,511,1)):
        for at,v in ((0xc006,buttons),(0xc089,grenade),(0xc060,timer&255),(0xc061,timer>>8)):
            s.set(at,v)
        s.call(0x5100);assert s.get(0xc040)==status
    for flag in (1,0):s.call(0x0066);assert s.get(0xc008)==flag
    return {'retry_state_cases':cases,'eligibility_cases':eligibility,
            'button_two_decline_has_priority':True,'continue_timeout_fields':512,'pause_nmi_toggle':True}

def main():
    reference=source_checks();e=Emulator(OUT/'pause-continue');a=e.api
    def state():return 0 if e.read('wolf_scene')else a.memory('SRAM',e.sym['old_dirty'],1)[0]
    def button(button,port=0,fields=6):
        values=[120,72,0,0,160,72,0,0];e.write('wolf_test_inputs',values);a.frames(4)
        values[port*4+2]=button;e.write('wolf_test_inputs',values);a.frames(fields)
        values[port*4+2]=0;e.write('wolf_test_inputs',values);a.frames(4)
    def wait_card(card):
        for _ in range(200):
            a.frames(1)
            if state()==card and e.read('video_ready'):
                # A completed loader can be just after the last blanked
                # scanout. Observe the newly displayed card before capture.
                a.frames(2);return
        raise AssertionError(('Missing presentation card',card,state()))
    def defeat(stage,used=0):
        put(e,0x102,[stage]);put(e,0x108,[used]);put(e,0x40,[2]);put(e,0x1f4,[1])
        wait_card(26);button(4)
    try:
        sample=enter_stage(e,0,1)
        a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait();a.command('STEP_OUT');a.wait()
        a.frames(8);button(4)
        assert a.memory('SRAM',e.sym['wolf_game']+8,1)==b'\1','Start did not pause'
        frozen=a.memory('SRAM',e.sym['wolf_game'],1449);before=e.read('wolf_fields',2)
        audio=e.read('wolf_audio_frames',2);ticks=e.read('wolf_ticks',2)
        e.write('wolf_test_inputs',[220,110,3,0,160,72,0,0]);a.frames(180)
        assert a.memory('SRAM',e.sym['wolf_game'],1449)==frozen,'Simulation or pending halfstep advanced while paused'
        assert e.read('wolf_ticks',2)==ticks
        assert (e.read('wolf_audio_frames',2)-audio)&65535==(e.read('wolf_fields',2)-before)&65535
        assert a.memory('SRAM',e.sym['wolf_cursor_y'],1)==bytes([8+(110+7)//2]),'Paused cursor stopped following aim'
        a.screenshot(e.folder/'paused.png');button(4);a.frames(12)
        assert a.memory('SRAM',e.sym['wolf_game']+8,1)==b'\0' and e.read('wolf_ticks',2)>ticks
        button(4,1);assert e.read('wolf_players')==3 and a.memory('SRAM',e.sym['wolf_game']+8,1)==b'\0','P2 joining also paused'
        button(4,1);assert a.memory('SRAM',e.sym['wolf_game']+8,1)==b'\1','P2 could not pause'
        button(4);assert a.memory('SRAM',e.sym['wolf_game']+8,1)==b'\0','P1 could not resume'
        put(e,0x190,[0x12,0x34,0x56]);put(e,0x7b,[2]);defeat(0)
        wait_card(30);a.screenshot(e.folder/'continue.png');button(4);wait_card(2)
        assert a.memory('SRAM',e.sym['wolf_game']+0x108,1)==b'\1'
        assert a.memory('SRAM',e.sym['wolf_game']+0x190,3)==bytes(3)
        assert a.memory('SRAM',e.sym['wolf_game']+0x7b,1)==b'\2'
        assert a.memory('SRAM',e.sym['wolf_game']+Game.second_weapon.offset,3)==bytes([0x20,5,5])
        assert a.memory('SRAM',e.sym['wolf_game']+Game.damage.offset,2)==bytes(2)
        button(4);wait_card(8);button(4);wait_card(29);button(4);wait_card(0)
        assert e.read('wolf_scene')==1 and e.read('wolf_players')==3
        # The second defeat in the same mission offers no further continue.
        defeat(0,1);wait_card(31);button(4);wait_card(32);button(4);wait_card(0)
        assert not e.read('wolf_scene') and state()==0
        button(4);wait_card(1)
        # Original combat statistics use the lower four BCD digits. Its
        # two-digit accuracy wraps 100 percent to 00; retain that behavior.
        for counts in ((0,0,0,0,0,0,0,0,1,0,0,0),
                       (0,0,0x10,0,0,0x10,0,0,5,0,0,9),
                       (1,0x12,0x34,0,0x02,0x15,0,0,0x30,0,0,7)):
            from check import skip_presentation
            skip_presentation(e);put(e,0x180,counts);defeat(5);wait_card(31)
            source=SourceGame(False);source.cpu.set_breakpoint(0xff00)
            for i,v in enumerate(counts):source.set(0xc180+i,v)
            source.call(0x51bc)
            page='wolf_hud1'if e.read('wolf_hud_front')else 'wolf_hud0'
            hud=a.memory('SRAM',e.sym[page],84)
            for row,vr in ((0,0x3930),(28,0x3b30)):
                expected=bytes(source.sms.vram[vr+i]-0x5c+1 for i in (0,2))
                assert hud[row+23:row+25]==expected,('SMS accuracy display',counts,row,list(hud[row+23:row+25]),list(expected))
            a.screenshot(e.folder/'statistics.png')
        # Fresh eligible defeat: grenade declines, and timeout declines too.
        from check import skip_presentation
        skip_presentation(e);defeat(1);wait_card(30);button(2);wait_card(31)
        skip_presentation(e);defeat(2);wait_card(30);a.frames(540);wait_card(31)
        assert not e.read('wolf_error') and not e.read('video_misses') and not e.read('wolf_lost_inputs')
        report={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
                'scope':'Executed SMS retry instructions and AVR UI terminal-state fixtures; not a campaign playthrough',
                'source':reference,'pause_preserves_entire_game_and_pending_halfstep':True,
                'pause_aim_and_audio_60_hz':True,'join_does_not_pause':True,'either_player_can_pause_resume':True,
                'coop_retry_independent_resources':True,'second_defeat_ends_game':True,
                'continue_decline_and_timeout':True,'statistics_match_sms':True,'hardware_tested':False}
        (OUT/'pause-continue-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    finally:e.close()

if __name__=='__main__':main()
