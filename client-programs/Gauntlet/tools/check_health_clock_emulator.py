"""Actual firmware clock and demon-shot state, ABI, SPI and cycle checks."""
import hashlib,json,struct
from emulator_calls import Calls,ROOT,OUT
DEST=ROOT/'build/health-clock'
CLOCKS=[('normal',41,1,65,0,255,2,0,0),('phase',41,1,64,0,255,2,0,0),
 ('drain-both',0,1,64,0,255,2,0,0),('arrival',0,1,64,1,99,2,0,0),
 ('teleport',0,1,64,0,255,2,255,255),('zero-elapsed',0,0,64,0,255,2,0,0),
 ('lag',1,255,65535,0,255,2,0,0),('reset-ring',60,1,65,0,255,1,0,0)]
FIELDS=[('player_health',2),('player_dirty',1),('health_clock',1),('arrival_health_due',1),
 ('player_repellent',1),('player_repellent_time',1),('game_frame',2),
 ('monster_animation_clock',1),('monster_animation_phase',1),('other',33)]
DEMONS=[('other-kind',19,0,0,0,0,1),('too-close',20,0,0,0,0,1),
 ('unaligned',20,33,17,0,0,1),('axis-free',20,32,0,2,0,1),
 ('axis-last-slot',20,32,0,2,14,1),('axis-full',20,32,0,2,15,1),
 ('diagonal',20,32,32,3,0,127),('diagonal-miss',20,32,40,3,0,1),
 ('negative128',20,128,0,4,10,255),('wrap-sum',20,128,128,1,0,1),
 ('byte-coordinates',20,224,224,255,13,254)]

def capture(firmware,label):
    clock_rows=[];demon_rows=[]
    with Calls(firmware,DEST/('calls-'+label)) as c:
        c.mount();c.api.command('WRITE_MEM IO 95 0')
        for name,clock,elapsed,frame,transition,request,players,tp,otp in CLOCKS:
            for field,value,size in [('player_health',256,2),('player_dirty',17,1),
             ('health_clock',clock,1),('arrival_health_due',0,1),('game_frame',frame,2),
             ('player_count',players,1),('player_exit',0,1),('player_transition',transition,1),
             ('gauntlet_level_request',request,1),('player_teleport',tp,1),
             ('player_repellent',2,1),('player_repellent_time',1,1),
             ('monster_animation_clock',1,1),('monster_animation_phase',0xa1,1)]:c.put(field,value,size)
            other=bytearray([0x55]*33);struct.pack_into('<H',other,4,1)
            other[27]=0;other[30]=otp;other[31]=2;other[32]=1
            c.write('SRAM',c.sym['other'],other)
            c.write('SRAM',c.sym['s240_cache']+534,bytes([5,253]))
            _,cycles=c.call('HealthTick',[(24,elapsed,1)])
            state={n:c.api.memory('SRAM',c.sym[n],z).hex() for n,z in FIELDS}
            state['queue']=c.api.memory('SRAM',c.sym['s240_cache']+534,2).hex()
            clock_rows.append(dict(case=name,cycles=cycles,state=state))
        for name,kind,x,y,direction,mask,owner in DEMONS:
            mx,my=(250,255) if name=='byte-coordinates' else (17,23)
            c.put('player_px',((mx*4-x)*2)&65535,2)
            c.put('player_py',((my*4-y)*2)&65535,2)
            monster=struct.pack('<6BH',mx,my,kind,0x55,0xa5,0x3c,0x9abc)
            address=c.sym['s240_pair_lut']+224;c.write('SRAM',address,monster)
            shots=b''.join(struct.pack('<HHBB',100+i,200+i,i,(i+1 if mask&(1<<i) else 0)) for i in range(6))
            c.write('SPIRAM',120160,shots)
            value,cycles=c.call('DemonFire',[(24,owner,1),(22,address,2),(20,direction,1)])
            assert c.api.memory('SRAM',address,8)==monster
            state=dict(result=value,shots=c.api.memory('SPIRAM',120160,36).hex())
            demon_rows.append(dict(case=name,cycles=cycles,state=state))
        assert not c.api.command('READ_REGS')['sreg']&128
        return clock_rows,demon_rows,c.minimum_guard

def main():
    before_clock,before_demon,bguard=capture(DEST/'before','before')
    after_clock,after_demon,aguard=capture(OUT,'after')
    assert [r['state'] for r in before_clock]==[r['state'] for r in after_clock]
    assert [r['state'] for r in before_demon]==[r['state'] for r in after_demon]
    result=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),
      clock_before=before_clock,clock_after=after_clock,demon_before=before_demon,demon_after=after_demon,
      clock_cycles_saved={a['case']:a['cycles']-b['cycles'] for a,b in zip(before_clock,after_clock)},
      demon_cycles_saved={a['case']:a['cycles']-b['cycles'] for a,b in zip(before_demon,after_demon)},
      stack_guards=dict(before=bguard,after=aguard))
    (DEST/'emulator.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if not k.endswith(('_before','_after'))},indent=2))
if __name__=='__main__':main()
