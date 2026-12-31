"""Measure active combat, without substituting a renderer/input fixture."""
import hashlib,json
from check import Emulator,OUT,skip_presentation,start_local
from check_game import Game

def measure(players,fields=600,start_tick=300,combat=False,stage=0,stress=False,mouse_ports=0,ambush=None,coproc=False):
    # A fresh console and the same source-tick interval for each player count.
    # Joining after the solo measurement compares different waves, not costs.
    config=('SerialRoute="1"\nEspEmulationModel="1"\nEspAtFirmwareProfile="2"\nBaud="9600"\nUartProfile="1"\n' if coproc else '')
    for port in range(2):
        if mouse_ports&(1<<port):config+=f'TapSlotVdev{port}_0={port}\nVDevUsed{port}=1\nVDevType{port}=2\nVDevLow16{port}=33280\nVDevHigh16{port}=32768\n'
    label=str(players)+(f'-mouse{mouse_ports}' if mouse_ports else '')+('-enhanced' if coproc else '')
    scene=str(stage)if ambush is None else f'ambush-{ambush}'
    e=Emulator(OUT/'performance'/scene/('endurance' if stress else 'combat' if combat else 'stationary')/label,config);a=e.api
    try:
        if ambush is not None:
            from check_campaign_avr import enter_ambush
            enter_ambush(e,ambush,players);a.command('STEP_OUT');a.wait()
            e.write('wolf_test_override',0)
        elif stage or mouse_ports:
            from check_campaign_avr import enter_stage
            sample=enter_stage(e,stage,players)
            a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait();a.command('STEP_OUT');a.wait()
            e.write('wolf_test_override',0)
        else:
            a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
            start_local(e,players,True);skip_presentation(e,True)
            a.frames(12)
        assert e.read('wolf_players')==players
        if coproc:assert e.read('wolf_coproc_mode')==1,'Enhanced backend did not activate'
        while e.read('wolf_ticks',2)<start_tick:
            a.frames(min(32,max(1,start_tick-e.read('wolf_ticks',2))))
        actual_start=e.read('wolf_ticks',2)
        assert abs(actual_start-start_tick)<=2,actual_start
        def align_scanout():
            a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfVideo"]//2}');a.wait()
        # RUN_FRAMES ends at the emulator's video boundary, which can split
        # the variable-duration AVR input callback/publication window.
        # Read both counters at the identical, actually visible raster phase.
        align_scanout();actual_start=e.read('wolf_ticks',2)
        if mouse_ports:assert e.read('wolf_mouse_ports')==mouse_ports,'Physical mouse packet not detected'
        bottom=e.sym['__bss_end']&65535;sp=a.command('READ_REGS')['sp'];fill_end=sp-32
        for at in range(bottom,fill_end,128):
            count=min(128,fill_end-at)
            a.command('WRITE_MEM SRAM '+str(at&4095)+' '+' '.join(['165']*count))
        sd_before=a.command('SD_STATUS')
        before={key:e.read(key,2) for key in ('wolf_fields','wolf_ticks','wolf_presented','wolf_late_draws','wolf_audio_frames')}
        audio_underruns=e.read('wolf_audio_underruns')
        def updates():return int.from_bytes(a.memory('SRAM',e.sym['wolf_game']+Game.updates.offset,2),'little')
        before_updates=updates()
        active_fields=0
        if combat:
            for at in range(0,fields,16):
                n=min(16,fields-at);step=at//16
                if stress:
                    from check_campaign_avr import put
                    put(e,0x105,[0]);put(e,Game.damage.offset,[0,0])
                    put(e,0x116,[0x99]);put(e,0x118,[7,7]);put(e,Game.second_weapon.offset,[0x99,7,7])
                if not a.memory('SRAM',e.sym['wolf_game']+0x40,1)[0]:active_fields+=n
                for p in range(2 if players==3 else 1):
                    direction=(128 if (step//4+p)%2==0 else 64)|(16 if step%8<4 else 32)
                    buttons=1|direction|(256 if step%8==p*3 else 0)
                    a.command(f'SET_INPUT {p} {buttons} {n}')
                a.frames(n)
        else:a.frames(fields)
        align_scanout()
        after={key:e.read(key,2) for key in before}
        delta={key:(after[key]-before[key])&65535 for key in before}
        assert abs(delta['wolf_ticks']-delta['wolf_fields'])<=2,delta
        assert delta['wolf_audio_frames']==delta['wolf_fields'],('Audio missed a field',delta)
        assert e.read('wolf_audio_underruns')==audio_underruns,'Audio starvation during combat'
        if coproc:
            assert e.read('wolf_coproc_mode')==1,'Enhanced backend fell back during combat'
            assert not e.read('uart_rx_faults'),'Enhanced UART fault'
        world_updates=(updates()-before_updates)&65535
        assert abs(2*world_updates-delta['wolf_fields'])<=2,(world_updates,delta)
        assert not e.read('video_misses') and not e.read('wolf_lost_inputs')
        window={'stage':stage,'players':players,'workload':'firing, grenades and moving aim' if combat else 'stationary aim, no firing',
                'fresh_console':True,'start_source_tick':actual_start,'world_updates_30_hz':world_updates,
                'end_source_tick':after['wolf_ticks'],'fields':delta['wolf_fields'],'source_ticks':delta['wolf_ticks'],
                'pictures':delta['wolf_presented'],'late_pictures':delta['wolf_late_draws'],
                'nominal_pictures_per_second_at_60_hz':60*delta['wolf_presented']/delta['wolf_fields'],
                'constant_30_met':delta['wolf_late_draws']==0 and abs(2*delta['wolf_presented']-delta['wolf_fields'])<=1,
                'audio_frames_60_hz':delta['wolf_audio_frames'],'audio_underruns':0}
        if coproc:window.update(enhanced_audio=True,synthesis_oversample=2)
        if ambush is not None:window['ambush_variant']=ambush
        if stress:window.update(workload='Combat endurance with test-only health/ammo refills',resource_refills_fixture=True,active_combat_fields=active_fields)
        if mouse_ports:window['physical_mouse_ports']=mouse_ports
        print(window,flush=True)
        untouched=a.memory('SRAM',bottom,fill_end-bottom)
        headroom=next((i for i,v in enumerate(untouched) if v!=165),len(untouched))
        assert headroom>=128,('Observed stack headroom',headroom)
        sd_after=a.command('SD_STATUS')
        assert sd_before['card']['cs_change_cycle']==sd_after['card']['cs_change_cycle']
        result={'window':window,
            'measurement_schema':3,'phase_aligned_scanout':True,
            'uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
            'raster_misses':e.read('video_misses'),'lost_input_fields':e.read('wolf_lost_inputs'),
            'observed_untouched_stack_margin_bytes':headroom,'sd_access_during_combat':False,
            'hardware_tested':False}
        (e.folder/'measurement.json').write_text(json.dumps(result,indent=2)+'\n')
        return result
    finally:e.close()

def main():
    cases=[measure(players,combat=combat) for combat in (False,True) for players in (1,3)]
    assert len({c['uze_sha256'] for c in cases})==1
    windows=[c['window'] for c in cases]
    report={'status':'measured','target_met':all(w['constant_30_met'] for w in windows),'target_pictures_per_second':30,
        'workload':'Fresh consoles; physical joypad polling; same source-tick interval for both player counts',
        'uze_sha256':cases[0]['uze_sha256'],'windows':windows,
        'raster_misses':sum(c['raster_misses'] for c in cases),
        'lost_input_fields':sum(c['lost_input_fields'] for c in cases),
        'observed_untouched_stack_margin_bytes':min(c['observed_untouched_stack_margin_bytes'] for c in cases),
        'sd_access_during_combat':any(c['sd_access_during_combat'] for c in cases),'hardware_tested':False}
    (OUT/'performance.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
