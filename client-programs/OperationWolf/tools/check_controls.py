"""Aim preference, gesture and real AVR controller routing regressions."""
import ctypes as C
import hashlib,json,subprocess
from check import Emulator,OUT,ROOT
from check_campaign_avr import enter_stage
from check_input import Aim,Input

def main():
    path=OUT/'controls-reference.so'
    subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',str(ROOT/'src/input.c'),'-o',str(path)],check=True)
    lib=C.CDLL(str(path));lib.WolfInputProfile.argtypes=[C.POINTER(Aim),C.c_uint8]
    lib.WolfInputDecode.argtypes=[C.POINTER(Aim),C.c_uint16,C.c_uint16,C.POINTER(Input)]
    rom=(ROOT/'assets/Operation Wolf (U) [!].sms').read_bytes();profiles=[]
    for setting in range(6):
        aim=Aim();lib.WolfInputProfile(C.byref(aim),setting)
        actual=[aim.minimum,aim.maximum,aim.period]
        expected=[16,44,8]if setting==0 else list(rom[0x345b+(setting-1)*3:0x345e+(setting-1)*3])
        assert actual==expected,(setting,actual,expected);profiles.append(actual)
        aim.x=96;aim.y=64;out=Input()
        for _ in range(8):lib.WolfInputDecode(C.byref(aim),32768,0x8101,C.byref(out))
        assert (aim.x,aim.y)==(96+aim.minimum//4,64-aim.minimum//4),('Mouse fractional distance',setting,aim.x,aim.y)
    # The old default remains the ROM's first profile and 1:1 mouse motion.
    assert profiles[1]==[32,88,8]
    for held,wanted in ((29,0),(30,4),(59,4),(60,8),(119,8),(120,64),(180,64)):
        aim=Aim(120,72,32,0,0,32,88,8);out=Input();events=[]
        for _ in range(held):
            lib.WolfInputDecode(C.byref(aim),32768|768,0,C.byref(out))
            if out.buttons&~3:events.append(out.buttons&~3)
        lib.WolfInputDecode(C.byref(aim),32768,0,C.byref(out))
        if out.buttons:events.append(out.buttons)
        assert events==([wanted]if wanted else []),('Gesture classification',held,events,wanted)
    aim=Aim(120,72,32,0,0,32,88,8);out=Input()
    lib.WolfInputDecode(C.byref(aim),12,0,C.byref(out));assert out.buttons==64,'Start+Select is not a distinct network command'
    e=Emulator(OUT/'controls');a=e.api
    try:
        sample=enter_stage(e,0,3)
        a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait();a.command('STEP_OUT');a.wait()
        e.write('wolf_test_override',0);a.frames(8)
        assert e.read('wolf_aim_speed')==9
        # Select during play changes only that controller, without opening
        # matchmaking. Holding it advances exactly one setting.
        for history_value in (36,37,40):
            e.write('wolf_aim_speed',9)
            a.frames(4)
            a.command('SET_INPUT 0 5 40')
            for _ in range(4):
                a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfInputPoll"]//2}');a.wait()
                regs=a.command('READ_REGS')['regs'];out_ptr=regs[24]|regs[25]<<8
                a.command('STEP_OUT');a.wait()
                if a.memory('SRAM',out_ptr,8)[2]==9:break
            else:raise AssertionError('Physical Select plus fire did not reach the poller')
            # The callback may interrupt an already-running sample_step.
            # Stop at the actual button consumer rather than its next entry.
            a.command(f'WATCH SET 0 SRAM R {e.sym["old_buttons"]&4095}')
            a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfInputNextSpeed"]//2}');a.wait()
            a.command('WATCH CLEAR 0')
            # During combat old_dirty is a sprite-history bitmap, not a menu ID.
            # Seed the colliding value only at the consumer boundary, then restore
            # it before composition resumes. This is an explicit renderer fixture.
            history=a.memory('SRAM',e.sym['old_dirty'],2)
            a.command(f'WRITE_MEM SRAM {e.sym["old_dirty"]&4095} {history_value} 0')
            a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfInputNextSpeed"]//2}');a.wait(timeout=3)
            assert a.command('READ_REGS')['regs'][24]==0
            a.command('STEP_OUT');a.wait()
            a.command(f'WRITE_MEM SRAM {e.sym["old_dirty"]&4095} '+' '.join(map(str,history)))
            a.frames(36)
            assert e.read('wolf_aim_speed')==10 and e.read('wolf_net_state')==0
            a.command('SET_INPUT 0 0 4');a.frames(4)
        a.command('SET_INPUT 1 4 8');a.frames(8)
        a.command('SET_INPUT 1 0 4');a.frames(4)
        assert e.read('wolf_aim_speed')==18 and e.read('wolf_net_state')==0
        values=a.memory('SRAM',e.sym['wolf_inputs'],8)
        assert values[3]==values[7]==3,('Physical packet speed metadata',list(values))
        page='wolf_hud1'if e.read('wolf_hud_front')else 'wolf_hud0'
        hud=a.memory('SRAM',e.sym[page],84)
        assert hud[38:40]==hud[52:54]==bytes([29,4]),'Aim HUD did not show both settings'
        for _ in range(5):
            a.command('SET_INPUT 0 4 4');a.frames(4);a.command('SET_INPUT 0 0 4');a.frames(4)
        assert e.read('wolf_aim_speed')==17,'Six settings did not wrap independently'
        # Another mission retains the local preference and resets its aim
        # acceleration to the selected profile, not a faster default.
        a.command('SET_INPUT 0 2 4');a.frames(120);a.command('SET_INPUT 0 0 4');a.frames(8)
        assert e.read('wolf_aim_speed')==17 and not e.read('wolf_net_state')
        for port in (0,1):
            before=e.read('wolf_aim_speed');setting=(before>>(port*3))&7
            a.command(f'SET_INPUT {port} 4 32');a.frames(32)
            a.command(f'SET_INPUT {port} 0 4');a.frames(4)
            expected=(before&~(7<<(port*3)))|(((setting+1)%6)<<(port*3))
            assert e.read('wolf_aim_speed')==expected,'BTN_SELECT must cycle once per press in combat'
            assert e.read('wolf_net_state')==0,'Select must not enter matchmaking'
        a.screenshot(e.folder/'aim-settings.png')
        # Explicit online chooser -> local setup -> wait/error -> cancel.
        from check import choose_mode
        a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
        press=choose_mode(e,2,physical=True);press(8);a.frames(90)
        card=lambda:a.memory('SRAM',e.sym['old_dirty'],1)[0]
        assert e.read('wolf_net_state')!=0 and card()in(33,34)
        if card()==33:e.write('wolf_net_state',6);a.frames(90)
        assert card()==34
        a.command('PACKET_INPUT 0 4 16');a.frames(90);a.command('PACKET_INPUT 0 OFF');a.frames(4)
        assert e.read('wolf_net_state')==0 and card()==0
        # Re-entering local mode probes the optional APU before loading the
        # intro. Observe completion rather than assuming twelve fields is
        # enough for probe timeout plus SD loading. Combat budgets are tested
        # separately; the real button sequence and P2 ownership stay checked.
        press=choose_mode(e,0,1,True);press(8)
        for load_fields in range(120):
            if card()==1 and e.read('video_ready'):break
            a.frames(1)
        else:raise AssertionError('Local intro did not finish loading after online cancel')
        assert card()==1 and e.read('wolf_players')==2
        assert not e.read('video_misses')and not e.read('wolf_lost_inputs')and not e.read('wolf_error')
        report={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
                'scope':'Host gesture/scaling invariants and actual AVR physical controller routing; not hardware validation',
                'profiles':profiles,'original_default_unchanged':True,'fractional_mouse_motion_preserved':True,
                'independent_select_settings_and_hold_edges':True,'physical_speed_metadata_and_HUD':True,
                'settings_retained_across_missions':True,'network_chord_separate_from_speed':True,
                'select_with_fire_ignores_sprite_history_menu_alias':True,'sprite_history_alias_masks':[36,37,40],
                'mode_online_setup_wait_error_cancel_and_local_solo':True,
                'both_joypads_select_cycle_once_in_combat':True,'local_intro_load_completed':True,'local_intro_settle_fields':load_fields}
        (OUT/'controls-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    finally:e.close()

if __name__=='__main__':main()
