#!/usr/bin/env python3
"""Compare captured original TAS milestones against the actual port and C rules.

This is semantic checkpoint comparison, not frame-synchronous TAS playback in
Uzebox. Original state seeds are explicitly labeled, including the distinct RNG.
"""
import argparse
import binascii
import ctypes
import hashlib
import json
import re
from pathlib import Path
import struct
import subprocess
import tempfile
from emulator_session import Emulator,ReleasePrograms,symbol
from party_wire import Party
from applesoft_float import encode,decode

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'tests/results/tas_accuracy'
ELF=ROOT/'default/bin/OregonTrail85.elf'
JOURNEY=ROOT/'default/journey-stage/stage.elf'
CHILD=ROOT/'default/raft-stage/stage.elf'


def party_from_original(s):
    p=Party();p.version=5
    for i,name in enumerate(s['names']):p.names[i].value=name.encode('ascii')
    p.items[:]=[round(n) for n in s['items']]
    p.money=round(s['cash_dollars']*20);p.year,p.month,p.day=s['date']
    p.leg_month=s.get('leg_month',p.month)
    p.ar_q8=round(s['water']*256);p.miles=round(s['miles']);p.health=int(s['health'])
    for field,frac,key in [('health','health_frac','health'),('miles','miles_frac','miles'),('leg_remaining','leg_frac','remaining')]:
        q=round(s[key]*256);setattr(p,field,q>>8);setattr(p,frac,q&255)
    p.snow_q8=round(s.get('snow',0)*256);p.fatigue_q8=round(s.get('fatigue',0)*256)
    p.random_state[:]=bytes.fromhex(s['random_state']);p.random_ready=1
    p.weather=s.get('weather',0);p.temperature=s.get('temperature',0);p.precip=s.get('precip',0);p.weather_ready=1
    p.pace=s['pace']-1;p.rations=s['rations']-1;p.alive=(1<<s['survivors'])-1
    p.occupation=1;p.landmark=s['landmark'];p.next_landmark=s['next_landmark']
    p.leg_md=20 if p.landmark<5 else 12
    p.condition[:]=[int(v) for v in s['conditions']];p.duration[:]=[int(v) for v in s['durations']]
    p.route=255;p.rng=167;p.sound=0
    for i,k in enumerate(('health','water','snow','fatigue','miles','remaining')):
        p.simulation[i][:]=encode(s.get(k,0))
    p.simulation_flags=2
    return p


def seed(emu,p):
    raw=bytes(p);crc=binascii.crc_hqx(bytes((0,len(raw)))+raw,0xffff)
    emu.write('EEPROM',0x700,b'OSH\x01'+bytes((0,len(raw)))+struct.pack('<H',crc)+raw)


def summary(p):
    numbers={k:decode(bytes(p.simulation[i])) for i,k in enumerate(('health','water','snow','fatigue','miles','remaining'))} if p.simulation_flags&2 else {}
    return {**{'date':[p.year,p.month,p.day],'landmark':p.landmark,'next_landmark':p.next_landmark,
            'miles':p.miles+p.miles_frac/256,'remaining':p.leg_remaining+p.leg_frac/256,
            'health':p.health+p.health_frac/256,'water':p.ar_q8/256,'snow':p.snow_q8/256,
            'weather':p.weather,'temperature':p.temperature,'leg_entry_month':p.leg_month,'items':list(p.items),
            'cash_dollars':p.money/20,'names':[n.value.decode() for n in p.names],
            'random_state':bytes(p.random_state).hex(),'pace':p.pace+1,'rations':p.rations+1,'survivors':p.alive.bit_count()},**numbers}


def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--emulator',required=True);args=ap.parse_args()
    baseline=json.loads((OUT/'original_tas_baseline.json').read_text());fixtures=baseline['fixtures']
    rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT)
    child_view=symbol(CHILD,'oregon_raft_view')
    child_render=symbol(CHILD,'render_lines_count')
    render_lines=symbol(JOURNEY,'render_lines_count')
    def child_active(emu):return programs.active(emu,'raft')
    def parent_active(emu):return programs.active(emu,'journey',consumed=True)
    report={'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),
            'original_baseline_sha256':hashlib.sha256((OUT/'original_tas_baseline.json').read_bytes()).hexdigest(),
            'scope':'Continuous observed-route semantic checkpoints from one departure seed through Oregon; no frame-synchronous movie replay or general branch equivalence',
            'sd_input_files':['OREGON85.UZE'],'checks':{}}
    checks=report['checks']
    read=lambda emu,child=False:Party.from_buffer_copy(emu.read('SRAM',programs.party_address(emu),ctypes.sizeof(Party)))

    # Original WIN numbers feed the production C score/toll implementation.
    with tempfile.TemporaryDirectory(prefix='oregon-tas-c-') as directory:
        libpath=Path(directory)/'raft.so'
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(ROOT),
                        str(ROOT/'raft_game.c'),str(ROOT/'oregon_float.c'),str(ROOT/'oregon_random.c'),'-o',str(libpath)],check=True)
        lib=ctypes.CDLL(str(libpath));lib.OregonArrivalScore.argtypes=[ctypes.POINTER(Party)];lib.OregonArrivalScore.restype=ctypes.c_uint32
        lib.OregonBarlowToll.argtypes=[ctypes.POINTER(Party)];lib.OregonBarlowToll.restype=ctypes.c_uint32
        p=party_from_original(fixtures['arrival']['state']);score=lib.OregonArrivalScore(ctypes.byref(p))
        assert score==baseline['final_score']==1798
        checks['arrival_score']={'status':'MATCH','original':1798,'port':score,'method':'production C on original arrival state'}
        p=party_from_original(fixtures['dalles_before_toll']['state']);toll=lib.OregonBarlowToll(ctypes.byref(p))/20
        assert toll==9
        checks['barlow_price']={'status':'MATCH','original':9,'port':toll}

    # Repeat the original purchases through the real startup/store UI. Inject
    # decoded keys at the keyboard driver's buffered-input boundary, not state.
    with Emulator(args.emulator,rom) as emu:
        emu.run(500)
        key=symbol(ELF,'bufferedKey');shifted=symbol(ELF,'bufferedKeyShifted')
        def send(text):
            for char in text:
                emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300)
                emu.write('SRAM',shifted,bytes((ord(char),)));emu.write('SRAM',key,bytes((ord(char),)))
                emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.run(8)
        try:
            send('1\r1\ra\r')
            defaults=[n.value.decode() for n in read(emu).names]
            checks['default_names']={'status':'MATCH' if defaults==fixtures['departure']['state']['names'] else 'DIFFERENT',
                                     'original':fixtures['departure']['state']['names'],'port':defaults,
                                     'note':'Applesoft RNG and MENU placement; explicit names below keep commerce input identical'}
            for name in fixtures['departure']['state']['names'][1:]:send('\b'*9+name+'\r')
            send('Y');emu.run(140);send('2\r');send('    ')
            send('14\r');send('21989\r');send('39\r');send('53\r3\r3\r')
            send(' ');send(' ');emu.run(130);send(' ')
            emu.wait(lambda:parent_active(emu));emu.run(20)
            actual=read(emu);expected=party_from_original(fixtures['departure']['state'])
            assert list(actual.items)==list(expected.items),(summary(actual),summary(expected))
            assert actual.money==expected.money==17244
            assert [actual.year,actual.month,actual.day]==[1848,4,1]
            assert [n.value for n in actual.names]==[n.value for n in expected.names]
            source_rng=json.loads((ROOT/'tests/fixtures/random_original.json').read_text())
            original_rng=next(x['seed_after'] for x in source_rng['calls'] if x['line']=='1000')
            assert bytes(actual.random_state).hex().upper()==original_rng
            assert abs(actual.ar_q8/256-fixtures['departure']['state']['water'])<1/256
            checks['initial_rng_state']={'status':'MATCH','original':original_rng,'port':bytes(actual.random_state).hex().upper(),
                                         'method':'actual new game after ten name draws, snow/rain initialization and talk draw'}
            checks['initial_purchases']={'status':'MATCH','port':summary(actual),
                                         'method':'real new-game/store UI, decoded keyboard injection; names explicitly normalized'}
            emu.screenshot(OUT/'port_initial_supplies.png')
            # Tables are resident data inside the same UZE, not AVR FLASH.
            layout={k:int(v) for k,v in re.findall(r'#define (\w+) (\d+)u',
                (ROOT/'data/generated/runtime/runtime_blob.inc').read_text()+
                (ROOT/'data/generated/sd/runtime_cache.inc').read_text())}
            def route_words(name):
                address=65536+layout['OTCACHE_UZEBLOB_OFFSET']+layout['OTBLOB_'+name+'_OFFSET']
                return struct.unpack('<19H',emu.read('SPIRAM',address,38))
            distances=route_words('TRAIL_ROUTE_DISTANCE');md=route_words('TRAIL_ROUTE_MD');nxt=route_words('TRAIL_ROUTE_NEXT')
            rows=[list(v) for v in zip(distances,md,nxt)]
            assert rows==baseline['route_table'],(rows,baseline['route_table'])
            checks['routes']={'status':'MATCH','rows':19,'method':'original live LM() array versus resident single-UZE route data'}
        except BaseException:
            emu.screenshot(OUT/'port_startup_failure.png');raise

    # Original pre-event state, including its exact five-byte RNG. Respond to
    # the same repair and delay notices as the TAS through normal input paths.
    with Emulator(args.emulator,rom) as emu:
        p=party_from_original(fixtures['departure']['state']);p.route=0;p.leg_prompt=1;p.sound=1
        seed(emu,p);emu.wait(lambda:parent_active(emu));emu.run(140);assert bytes(read(emu))==bytes(p)
        resident_flash=emu.read('FLASH',0,65536);resident_eeprom=emu.read('EEPROM',0,2048)
        guards={0xF030//2}
        for offset in range(0xF000,0x10000,2):
            if resident_flash[offset:offset+2] in (b'\xe8\x95',b'\xf8\x95'):guards.add(offset//2)
        assert len(guards)>1
        for address in sorted(guards):emu.command(f'BREAK SET {address}')
        emu.flash_guard_addresses=guards
        emu.press(8)
        emu.wait(lambda:read(emu).day==2,step=1,frames=250)
        first=summary(read(emu));original=fixtures['first_travel_day']['state']
        checks['first_day_food_distance']={'status':'MATCH' if first['items'][6]==1974 and first['miles']==40 else 'DIFFERENT',
            'original_food':original['items'][6],'port_food':first['items'][6],
            'original_miles':original['miles'],'port_miles':first['miles']}
        checks['first_day_health']={'status':'MATCH' if first['health']==original['health'] else 'DIFFERENT',
            'original':original['health'],'port':first['health'],'scope':'Daily equations and original event/RNG call order match this leg'}
        event_address=symbol(JOURNEY,'oregon_event_kind');events=[]
        original=fixtures['first_river_arrival']['state']
        def arrived():
            q=read(emu)
            if q.landmark==1 and bytes(q.random_state).hex()==original['random_state']:return True
            event=emu.read('SRAM',event_address,1)[0]
            if event:
                events.append(event)
                emu.screenshot(OUT/f'port_event_{event:02d}.png')
                emu.press(8)  # Y at repair; acknowledge repaired/wrong-trail pages.
            return False
        emu.wait(arrived,step=1,frames=1800)
        reached=summary(read(emu))
        assert events==[10,11,18],events
        assert reached['date']==original['date'] and reached['items']==original['items']
        assert abs(reached['health']-original['health'])<0.004
        checks['first_river_arrival']={'status':'MATCH', 'original':original,'port':reached,
            'events':['repaired wagon tongue; one day','wrong trail; four days'],
            'rng_state':'MATCH','health_error':reached['health']-original['health'],
            'scope':'Continuous first leg from original pre-event state; later journey not certified'}
        emu.wait(lambda:emu.read('SRAM',render_lines,1)==bytes((192,)),step=1,frames=180)
        emu.screenshot(OUT/'port_first_river.png')

        # Continue the same emulated party through both early crossings. All
        # primary state below comes from gameplay; no additional seeding.
        river_fixtures=json.loads((ROOT/'tests/fixtures/river_original.json').read_text())['checkpoints']
        river_address=symbol(JOURNEY,'oregon_river_view')
        river_view=lambda:emu.read('SRAM',river_address,1)[0]
        trail_key=symbol(JOURNEY,'bufferedKey');trail_shift=symbol(JOURNEY,'bufferedKeyShifted')
        def trail_keys(text):
            for char in text:
                emu.wait(lambda:emu.read('SRAM',trail_key,1)==b'\0',step=1,frames=300)
                emu.write('SRAM',trail_shift,bytes((ord(char),)));emu.write('SRAM',trail_key,bytes((ord(char),)))
                emu.wait(lambda:emu.read('SRAM',trail_key,1)==b'\0',step=1,frames=300);emu.run(8)
        def compare_river(name):
            actual=summary(read(emu));original=river_fixtures[name]['state']
            assert actual['date']==original['date'] and actual['items']==original['items'],(name,actual,original)
            assert abs(actual['cash_dollars']-original['cash_dollars'])<0.001 and actual['names']==original['names']
            assert actual['survivors']==original['survivors']
            assert actual['random_state']==original['random_state'],(name,actual['random_state'],original['random_state'])
            assert abs(actual['health']-original['health'])<0.008,(name,actual['health'],original['health'])
            assert abs(actual['water']-original['water'])<0.008,(name,actual['water'],original['water'])
            assert actual['miles']==original['miles']
            checks[name]={'status':'MATCH','port':actual,'original':original,
                'health_error':actual['health']-original['health'],
                'miles_error':actual['miles']-original['miles'],
                'method':'continuous party from Independence; actual river menus, camp, float and source bank-stroke RNG'}
        trail_keys('N');emu.wait(lambda:river_view()==1);emu.press(8)
        emu.wait(lambda:river_view()==2);trail_keys('2\r')
        emu.wait(lambda:river_view()==4);emu.run(100);emu.screenshot(OUT/'port_kansas_crossing.png')
        emu.wait(lambda:river_view()==5,frames=1800)
        compare_river('kansas_crossed');emu.screenshot(OUT/'port_kansas_crossed.png')
        emu.press(8);emu.wait(lambda:read(emu).crossed==1);emu.run(30);emu.press(8)
        emu.wait(lambda:read(emu).leg_remaining==83);emu.run(20);emu.press(8)
        expected=river_fixtures['big_blue_arrival']['state']
        emu.wait(lambda:read(emu).landmark==2 and bytes(read(emu).random_state).hex()==expected['random_state'],frames=600)
        compare_river('big_blue_arrival');emu.run(20);emu.screenshot(OUT/'port_big_blue_arrival.png')
        trail_keys('N');emu.wait(lambda:river_view()==1);emu.press(8);emu.wait(lambda:river_view()==2)
        trail_keys('3\r');emu.wait(lambda:river_view()==3);emu.press(8)
        emu.wait(lambda:river_view()==2 and read(emu).day==13)
        trail_keys('2\r');emu.wait(lambda:river_view()==5,frames=1800)
        compare_river('big_blue_crossed');emu.screenshot(OUT/'port_big_blue_crossed.png')
        print('Continuous first two legs and both river crossings: MATCH',flush=True)

        # The first Fort Kearney day causes Mary's typhoid. The TAS then
        # interrupts before the next travel day and tries an unavailable trade.
        trade_fixtures=json.loads((ROOT/'tests/fixtures/trade_original.json').read_text())
        trade_address=symbol(JOURNEY,'oregon_trade_view');offer_address=symbol(JOURNEY,'oregon_trade_offer')
        emu.press(8);emu.wait(lambda:read(emu).crossed==1);emu.run(30);emu.press(8)
        emu.wait(lambda:read(emu).leg_remaining==119);emu.run(20);emu.press(8)
        emu.wait(lambda:emu.read('SRAM',event_address,1)[0]==3,frames=400)
        emu.screenshot(OUT/'port_mary_typhoid.png');emu.press(8)
        emu.wait(lambda:read(emu).day==15,step=1,frames=200)
        trail_keys('\r')  # Buffered Return persists until the travel input check.
        emu.run(30)
        def compare_trade(name):
            q=read(emu);actual=summary(q);original=trade_fixtures['checkpoints'][name]['state']
            assert actual['date']==original['date'] and actual['items']==original['items'],(name,actual,original)
            assert abs(actual['cash_dollars']-original['cash_dollars'])<0.001 and actual['names']==original['names']
            assert actual['survivors']==original['survivors']
            assert actual['random_state']==original['random_state'],(name,actual['random_state'],original['random_state'])
            assert abs(actual['miles']-original['miles'])<0.00001 and actual['remaining']==original['remaining'],(name,actual['miles'],original['miles'],actual['remaining'],original['remaining'])
            assert abs(actual['health']-original['health'])<0.008,(name,actual['health'],original['health'])
            assert abs(actual['water']-original['water'])<0.008,(name,actual['water'],original['water'])
            assert list(q.condition)==original['conditions'] and list(q.duration)==original['durations']
            checks[name]={'status':'MATCH','port':actual,'original':original,
                'conditions':list(q.condition),'durations':list(q.duration),
                'health_error':actual['health']-original['health'],
                'miles_error':actual['miles']-original['miles'],
                'method':'continuous party from Independence; original observed route, decisions and source event order'}
        compare_trade('before_trade');trail_keys('7\r')
        emu.wait(lambda:emu.read('SRAM',trade_address,1)[0]==1)
        give_count,receive_count,give_item,receive_item,status,female=struct.unpack('<HHBBBB',emu.read('SRAM',offer_address,8))
        assert (give_count,receive_count,give_item,receive_item,status,female)==(205,1,2,3,0,0)
        compare_trade('no_offer');emu.screenshot(OUT/'port_trade_unavailable.png');emu.press(8)
        emu.wait(lambda:read(emu).day==16);emu.run(30);compare_trade('after_trade_day')
        emu.press(8)
        expected=trade_fixtures['checkpoints']['fort_kearney']['state']
        def at_kearney():
            if emu.read('SRAM',event_address,1)[0]==31:
                emu.screenshot(OUT/'port_gravesite_prompt.png');trail_keys('N')
                checks['gravesite_prompt']={'status':'MATCH','original_input':'N at TAS frame9911','resident':True}
            return read(emu).landmark==3 and bytes(read(emu).random_state).hex()==expected['random_state']
        emu.wait(at_kearney,frames=700,step=1)
        compare_trade('fort_kearney');emu.run(20);emu.screenshot(OUT/'port_fort_kearney.png')
        print('Continuous illness/trade route to Fort Kearney: MATCH',flush=True)
        # Open the source pictures with keyboard Y and close them with the
        # joypad. Verify loaded HGR bytes, live music and unchanged party state.
        landmark_address=symbol(JOURNEY,'oregon_landmark_view')
        landmark_view=lambda:emu.read('SRAM',landmark_address,1)[0]
        tone_active=symbol(JOURNEY,'oregon_tone_active')
        def inspect_landmark(lm,label):
            emu.wait(lambda:landmark_view()==1)
            before=bytes(read(emu));trail_keys('Y');emu.wait(lambda:landmark_view()==2)
            actual=emu.read('SPIRAM',0,160*40)
            expected=(ROOT/f'data/generated/landmarks/L{lm}.hgr').read_bytes()[:160*40]
            assert actual==expected,(label,'landmark art differs from decoded original PCK')
            caption=emu.read('SPIRAM',160*40,32*40)
            assert caption[22*40:24*40]==bytes(80),(label,'date/footer overlap')
            assert any(caption[24*40:]),(label,'continue prompt missing')
            def audible():
                if emu.read('SRAM',tone_active,1)==b'\0':return False
                levels=set(emu.command('AUDIO_SCOPE SOURCE 512')['samples'])
                assert levels<={96,128,160},(label,sorted(levels))
                return {96,160}<=levels
            emu.wait(audible,step=1,frames=160)
            emu.screenshot(OUT/f'port_{label}_landmark.png');emu.press(8)
            emu.wait(lambda:landmark_view()==0);emu.run(4)
            assert emu.read('SRAM',tone_active,1)==b'\0'
            assert set(emu.command('AUDIO_SCOPE SOURCE 512')['samples'])=={128}
            assert bytes(read(emu))==before,(label,'looking around changed party or RNG')
            checks[f'{label}_picture']={'status':'MATCH','landmark':lm,
                'original_art_bytes':6400,'art_sha256':hashlib.sha256(actual).hexdigest(),
                'music':'audible PWM verified; stops on leaving',
                'party_and_rng':'unchanged','controls':'keyboard Y opens; joypad Start closes'}
        inspect_landmark(3,'fort_kearney')
        later_events=[]
        for lm,distance,label in ((4,250,'chimney_rock'),(5,86,'fort_laramie'),(6,190,'independence_rock'),(7,102,'south_pass')):
            emu.run(30);emu.press(8)
            emu.wait(lambda:read(emu).leg_remaining==distance);emu.run(20);emu.press(8)
            expected=trade_fixtures['checkpoints'][label]['state']
            def reached_later():
                q=read(emu)
                if q.landmark==lm and bytes(q.random_state).hex()==expected['random_state']:return True
                event=emu.read('SRAM',event_address,1)[0]
                if event:
                    later_events.append(event)
                    emu.screenshot(OUT/f'port_later_event_{event:02d}.png');emu.press(8)
                return False
            emu.wait(reached_later,frames=1400,step=1);compare_trade(label)
            if lm in (6,7):assert read(emu).leg_month==(4 if lm==6 else 5)
            inspect_landmark(lm,label)
        assert later_events==[14,10,11,3,3,26],later_events
        print('Continuous route to South Pass and five landmark pictures/music/mixed controls: MATCH',flush=True)

        def reach_western(lm,distance,label,branch=None):
            emu.run(30);emu.press(8)
            if branch is not None:
                emu.run(20);trail_keys(str(branch)+'\r')
            emu.wait(lambda:read(emu).leg_remaining==distance);emu.run(20);emu.press(8)
            expected=trade_fixtures['checkpoints'][label]['state'];observed=[]
            def reached():
                q=read(emu)
                if q.landmark==lm and bytes(q.random_state).hex()==expected['random_state']:return True
                event=emu.read('SRAM',event_address,1)[0]
                if 0<event<=26:  # hazard overlays are transient, not blocking dialogs
                    observed.append(event);emu.screenshot(OUT/f'port_{label}_event_{event:02d}.png');emu.press(8)
                return False
            emu.wait(reached,frames=2600,step=1);compare_trade(label)
            checks[label]['blocking_event_views']=observed
            inspect_landmark(lm,label)
            print(f'Continuous {label}: MATCH (blocking views {observed})',flush=True)
            return observed
        def float_western(label,guided=False):
            # Closing the landmark picture continues into the resident river UI.
            emu.wait(lambda:river_view()==1);emu.press(8);emu.wait(lambda:river_view()==2)
            trail_keys('3\r' if guided else '2\r')
            if guided:
                emu.wait(lambda:bytes(read(emu).random_state).hex()==trade_fixtures['guide_offer']['seed_after'] and emu.read('SRAM',render_lines,1)==bytes((192,)))
                emu.screenshot(OUT/'port_snake_guide_offer.png')
                trail_keys('Y');emu.wait(lambda:river_view()==3)
                assert read(emu).items[1]==4,'guide did not take the original two clothing'
                emu.press(8)
            emu.wait(lambda:river_view()==5,frames=1800);compare_trade(label)
            emu.screenshot(OUT/f'port_{label}.png');emu.press(8)
            emu.wait(lambda:read(emu).crossed==1);emu.run(30)
            print(f'Continuous {label}: MATCH',flush=True)
        assert reach_western(9,57,'green_river_arrival',branch=1)==[3]
        float_western('green_river_crossed')
        assert reach_western(10,144,'fort_hall')==[3]
        assert reach_western(11,57,'soda_springs')==[]
        assert reach_western(12,182,'snake_river_arrival')==[20]
        float_western('snake_river_crossed',guided=True)
        assert reach_western(13,114,'fort_boise')==[14,14]
        assert reach_western(14,160,'blue_mountains')==[21,8]
        assert reach_western(16,125,'the_dalles',branch=2)==[8]
        assert emu.read('FLASH',0,65536)==resident_flash
        assert emu.read('EEPROM',0,2048)==resident_eeprom
        checks['resident_journey']={'status':'MATCH','route':'Independence to The Dalles',
            'bootloader_or_spm_hits':0,'flash_bytes_unchanged':65536,'eeprom_bytes_unchanged':2048,
            'guards_word_addresses':sorted(guards)}
        # END.LIB is an infrequent story boundary. Allow its real transfers.
        emu.command('BREAK CLEAR ALL');emu.flash_guard_addresses=None
        emu.run(30);emu.press(8)
        view=lambda:emu.read('SRAM',child_view,1)[0] if child_active(emu) else 0
        emu.wait(lambda:view()==1);emu.press(32);emu.press(8);emu.wait(lambda:view()==2)
        emu.screenshot(OUT/'port_continuous_barlow_toll.png')
        emu.press(8)
        emu.wait(lambda:parent_active(emu));emu.run(140)
        expected=Party.from_buffer_copy(bytes(read(emu)))
        assert expected.money==17064 and expected.barlow_paid==1
        checks['continuous_barlow']={'status':'MATCH','cash_dollars':expected.money/20,
            'method':'same journey party, real END.LIB payment and parent return'}
        emu.press(8);emu.wait(lambda:read(emu).leg_remaining==100);emu.run(20);emu.press(8)
        final_events=[]
        def arrived():
            if child_active(emu):
                q=read(emu)
                return q.phase==2 and q.landmark==17 and view()==12 and emu.read('SRAM',child_render,1)==bytes((192,))
            if parent_active(emu):
                event=emu.read('SRAM',event_address,1)[0]
                if 0<event<=26:final_events.append(event);emu.press(8)
            return False
        emu.wait(arrived,frames=2000,step=1);compare_trade('arrival')
        assert final_events==[],final_events
        final_party=read(emu)
        # Production C scoring uses this live party, not an arrival-state seed.
        assert lib.OregonArrivalScore(ctypes.byref(final_party))==1798
        emu.screenshot(OUT/'port_continuous_arrival.png');emu.press(8)
        emu.wait(lambda:view()==6);emu.press(8);emu.wait(lambda:view()==7)
        emu.wait(lambda:emu.read('SRAM',child_render,1)==bytes((192,)));emu.run(4)
        emu.screenshot(OUT/'port_continuous_score.png')
        from PIL import Image
        assert Image.open(OUT/'port_continuous_score.png').convert('RGB').getbbox(),'score screenshot is black'
        checks['continuous_score']={'status':'MATCH','original':1798,'port':1798,
            'method':'production score on live continuous party and actual score page',
            'later_snapshot_injections':0}
        print('Continuous original route to Oregon, July 9 / 1798 points: MATCH',flush=True)



    # Barlow: compare the real chainload/payment path to both original states.
    with Emulator(args.emulator,rom) as emu:
        p=party_from_original(fixtures['dalles_before_toll']['state']);seed(emu,p);emu.wait(lambda:parent_active(emu));emu.run(140);emu.press(8)
        view=lambda:emu.read('SRAM',child_view,1)[0] if child_active(emu) else 0
        emu.wait(lambda:view()==1);emu.press(32);emu.press(8);emu.wait(lambda:view()==2)
        emu.screenshot(OUT/'port_barlow_toll.png');emu.press(8)
        expected=Party.from_buffer_copy(bytes(p));expected.money-=180;expected.barlow_paid=1
        emu.wait(lambda:parent_active(emu) and bytes(read(emu))==bytes(expected));restored=read(emu)
        assert restored.money==round(fixtures['dalles_after_toll']['state']['cash_dollars']*20)
        checks['barlow_payment_transfer']={'status':'MATCH','before_dollars':p.money/20,'after_dollars':restored.money/20,
                                          'method':'real child payment and exact 165-byte parent return'}

    with Emulator(args.emulator,rom) as emu:
        p=party_from_original(fixtures['arrival']['state']);seed(emu,p);emu.wait(lambda:parent_active(emu));emu.run(140);emu.press(8)
        view=lambda:emu.read('SRAM',child_view,1)[0] if child_active(emu) else 0
        emu.wait(lambda:view()==12);emu.screenshot(OUT/'port_arrival.png');emu.press(8)
        emu.wait(lambda:view()==6);emu.press(8);emu.wait(lambda:view()==7);emu.screenshot(OUT/'port_score.png')
        checks['arrival_ui']={'status':'REACHED','note':'actual child landscape, congratulations and score pages; see screenshot comparison'}
    report['full_journey_equivalent']=False
    report['original_rng_algorithm_reproduced']=True;report['original_event_call_order_reproduced']=False
    report['first_leg_event_call_order_reproduced']=True
    report['first_two_legs_and_crossings_reproduced']=True
    report['continuous_fort_kearney_reproduced']=True
    report['continuous_fort_laramie_reproduced']=True
    report['continuous_south_pass_reproduced']=True
    report['continuous_original_route_arrival_reproduced']=True
    report['continuous_arrival_score']=1798
    report['later_snapshot_injections']=0
    report['landmark_picture_music_and_mixed_controls_verified']=12
    (OUT/'port_startup_failure.png').unlink(missing_ok=True)
    (OUT/'port_comparison.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
