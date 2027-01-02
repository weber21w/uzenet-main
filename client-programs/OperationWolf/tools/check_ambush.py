"""Compare SMS surprise attacks, then exercise the native AVR campaign path.

Resource refills and completed-mission/death fixtures are explicit tests;
they are not an unassisted campaign playthrough.
"""
import argparse,ctypes as C,hashlib,json
from check import Emulator,OUT,ROOT
from check_campaign import compile_reference,SourceGame,Game,Input,logical_diffs,aim
from check_campaign_avr import enter_ambush,put

def reference():
    lib=compile_reference()
    lib.WolfGameAmbush.argtypes=[C.POINTER(Game)];lib.WolfGameAmbush.restype=C.c_uint8
    lib.WolfGamePlan.argtypes=[C.POINTER(Game),C.c_uint16]
    lib.WolfGameRetry.argtypes=[C.POINTER(Game)]
    return lib

def plan(lib):
    source=SourceGame(False);source.cpu.set_breakpoint(0xff00)
    # Every possible low RNG byte plus carry and wrap boundaries.
    for seed in list(range(256))+[0x00ff,0x0100,0x12f0,0x7fff,0xff00,0xffff]:
        source.set(0xc051,seed&255);source.set(0xc052,seed>>8)
        source.call(0x0e22)
        game=Game();lib.WolfGameInitStage(C.byref(game),0);lib.WolfGamePlan(C.byref(game),seed)
        assert bytes(game.ram[0x50:0x53])==bytes(source.sms.ram[0x50:0x53])
        value=source.get(0xc050)
        assert game.ram[0x58]==(value&3)+1 and game.ram[0x59]==(value>>2)&1 and not game.ram[0x5b]
    for stage in (0,1,2,3,4,5):
        for done in (0,1):
            game=Game();lib.WolfGameInitStage(C.byref(game),stage)
            game.ram[0x58]=stage;game.ram[0x5b]=done
            before=bytes(game);selected=lib.WolfGameAmbush(C.byref(game))
            assert bool(selected)==(1<=stage<=4 and not done)
            if not selected:assert bytes(game)==before
    return {'rng_seeds':262,'destinations':list(range(1,5)),'completed_encounter_does_not_repeat':True}

def source_cases(lib):
    cases=[]
    for variant in (0,1):
        game=Game();lib.WolfGameInitStage(C.byref(game),1)
        source=SourceGame(stage=1);game.ram[0x58]=1;game.ram[0x59]=variant
        source.set(0xc058,1);source.set(0xc059,variant);source.enter_ambush(1,variant)
        assert lib.WolfGameAmbush(C.byref(game))
        assert not logical_diffs(source.sms.ram[:0x580],game.ram),('Ambush entry',variant)
        quota=list(game.ram[a]for a in (0x170,0x172,0x174))
        for tick in range(18000):
            # Original enemy counts/scripts, with explicit health/ammo refills.
            if not tick&1:
                for off,value in ((0x105,0),(0x116,0x20),(0x118,9),(0x119,9)):
                    source.set(0xc000+off,value);game.ram[off]=value
            inp=aim(source,tick);pair=(Input*2)(inp,Input(160,72,0,0))
            source.tick(inp.x,inp.y,inp.buttons);lib.WolfGameSample(C.byref(game),pair,1)
            assert not game.fault,('Ambush fault',variant,tick,hex(game.fault_address))
            if tick&1:
                diff=logical_diffs(source.sms.ram[:0x580],game.ram)
                assert not diff,('Ambush tick',variant,tick,diff[:25])
                assert bytes(game.ram[0x103:0x105])==bytes(2)
                if game.ram[0x40]and game.ram[0x1f4]:break
            if tick and tick%3000==0:print('SMS ambush',variant,'sample',tick,'quotas',list(game.ram[a]for a in (0x170,0x172,0x174)),flush=True)
        assert game.ram[0x40]==1 and game.ram[0x1f4],('Ambush did not clear',variant,tick)
        score=bytes(game.ram[0x190:0x193]);weapons=bytes(game.ram[0x116:0x11a]);flags=bytes(game.ram[0x300:0x306])
        source.cpu.clear_breakpoint(0xff00);source.cpu.set_breakpoint(0x0339);source.cpu.pc=0x054b
        source.cpu.ticks_to_stop=10000;source.cpu.run();assert source.cpu.pc==0x0339
        source.cpu.clear_breakpoint(0x0339);source.cpu.set_breakpoint(0xff00)
        # Original briefing hides the SAT and polls released input before
        # entering the mission. The harness bypasses its UI waiting loop.
        source.cpu.b=64;source.cpu.c=0;source.call(0x0f0b);source.call(0x0f29);source.enter_stage(1)
        assert lib.WolfGameContinue(C.byref(game))==2
        diff=logical_diffs(source.sms.ram[:0x580],game.ram);assert not diff,('Ambush return',variant,diff[:25])
        assert bytes(game.ram[0x190:0x193])==score and bytes(game.ram[0x116:0x11a])==weapons
        assert bytes(game.ram[0x300:0x306])==flags
        assert bytes(game.ram[0x5a:0x5c])==b'\0\1'and game.ram[0x102]==1
        cases.append({'variant':variant,'initial_quota_bcd':quota,'source_samples':tick+1,'original_quota_clear':True,
                      'resource_refill_fixture':True,'return_to_same_mission':True,'no_mission_bonus_or_clear_flag':True})
        print('SMS ambush',variant,'cleared and returned, samples',tick+1,flush=True)
    # Camp can host an ambush despite its normal no-continue rule. Retrying
    # resets the active flag; the same planned encounter is selected again.
    for stage in (1,2,3,4):
        for variant in (0,1):
            game=Game();lib.WolfGameInitStage(C.byref(game),stage)
            game.ram[0x58]=stage;game.ram[0x59]=variant
            assert lib.WolfGameAmbush(C.byref(game))
            lib.WolfGameRetry(C.byref(game))
            assert bytes(game.ram[0x58:0x5c])==bytes([stage,variant,0,0])and game.ram[0x108]==1
            assert lib.WolfGameAmbush(C.byref(game))and game.ram[0x5a]==1
    return cases

def avr_case(lib,variant,players):
    e=Emulator(OUT/'ambush-avr'/f'{variant}-{players}');a=e.api
    try:
        sample=enter_ambush(e,variant,players)
        expected=Game.from_buffer_copy(a.memory('SRAM',e.sym['wolf_game'],C.sizeof(Game)))
        source=SourceGame(stage=1)if players==1 else None
        if source:
            source.enter_ambush(1,variant)
            for off,value in enumerate(expected.ram):source.set(0xc000+off,value)
        for tick in range(400):
            if tick:
                a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait()
            inputs=(Input*2).from_buffer_copy(a.memory('SRAM',e.sym['wolf_inputs'],8))
            lib.WolfGameSample(C.byref(expected),inputs,players)
            if source:source.tick(inputs[0].x,inputs[0].y,inputs[0].buttons)
            a.command('STEP_OUT');a.wait()
            actual=a.memory('SRAM',e.sym['wolf_game'],C.sizeof(Game))
            diff=logical_diffs(expected.ram,actual[:0x580]);assert not diff,('AVR ambush',variant,players,tick,diff[:25])
            assert bytes(expected)[0x580:]==actual[0x580:],('AVR ambush extension',variant,players,tick)
            if source and tick&1:
                diff=logical_diffs(source.sms.ram[:0x580],actual[:0x580]);assert not diff,('AVR/SMS ambush',variant,tick,diff[:25])
            if tick==21:e.write('wolf_test_inputs',[120,72,1,0,160,72,1 if players==3 else 0,0])
            if tick==100:e.write('wolf_test_inputs',[40,60,3,0,180,100,3 if players==3 else 0,0])
            if tick==101:e.write('wolf_test_inputs',[120,72,1,0,160,72,1 if players==3 else 0,0])
        atlas=b''.join(a.memory('SPIRAM',(row<<9)+320,192)for row in range(80,112))
        assert atlas==(OUT/'stage-6-atlas.bin').read_bytes()
        assert actual[0x103:0x105]==bytes(2)
        a.screenshot(e.folder/'combat.png')
        # A completed-encounter fixture exercises the production return path.
        e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0])
        put(e,0x40,[1]);put(e,0x1f4,[1]);put(e,0x108,[1]);put(e,0x301,[0])
        put(e,0x190,[0x56,0x34,0x12]);put(e,0x116,[0x12,0,3,2])
        put(e,Game.second_weapon.offset,[7,6,1]);a.frames(90)
        assert not e.read('wolf_scene')and a.memory('SRAM',e.sym['old_dirty'],1)==b'\x09'
        assert a.memory('SRAM',e.sym['wolf_game']+0x190,3)==bytes([0x56,0x34,0x12])
        assert a.memory('SRAM',e.sym['wolf_game']+0x301,1)==b'\0'
        assert a.memory('SRAM',e.sym['wolf_game']+0x5a,2)==b'\0\1'
        for _ in range(2):
            e.write('wolf_test_inputs',[120,72,4,0,160,72,0,0]);a.frames(90)
            e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);a.frames(4)
        assert e.read('wolf_scene')and a.memory('SRAM',e.sym['wolf_game']+0x102,1)==b'\1'
        # RUN_FRAMES can stop inside P2's temporary swap_weapon workspace.
        # Observe persistent resources after the production sample returns.
        before_boundary={'primary':list(a.memory('SRAM',e.sym['wolf_game']+0x116,4)),
                         'secondary':list(a.memory('SRAM',e.sym['wolf_game']+Game.second_weapon.offset,3)),
                         'pc':a.command('READ_REGS')['pc'],
                         'callstack':a.command('CALLSTACK 6')}
        a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait()
        a.command('STEP_OUT');a.wait()
        print('Ambush resource observation',variant,players,before_boundary,
              'after sample',list(a.memory('SRAM',e.sym['wolf_game']+0x116,4)),
              list(a.memory('SRAM',e.sym['wolf_game']+Game.second_weapon.offset,3)),flush=True)
        assert a.memory('SRAM',e.sym['wolf_game']+0x105,2)==bytes(2)
        assert a.memory('SRAM',e.sym['wolf_game']+Game.damage.offset,2)==bytes(2)
        primary=list(a.memory('SRAM',e.sym['wolf_game']+0x116,4));secondary=list(a.memory('SRAM',e.sym['wolf_game']+Game.second_weapon.offset,3))
        assert primary[2:]==[3,2],('Ambush resources',variant,players,primary,secondary,
                                      list(a.memory('SRAM',e.sym['wolf_game']+0x5a,2)),
                                      list(a.memory('SRAM',e.sym['wolf_game']+0x008,1)))
        assert a.memory('SRAM',e.sym['wolf_game']+Game.second_weapon.offset,3)==bytes([7,6,1])
        atlas=b''.join(a.memory('SPIRAM',(row<<9)+320,192)for row in range(80,112))
        assert atlas==(OUT/'stage-1-atlas.bin').read_bytes(),'Normal atlas not restored'
        assert not e.read('wolf_error')and not e.read('video_misses')and not e.read('wolf_lost_inputs')
        return {'variant':variant,'players':players,'input_samples':400,'source_rom_compared':source is not None,
                'warning_and_same_mission_return':True,'normal_atlas_restored':True,'independent_resources_preserved':True,
                'full_health_on_return':True,'resource_snapshot_after_sample_return':True,
                'pre_boundary_snapshot':before_boundary,'raster_misses':0,'lost_input_fields':0}
    finally:e.close()

def avr_retry():
    e=Emulator(OUT/'ambush-avr'/'camp-retry');a=e.api
    def card():return 0 if e.read('wolf_scene')else a.memory('SRAM',e.sym['old_dirty'],1)[0]
    def press():
        e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);a.frames(4)
        e.write('wolf_test_inputs',[120,72,4,0,160,72,0,0]);a.frames(90)
        e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);a.frames(4)
    try:
        enter_ambush(e,1,3,stage=4);a.command('STEP_OUT');a.wait()
        put(e,0x108,[0]);put(e,0x40,[2]);put(e,0x1f4,[1]);a.frames(90)
        assert card()==26;press();assert card()==30,'Camp ambush did not offer continue'
        press();assert card()==6 and a.memory('SRAM',e.sym['wolf_game']+0x108,1)==b'\1'
        press();assert card()==35,'Retry bypassed the planned ambush'
        press();assert e.read('wolf_scene')and a.memory('SRAM',e.sym['wolf_game']+0x5a,1)==b'\1'
        assert a.memory('SRAM',e.sym['wolf_game']+Game.second_weapon.offset,3)==bytes([0x20,5,5])
        assert a.memory('SRAM',e.sym['wolf_game']+Game.damage.offset,2)==bytes(2)
        put(e,0x40,[2]);put(e,0x1f4,[1]);a.frames(90);assert card()==26
        press();assert card()==31,'Ambush retry allowance repeated'
        assert not e.read('wolf_error')and not e.read('video_misses')and not e.read('wolf_lost_inputs')
        return {'underlying_stage':4,'variant':1,'players':3,'continue_offered_before_camp_ambush':True,
                'same_ambush_replayed':True,'independent_retry_supplies':True,'second_defeat_ends_game':True}
    finally:e.close()

def main():
    p=argparse.ArgumentParser();p.add_argument('--reference-only',action='store_true');p.add_argument('--avr-only',action='store_true');args=p.parse_args()
    lib=reference();report={'status':'passed','uze_sha256':hashlib.sha256((ROOT/'default/OPWOLF.UZE').read_bytes()).hexdigest(),
        'scope':'Executed SMS and native AVR surprise attacks; health/ammo refills and completed-stage/death fixtures explicitly seeded; not unassisted playthroughs'}
    if not args.avr_only:report.update(plan=plan(lib),source_cases=source_cases(lib))
    if not args.reference_only:
        report['avr_cases']=[avr_case(lib,v,p)for v in (0,1)for p in (1,3)]
        report['avr_retry']=avr_retry()
    suffix='-reference'if args.reference_only else '-avr'if args.avr_only else ''
    (OUT/('ambush'+suffix+'-checks.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
