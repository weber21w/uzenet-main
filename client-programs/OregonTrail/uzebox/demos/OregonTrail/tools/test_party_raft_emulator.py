#!/usr/bin/env python3
"""Exercise actual gameplay ROM swaps and full party transfer using one UZE."""
import argparse
import binascii
import ctypes
import hashlib
import json
from pathlib import Path
import struct
from emulator_session import Emulator, ReleasePrograms, symbol
from party_wire import Party, Raft, sample_party
from build_raft_audio import queue,collision_player_queue
from verify_hunt_field import Field

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'tests/results'


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator',required=True)
    parser.add_argument('--resident-hunt-only',action='store_true')
    args=parser.parse_args()
    rom=ROOT/'default/OREGON85.UZE'; image=rom.read_bytes()
    programs=ReleasePrograms(ROOT)
    root_party=programs.party['journey']
    child_party=symbol(ROOT/'default/raft-stage/stage.elf','oregon_party')
    child_view=symbol(ROOT/'default/raft-stage/stage.elf','oregon_raft_view')
    raft_address=symbol(ROOT/'default/raft-stage/stage.elf','oregon_raft')
    presented=symbol(ROOT/'default/raft-stage/stage.elf','oregon_raft_presented')
    child_render=symbol(ROOT/'default/raft-stage/stage.elf','render_lines_count')
    tick_field=symbol(ROOT/'default/raft-stage/stage.elf','oregon_raft_tick_field')
    overruns=symbol(ROOT/'default/raft-stage/stage.elf','oregon_raft_overruns')
    sequence=symbol(ROOT/'default/raft-stage/stage.elf','oregon_sequence_remaining')
    sequence_queue=symbol(ROOT/'default/raft-stage/stage.elf','oregon_raft_workspace')
    OUT.mkdir(parents=True,exist_ok=True)
    report={'rom_sha256':hashlib.sha256(image).hexdigest(),'sd_input_files':['OREGON85.UZE']}

    def seed(emu,party):
        raw=bytes(party); crc=binascii.crc_hqx(bytes((0,len(raw)))+raw,0xffff)
        emu.write('EEPROM',0x700,b'OSH\x01'+bytes((0,len(raw)))+struct.pack('<H',crc)+raw)

    def is_child(emu): return programs.active(emu,'raft')
    def is_parent(emu): return programs.active(emu,'journey',consumed=True)
    def read_party(emu): return Party.from_buffer_copy(emu.read('SRAM',programs.party_address(emu),ctypes.sizeof(Party)))
    def view(emu): return emu.read('SRAM',child_view,1)[0] if is_child(emu) else 0
    def raft(emu): return Raft.from_buffer_copy(emu.read('SRAM',raft_address,ctypes.sizeof(Raft)))

    if not args.resident_hunt_only:
        # Enter END.LIB from the real parent trail menu and pay the exact toll.
        with Emulator(args.emulator,rom) as emu:
            original=sample_party()
            original.leg_month=4
            original.health_frac=55;original.snow_q8=640;original.fatigue_q8=384
            original.weather=6;original.temperature=2;original.precip=1;original.weather_ready=1;original.miles_frac=137
            original.random_state[:]=bytes.fromhex('806fc5089f');original.random_ready=1
            seed(emu,original); emu.wait(lambda:is_parent(emu)); emu.run(140)
            actual=read_party(emu)
            if bytes(actual)!=bytes(original):
                emu.screenshot(OUT/'initial_failure.png')
                print({name:emu.read('SRAM',symbol(programs.elf['journey'],name),2).hex()
                    for name in ('cache_ready','cache_error','cache_sector_index')},flush=True)
            assert bytes(actual)==bytes(original), (bytes(actual).hex(),bytes(original).hex(),
                emu.read('EEPROM',0x700,113).hex(),emu.command('READ_REGS'))
            emu.press(8)
            emu.wait(lambda:view(emu)==1)
            incoming=read_party(emu); expected=Party.from_buffer_copy(bytes(original)); expected.phase=1
            assert bytes(incoming)==bytes(expected), 'party changed entering END stage'
            emu.press(32); emu.press(8)
            emu.wait(lambda:view(emu)==2)
            emu.screenshot(OUT/'barlow_toll.png')
            emu.press(8)
            expected.phase=0; expected.money-=180; expected.barlow_paid=1
            emu.wait(lambda:is_parent(emu) and bytes(read_party(emu))==bytes(expected))
            emu.run(20)
            assert bytes(read_party(emu))==bytes(expected)
            report['barlow_transfer']='PASS: all 165 bytes match expected, only toll/flag changed'

        # FLOAT gameplay: freeze near the lower bank, then steer into the landing
        # after tick 205. Every movement is through the actual joypad input path.
        with Emulator(args.emulator,rom) as emu:
            original=sample_party(); seed(emu,original); emu.wait(lambda:is_parent(emu)); emu.run(140); emu.press(8)
            emu.wait(lambda:view(emu)==1); emu.press(8)
            emu.wait(lambda:view(emu)==3); emu.screenshot(OUT/'raft_instructions.png'); emu.press(8)
            emu.wait(lambda:view(emu)==10); emu.press(8)
            emu.wait(lambda:view(emu)==4,step=1)
            # Move once before parking: original FLOAT keeps its full initial
            # raft hit box until movement; parking immediately is not safe.
            emu.wait(lambda:raft(emu).tick>=1,step=1,frames=40)
            def steer_until(mask,predicate):
                emu.command(f'SET_INPUT 0 {mask} 60');emu.wait(predicate,step=1,frames=60)
                emu.command('CLEAR_INPUT 0')
            steer_until(128,lambda:raft(emu).direction==0);emu.run(8)
            steer_until(128,lambda:raft(emu).position==16 and raft(emu).direction==1)
            steer_until(64,lambda:raft(emu).position==16 and raft(emu).direction==0)
            emu.run(1)
            emu.wait(lambda:emu.read('SRAM',child_render,1)[0]==192,step=1,frames=40)
            emu.screenshot(OUT/'raft_river.png')
            ticks=[]; previous=Raft.from_buffer_copy(emu.read('SRAM',presented,ctypes.sizeof(Raft))).tick
            for _ in range(800):
                emu.run(1); current=Raft.from_buffer_copy(emu.read('SRAM',presented,ctypes.sizeof(Raft))).tick
                if current!=previous:
                    ticks.append(int.from_bytes(emu.read('SRAM',tick_field,2),'little')); previous=current
            intervals=[(b-a)&65535 for a,b in zip(ticks,ticks[1:])]
            assert len(intervals)>10 and len(set(intervals))>3 and min(intervals)>6 and max(intervals)<65, intervals
            assert emu.read('SRAM',overruns,2)==b'\0\0'
            report['raft_tick_fields']={'intervals':intervals,'observed_intervals':len(intervals),'body_budget_overruns':0,
                                        'timing_model':'Exact DALLES work plus calibrated BASIC overhead; independent original work fixtures checked separately',
                                        'original_cadence_exact':False}
            emu.wait(lambda:raft(emu).tick>=205 or view(emu)==5,step=10,frames=9000)
            assert view(emu)!=5, 'safe-bank route unexpectedly collided'
            emu.command('SET_INPUT 0 128 60')
            emu.wait(lambda:raft(emu).direction==1 or view(emu)==12,step=1,frames=60)
            emu.command('CLEAR_INPUT 0')
            try: emu.wait(lambda:view(emu)==12,step=1,frames=200)
            except AssertionError:
                state=raft(emu)
                print(dict(view=view(emu),tick=state.tick,position=state.position,direction=state.direction,
                           collision=state.collision,outcome=state.outcome,phase=read_party(emu).phase),flush=True)
                raise
            finished=read_party(emu)
            assert list(finished.items)==list(original.items) and finished.alive==original.alive
            assert bytes(finished.names)==bytes(original.names)
            assert finished.money==original.money and finished.health==original.health
            assert not any(finished.condition) and not any(finished.duration),'FLOAT must start with a fresh H1 array'
            emu.screenshot(OUT/'raft_arrival.png')
            emu.run(4)
            sounding=emu.command('AUDIO_SCOPE SOURCE 512')
            assert sounding['min']==96 and sounding['max']==160, sounding
            assert emu.read('SRAM',sequence,2)!=b'\0\0'
            emu.press(8); emu.wait(lambda:view(emu)==6)
            emu.run(4)
            assert set(emu.command('AUDIO_SCOPE SOURCE 512')['samples'])=={128}
            assert emu.read('SRAM',sequence,2)==b'\0\0'
            report['arrival_audio']='PASS: MS17 on landscape; silence on congratulations and score'
            emu.press(8)
            emu.wait(lambda:view(emu)==7); emu.screenshot(OUT/'raft_score.png'); emu.press(8)
            emu.wait(lambda:programs.active(emu,'menu',consumed=True) and read_party(emu).phase==2)
            restored=read_party(emu)
            assert bytes(restored)==bytes(finished)
            report['raft_landing']='PASS: actual steering, third sign, landing and WIN score screen'
            report['raft_return']='PASS: full returned party record matches stage result'

        # Let the initial drift reach a collision through normal simulation. Check
        # the live 84-note queue, actual PWM transitions, completion, and mute gate.
        events,_=collision_player_queue()
        expected_queue=b''.join(struct.pack('<HH',*event) for event in events+[(0,0)])
        for sound in (1,0):
            with Emulator(args.emulator,rom) as emu:
                original=sample_party(); original.sound=sound
                seed(emu,original); emu.wait(lambda:is_parent(emu)); emu.run(140); emu.press(8)
                emu.wait(lambda:view(emu)==1); emu.press(8)
                emu.wait(lambda:view(emu)==3); emu.press(8)
                emu.wait(lambda:view(emu)==10); emu.press(8)
                emu.wait(lambda:view(emu)==4,step=1)
                if sound:
                    emu.wait(lambda:emu.read('SRAM',sequence,2)!=b'\0\0',step=1,frames=900)
                    assert emu.read('SRAM',sequence_queue,len(expected_queue))==expected_queue
                    emu.run(4); samples=emu.command('AUDIO_SCOPE SOURCE 512')['samples']
                    assert set(samples)=={96,128,160}, sorted(set(samples))
                    elapsed=4
                    while emu.read('SRAM',sequence,2)!=b'\0\0' and elapsed<40:
                        emu.run(1); elapsed+=1
                    assert 31<=elapsed<=33,elapsed
                    # Source750 still constructs the loss window and footer
                    # after the speaker returns, before &SPACE accepts input.
                    emu.wait(lambda:view(emu)==5,step=1,frames=80)
                    emu.run(4)
                    assert set(emu.command('AUDIO_SCOPE SOURCE 512')['samples'])=={128}
                    report['collision_audio']={'notes':84,'samples':8323,'events':168,'observed_fields':elapsed,
                                               'pwm_levels':[96,160],'rest_level':128,'quiet_after_completion':True}
                else:
                    for _ in range(900):
                        assert emu.read('SRAM',sequence,2)==b'\0\0'
                        assert set(emu.command('AUDIO_SCOPE SOURCE 256')['samples'])=={128}
                        if view(emu)==5: break
                        emu.run(1)
                    else: raise AssertionError('muted collision did not reach dialog')
                    report['muted_collision']='PASS: no queued sound or PWM tone'

        # Overland arrival uses the same music gate, without entering FLOAT.
        with Emulator(args.emulator,rom) as emu:
            original=sample_party(); original.landmark=17; original.sound=0
            seed(emu,original); emu.wait(lambda:is_parent(emu)); emu.run(140); emu.press(8)
            emu.wait(lambda:view(emu)==12); emu.run(10)
            assert emu.read('SRAM',sequence,2)==b'\0\0'
            assert set(emu.command('AUDIO_SCOPE SOURCE 512')['samples'])=={128}
            report['muted_arrival']='PASS: landscape remains silent with inherited sound off'

    # Repeated hunting stays in the same executable. Break before Bootloader5's
    # programming request and every SPM opcode, so equal before/after FLASH alone
    # cannot hide an erase/rewrite of identical bytes.
    with Emulator(args.emulator,rom) as emu:
        original=sample_party(); original.landmark=3; original.next_landmark=4
        original.route=3; original.leg_remaining=10; original.leg_month=4
        seed(emu,original);emu.wait(lambda:is_parent(emu));emu.run(140)
        flash_before=emu.read('FLASH',0,65536);eeprom_before=emu.read('EEPROM',0,2048)
        guards={0xF030//2}
        for offset in range(0xF000,0x10000,2):
            if flash_before[offset:offset+2] in (b'\xe8\x95',b'\xf8\x95'):guards.add(offset//2)
        assert len(guards)>1,'resident bootloader has no SPM opcodes to guard'
        for address in sorted(guards):emu.command(f'BREAK SET {address}')
        emu.flash_guard_addresses=guards
        key=symbol(programs.elf['journey'],'bufferedKey')
        shifted=symbol(programs.elf['journey'],'bufferedKeyShifted')
        def keys(text):
            for ch in text:
                emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300)
                emu.write('SRAM',shifted,bytes((ord(ch),)));emu.write('SRAM',key,bytes((ord(ch),)))
                emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.run(8)
        modifiers=symbol(programs.elf['journey'],'modifiers')
        hunter_address=symbol(programs.elf['journey'],'hunter')
        scenery=(ROOT/'data/generated/hunting/hunt_scenery.bin').read_bytes()
        scenery_meta=json.loads((ROOT/'data/generated/hunting/hunt_scenery.json').read_text())['entries']
        field_address=symbol(programs.elf['journey'],'hunt_field')
        for attempt in range(3):
            print(f'Resident hunt {attempt+1}: entering',flush=True)
            keys('8\r\r')
            emu.wait(lambda:read_party(emu).phase==4)
            assert is_parent(emu),'hunting left the journey executable'
            emu.run(150)
            assert read_party(emu).phase==4,'hunting exited before the playable-field check'
            field=Field.from_buffer_copy(emu.read('SRAM',field_address,ctypes.sizeof(Field)))
            background=bytearray(7680)
            for tree in field.scenery[:field.count]:
                entry=scenery_meta[tree.type];data=scenery[entry['offset']:entry['offset']+6*entry['height']]
                for row in range(entry['height']):
                    pos=(tree.y+row)*40+tree.x//7;background[pos:pos+6]=data[row*6:row*6+6]
            assert emu.read('SPIRAM',0x2000,7680)==background,'restore field differs from original regional scenery' 
            if attempt!=1:
                # Exercise the real driver's separate CTRL modifier, rather
                # than injecting already translated Apple control code16.
                emu.write('SRAM',modifiers,b'\2');keys('p' if attempt==0 else 'P');emu.write('SRAM',modifiers,b'\0')
                emu.wait(lambda:emu.read('SRAM',hunter_address+12,1)==b'\1',step=1,frames=40)
                frozen_hunter=emu.read('SRAM',hunter_address,13);frozen_party=bytes(read_party(emu));frozen_frame=emu.read('SPIRAM',0,7680)
                emu.run(40)
                assert emu.read('SRAM',hunter_address,13)==frozen_hunter,'paused hunter moved'
                assert bytes(read_party(emu))==frozen_party,'paused hunt changed party/RNG'
                assert emu.read('SPIRAM',0,7680)==frozen_frame,'paused hunt changed framebuffer'
                keys('p');emu.wait(lambda:emu.read('SRAM',hunter_address+12,1)==b'\0',step=1,frames=40)
            if attempt==1:
                emu.write('SRAM',shifted,b'\x1b');emu.write('SRAM',key,b'\x1b')
                emu.run(12)
                assert read_party(emu).phase==4,'one Escape should only arm original hunt abort'
                emu.write('SRAM',shifted,b'\x1b');emu.write('SRAM',key,b'\x1b')
            else:emu.press(1,frames=6)
            emu.wait(lambda:read_party(emu).phase==5,frames=40,step=1)
            emu.run(30);emu.press(8);emu.wait(lambda:read_party(emu).phase==0);emu.run(30)
            result=read_party(emu)
            assert result.day==18+attempt and result.items[6]==720-10*attempt
            assert result.items[2]==120 and result.money==original.money
            assert bytes(result.names)==bytes(original.names) and bytes(result.condition)==bytes(original.condition)
            assert list(result.duration)==[0,3-attempt,8-attempt,0,6-attempt]
            assert result.weather_ready==1 and result.weather<=9 and result.health<139
            assert result.leg_month==original.leg_month
            assert result.miles==original.miles and result.leg_remaining==original.leg_remaining
            assert is_parent(emu) and not emu.command('RUN_STATUS')['break_hit']
        assert emu.read('FLASH',0,65536)==flash_before,'application/bootloader FLASH changed across hunts'
        assert emu.read('EEPROM',0,2048)==eeprom_before,'hunting wrote a handoff/checkpoint'
        report['hunt_return']='PASS: resident hunt results and rest days preserve inventory, names, distance and conditions'
        report['resident_hunting']={'attempts':3,'control_p_lower_and_uppercase_pause_resume':True,'pause_fields_verified':80,'bootloader_or_spm_hits':0,
            'flash_bytes_unchanged':65536,'eeprom_bytes_unchanged':2048,
            'background_bytes_verified_each_hunt':7680,
            'guards_word_addresses':sorted(guards),'journey_resident':True,
            'abort_inputs':['joypad B','keyboard Escape twice','joypad B']}

    resident={name:report[name] for name in ('rom_sha256','sd_input_files','hunt_return','resident_hunting')}
    (OUT/'resident_hunting_emulator.json').write_text(json.dumps(resident,indent=2)+'\n')
    if not args.resident_hunt_only:
        (OUT/'party_raft_emulator.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__': main()
