"""Native queue conservation, delayed health, accumulation and rollback.

Source video-field stalls remain a separate scheduler comparison. This check
compares health per drain update and does not equate every video field with a
native update.
"""
import hashlib,json,socket,struct,subprocess,time,zlib
from pathlib import Path
from avr_call_fixture import AvrCalls
from capture_reference import EXPECTED
import audit_damage_queues
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'damage-queues-test';D.mkdir(exist_ok=True)
source=json.loads((O/'native-damage-queues-reference.json').read_text())
assert source['source_sha256']==EXPECTED and len(source['cases'])==364
assert all(p['sha256']==EXPECTED and not p.get('rom_patches') for p in source['provenance'])
amounts=set();connected=0;lethal_at_enqueue=0
for c in source['cases']:
    hp=c['initial_hp'];trace=c['trace'];contact=c['contact']
    if contact is None: continue
    connected+=1
    amount=hp-trace[contact]['hp']+trace[contact]['pending']
    if hp==120:
        totals={hp-q['hp']+q['pending'] for q in trace[contact:]}
        assert totals=={amount},(c['name'],c['attack'],c['mode'],'native queue conservation',totals)
    amounts.add(amount)
    assert amount>0 and trace[-1]['pending']==0
    assert all(0<=q['hp']<=hp for q in trace)
    if hp==1:
        assert trace[contact]['lethal']==1,(c['name'],c['attack'],'lethal decision was not at enqueue')
        lethal_at_enqueue+=1
    for a,b in zip(trace[contact:],trace[contact+1:]):
        assert a['pending']-b['pending'] in (0,1)
        assert a['hp']-b['hp'] in (0,1)
        if a['hp'] and a['pending']>b['pending']: assert a['hp']-b['hp']==1

sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(O/'MORTALK1.UZE').read_bytes();binary=(O/'MK.bin').read_bytes();fixture=bytearray(rom)
fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207])
n=struct.unpack_from('<I',fixture,8)[0];struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+n])&0xffffffff)
(D/'MORTALK1.UZE').write_bytes(fixture);copy_fixture(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nRenderPath=3\n')
api=proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256(rom).hexdigest())
try:
    proc=subprocess.Popen([str(D/'cuzebox.exe'),str(O/'MORTALK1.UZE')],cwd=D,startupinfo=startup_info(),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for _ in range(125):
        try:api=Api(port,False);break
        except OSError:time.sleep(.2)
    assert api
    api.command('LOAD_ROM WAIT '+str(D/'MORTALK1.UZE'))
    def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
    def read(n,size=1):return api.memory('SRAM',sym[n]&4095,size)
    def num(n,size=1):return int.from_bytes(read(n,size),'little')
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
    run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[1]);run('mk_presented');api.fixture_roster()
    calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
    ranges=[(int.from_bytes(binary[sym['net_state']+i*3:sym['net_state']+i*3+2],'little')&4095,binary[sym['net_state']+i*3+2]) for i in range(binary[sym['net_state_count']])]
    assert sum(n for a,n in ranges)==209
    def state():
        ram=api.memory('SRAM',0,4096);return b''.join(ram[a:a+n] for a,n in ranges)
    def pending(t):return int.from_bytes(read('mk_pending_damage',4)[t*2:t*2+2],'little')
    def damage(t):return int.from_bytes(read('mk_damage',4)[t*2:t*2+2],'little')
    def reset(t,hp):
        calls.call('GameNetworkState',{24:1});initial=(120-hp)*100+60
        for n,v in dict(mk_net_active=[1],mk_net_simulating=[1],mk_net_hold=[0],mk_net_keys=bytes(4),mk_game_mode=[1],mk_timer=[99],mk_x=[0,112],oldmotion=[255,255],mk_fighter=[1,1],mk_roster=[1,1],damage_fraction=[initial%120 if i==t else 60 for i in range(2)]).items():write(n,v)
        write('mk_damage',b''.join(struct.pack('<H',initial//120 if i==t else 0) for i in range(2)))
        return initial
    checked=[];replays=0
    for amount in sorted(amounts):
      for t in (0,1):
       for hp in (1,12,120):
        initial=reset(t,hp)
        calls.call('QueueDamage',{24:t,22:amount})
        assert pending(t)==amount and damage(t)==initial//120,'Contact debited HP before queue step'
        assert bool(calls.call('QueuedLethal',{24:t})['regs'][24])==(amount>=hp)
        for field in range(1,amount+2):
            # Recovery replacement cannot own or reset this queue.
            if field==2:
                write('mk_action',[14 if i==t else 0 for i in range(2)])
                write('mk_stun',[100 if i==t else 0 for i in range(2)])
            replay=amount in (8,19,30) and hp==12
            if replay:calls.call('GameRollbackState',{24:0,22:0})
            calls.call('Simulation')
            if replay:
                correct=state();calls.call('GameRollbackState',{24:0,22:1});calls.call('Simulation')
                assert state()==correct,('Pending queue missing from corrected replay',amount,t,hp,field)
                replays+=1
            steps=min(field,amount,hp)
            assert damage(t)==min(100,(initial+steps*100)//120),(amount,t,hp,field,'applied HP',damage(t))
            assert pending(t)==max(0,amount-field),(amount,t,hp,field,'pending',pending(t))
            assert bool(num('mk_round_state'))==(amount>=hp and field>=hp),(amount,t,hp,field,'early/late KO')
        checked.append([amount,t,hp])
      print('native queue',amount,flush=True)
    accumulation=[]
    for t in (0,1):
        initial=reset(t,120)
        for amount in (30,30,30,30,30):calls.call('QueueDamage',{24:t,22:amount})
        assert pending(t)==150 and damage(t)==0 and calls.call('QueuedLethal',{24:t})['regs'][24]
        for field in range(150):calls.call('Simulation')
        assert pending(t)==0 and damage(t)==100
        calls.call('QueueDamage',{24:t,22:30});calls.call('GameNetworkState',{24:1})
        assert read('mk_pending_damage',4)==bytes(4)
        accumulation.append(t)
    rules=json.loads((O/'damage-queue-rules.json').read_text())
    for ref in rules['references']:
        assert hashlib.sha256((O/ref['file']).read_bytes()).hexdigest()==ref['sha256']
    packed=bytes(v for row in rules['packed_nibbles'] for v in row)
    assert binary[sym['mk_native_strike_chip']:sym['mk_native_strike_chip']+35]==packed
    contact_base=json.loads((O/'assets.json').read_text())['contact_windows']['address']
    blocked=[]
    for f,row in enumerate(rules['blocked_strike_native_hp']):
      for kind,amount in enumerate(row):
       if f==0 and kind==6:continue # Unblockable Cage groin punch.
       for owner in (0,1):
        t=1-owner
        for face in (0,1):
            initial=reset(t,120)
            action=1 if kind in (0,1,8) else 2 if kind in (2,3,9) else 5 if kind==4 else 16 if kind==5 else 7
            tick=api.memory('SPIRAM',contact_base+f*30+kind*3,1)[0]
            write('mk_fighter',[f,f]);write('mk_roster',[f,f])
            write('mk_x',[(70 if face else 30) if i==owner else 50 for i in range(2)])
            write('mk_action',[action if i==owner else 0 for i in range(2)])
            write('mk_strike_kind',[kind if i==owner else 0 for i in range(2)])
            write('mk_action_tick',[tick if i==owner else 0 for i in range(2)])
            write('attack_facing',[face if i==owner else 1-face for i in range(2)])
            write('mk_stance',[(3 if action==7 else 2) if i==t else 0 for i in range(2)])
            calls.call('CombatContacts')
            assert int.from_bytes(read('mk_blocks',4)[t*2:t*2+2],'little')==1,(f,kind,owner,face,'block did not connect')
            assert pending(t)==amount-1 and damage(t)==(initial+100)//120,(f,kind,owner,face,'native chip queue',pending(t),damage(t))
            for field in range(1,amount):calls.call('Simulation')
            assert pending(t)==0 and damage(t)==(initial+amount*100)//120,(f,kind,owner,face,'native chip total')
            assert num('mk_round_state')==0
            blocked.append([f,kind,owner,face,amount])
      print('native blocked strikes',f,flush=True)
    from pose_preservation import compare_pack
    compare_pack(O/'damage-queues-opt/baseline',O)
    report.update(passed=True,native_trials=len(source['cases']),connected_source_trials=connected,
                  native_lethal_at_enqueue_cases=lethal_at_enqueue,native_amounts=sorted(amounts),
                  avr_cases=checked,corrected_field_replays=replays,accumulation_and_reset_slots=accumulation,
                  native_close_trials=84,blocked_strike_cases=blocked,
                  snapshot_bytes=209,assets_unchanged=True,scope=__doc__)
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    (D/'MORTALK1.UZE').unlink(missing_ok=True)
    (O/'damage-queues-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
