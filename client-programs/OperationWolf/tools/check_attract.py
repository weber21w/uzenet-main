"""SMS title-attract counters and native AVR presentation/input checks.

Attract panels are presentation artwork, never gameplay or recorded combat.
"""
import hashlib,json,subprocess
from check import Emulator,ROOT,OUT

def card(e):return 0 if e.read('wolf_scene')else e.api.memory('SRAM',e.sym['old_dirty'],1)[0]
def elapsed(e):return int.from_bytes(e.api.memory('SRAM',e.sym['old_dirty']+4,2),'little')
def put_elapsed(e,n):
    e.api.command(f'WRITE_MEM SRAM {(e.sym["old_dirty"]+4)&4095} {n&255} {n>>8}')

def main():
    source=json.loads((ROOT/'assets/presentation/reference/attract/source.json').read_text())
    assert source['title_idle_calls']==1280 and source['attract_calls']==1025 and source['panel_durations']==[256]*4
    e=Emulator(OUT/'attract-check');a=e.api
    try:
        a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
        e.write('wolf_test_override',1);e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0])
        returns=set()
        for line in subprocess.check_output(['avr-objdump','-d',str(OUT/'OPWOLF.elf')],text=True).splitlines():
            if '<play_sample>'in line and ('\tcall\t'in line or '\trcall\t'in line):
                address=int(line.split(':',1)[0],16);returns.add((address+(2 if '\trcall\t'in line else 4))//2)
        def enter():
            a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["play_sample"]//2}');a.wait()
        def finish():
            sp=a.command('READ_REGS')['sp'];stack=a.memory('SRAM',sp+1,2)
            candidates={int.from_bytes(stack,order)for order in ('big','little')}&returns
            assert len(candidates)==1,(list(stack),returns)
            a.command(f'RUN_TO {candidates.pop()}');a.wait()
        def tick():enter();finish()
        enter();assert card(e)==0
        frozen=a.memory('SRAM',e.sym['wolf_game'],1449)
        # Counter-boundary fixture avoids waiting through another full title
        # period; every panel hold below executes all 256 real UI updates.
        put_elapsed(e,1278);finish();assert card(e)==0 and elapsed(e)==1279
        tick();assert card(e)==37 and elapsed(e)==0
        payload=(ROOT/'assets/presentation/scenes.bin').read_bytes();panels=[]
        for index in range(4):
            expected=37+index;assert card(e)==expected
            block=payload[(expected-1)*7680:expected*7680]
            pixels=b''.join(a.memory('SPIRAM',row<<9,64)for row in range(112))
            assert pixels==block[:7168]and a.memory('SRAM',e.sym['wolf_palette'],16)==block[7168:7184]
            assert e.read('video_row_base')==0 and e.read('video_row_limit')==168
            assert a.memory('SRAM',e.sym['wolf_cursor_y'],2)==b'\xff\xff'
            sd=a.command('SD_STATUS')
            for n in range(1,257):
                tick()
                assert card(e)==(expected if n<256 else expected+1 if index<3 else 0),(expected,n,card(e))
                if n==16:
                    a.screenshot(e.folder/f'panel-{index}.png')
                    from PIL import Image
                    image=Image.open(e.folder/f'panel-{index}.png').convert('RGB')
                    assert image.crop((5,145,1413,980)).getbbox(),'Attract panel did not reach scanout'
                    assert a.command('SD_STATUS')['card']['cs_change_cycle']==sd['card']['cs_change_cycle']
                    frame=a.memory('SRAM',e.sym['wolf_audio_frame'],16)
                    assert frame[2]==frame[6]==frame[11]==0,'Attract is not silent'
                if n%64==0:assert a.memory('SRAM',e.sym['wolf_game'],1449)==frozen
            panels.append({'card':expected,'native_ui_updates':256,'pixels_and_palette_exact':True,'hold_SD_reads':False})
        assert card(e)==0 and elapsed(e)==0 and not e.read('wolf_ticks',2)
        # Start/fire wakes the source title; the held button cannot also
        # start a game. Right button and debug shortcuts do not leave attract.
        enter();put_elapsed(e,1279);finish();assert card(e)==37
        for button in (2,16,32):
            e.write('wolf_test_inputs',[120,72,button,0,160,72,0,0]);a.frames(4)
            e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);a.frames(4)
            assert card(e)==37 and a.memory('SRAM',e.sym['wolf_game'],1449)==frozen
        e.write('wolf_test_inputs',[120,72,0,0,160,72,1,0]);a.frames(40)
        assert card(e)==0 and not e.read('wolf_scene')and a.memory('SRAM',e.sym['wolf_game'],1449)==frozen
        e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);a.frames(4)
        e.write('wolf_test_inputs',[120,72,0,0,160,72,1,0]);a.frames(90)
        assert card(e)==1 and e.read('wolf_players')==2
        # Network selection remains available while an attract panel is up.
        a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
        e.write('wolf_test_override',1);e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0])
        enter();put_elapsed(e,1279);finish();assert card(e)==37
        e.write('wolf_test_inputs',[120,72,8,0,160,72,0,0]);a.frames(90)
        assert card(e)in(33,34)and e.read('wolf_net_state')!=0
        e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);a.frames(4)
        e.write('wolf_test_inputs',[120,72,8,0,160,72,0,0]);a.frames(90)
        assert card(e)==0 and not e.read('wolf_net_state')
        assert not e.read('wolf_error')and not e.read('video_misses')and not e.read('wolf_lost_inputs')
        report={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
                'scope':'Original SMS counter trace plus native AVR presentation and input tests; not gameplay',
                'source':source,'panels':panels,'full_cycle_native_ui_updates':1024,
                'no_world_or_pending_game_state_changes':True,'fire_wakes_title_without_starting':True,
                'fresh_second_port_fire_starts_solo':True,'right_button_and_debug_shortcuts_ignored':True,
                'network_selection_and_cancel_from_attract':True,'full_167_line_bitmap':True}
        (OUT/'attract-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    finally:e.close()
if __name__=='__main__':main()
