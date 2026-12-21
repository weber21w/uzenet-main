"""Focused blocker fixtures on the live AVR through CUEX's public debug API.

Only the isolated emulator's SRAM/SPI data is changed. Executable instructions
are untouched. Each case advances the normal physics function with interrupts.
"""
import struct
import re
from pathlib import Path

def finish_call(api,name):
    """Stop at the linked call's return PC without relying on unwinding."""
    listing=(Path(__file__).resolve().parents[1]/'default/MEGALEMM.lss').read_text()
    pattern=r'^\s*([0-9a-f]+):\s*((?:[0-9a-f]{2}\s+)+)\s*(?:r?call)\s+.*<'+re.escape(name)+r'>\s*$'
    returns=[(int(m[0],16)+len(m[1].split()))//2 for m in re.findall(pattern,listing,re.M)]
    assert len(returns)==1,(name,returns)
    api.command(f'RUN_TO {returns[0]}'); api.wait()
    assert api.command('READ_REGS')['pc']&0x7fff==returns[0],('return not reached',name)

def verify(api,sym,setup_only=False):
    def read(name,n=1): return api.memory('SRAM',sym[name],n)
    def put(region,address,data):
        if region=='SRAM': address &= 4095
        api.command(f'WRITE_MEM {region} {address} '+' '.join(map(str,data)))
    api.command('SET_INPUT 0 256 4'); api.frames(100)
    assert read('gameBits')[0]>>5==1,'selector not reached'
    put('SRAM',sym['input']+4,[37,60])
    api.command('SET_INPUT 0 256 4')
    for _ in range(20):
        api.frames(50)
        if read('gameBits')[0]>>5==3: break
    assert read('gameBits')[0]>>5==3,'gameplay not reached'
    assert int.from_bytes(read('levelMeta',2),'little')>96
    assert int.from_bytes(api.memory('SRAM',sym['levelMeta']+2,2),'little')>64
    if setup_only: return dict(passed=True,setup_only=True)
    pc=sym['physicsTick']//2
    api.command(f'BREAK SET {pc}')
    for _ in range(20):
        api.frames(50)
        if api.command('READ_REGS')['pc']&0x7fff==pc: break
    assert api.command('READ_REGS')['pc']&0x7fff==pc,('physics entry not reached',pc,api.command('READ_REGS'),read('gameBits',2).hex())
    # Clear air and lay a supported floor in six columns of collision tiles.
    for ty in range(3,7):
        for tx in range(5,11):
            rows=bytearray(8)
            if ty==5: rows[1]=255
            put('SPIRAM',0xc00+(ty*76+tx)*8,rows)
    # Limit active slots/spawning to the two fixture actors. LevelMeta initial
    # and required are bytes 4 and 5 in the existing packed AVR definition.
    put('SRAM',sym['levelMeta']+4,[2,2])
    put('SRAM',sym['spawned'],[2]); put('SRAM',sym['saved'],[0]); put('SRAM',sym['dead'],[0])
    for start in range(0,240,120): put('SRAM',sym['gameWork']+start,bytes(120))
    cases=[]
    specs=[('left_boundary',60,1,False,61,1),
           ('left_inside',61,1,False,60,-1),
           ('right_boundary',74,-1,False,73,-1),
           ('right_inside',73,-1,False,74,1),
           ('escaping',65,-1,False,64,-1),
           ('center_dead_zone',67,1,False,68,1),
           ('runner_inside',61,1,True,59,-1)]
    for index,(name,x,direction,runner,want_x,want_dir) in enumerate(specs):
        if index:
            api.command(f'BREAK SET {pc}'); api.frames(20)
            assert api.command('READ_REGS')['pc']&0x7fff==pc
        def actor(x,direction,state,timer=0):
            return struct.pack('<hhBBBBBB',x,40,state|((direction&3)<<4),0,0,0,timer,0)
        put('SPIRAM',0xfda8,actor(x,direction,1,128 if runner else 0)+actor(67,1,7))
        put('SRAM',sym['gameWork'],[x,40,0,1|(16 if direction>0 else 0)|(128 if runner else 0),67,40,0,23])
        api.command('BREAK CLEAR ALL'); finish_call(api,'physicsTick')
        raw=api.memory('SPIRAM',0xfda8,10)
        got_x,got_y=struct.unpack_from('<hh',raw)
        got_dir=1 if (raw[4]>>4)&3==1 else -1
        assert (got_x,got_y,got_dir,raw[4]&15)==(want_x,40,want_dir,1),(name,raw.hex(),want_x,want_dir)
        cases.append(dict(name=name,x=got_x,y=got_y,direction=got_dir,runner=runner))
    return dict(passed=True,cases=cases,normal_physics=True,executable_unchanged=True)

def verify_walker_assignments(api,sym):
    """After verify(), use the actual input/assignment path, then physics."""
    def read(name,n=1): return api.memory('SRAM',sym[name],n)
    def put(region,address,data):
        if region=='SRAM': address &= 4095
        api.command(f'WRITE_MEM {region} {address} '+' '.join(map(str,data)))
    def stop(name):
        pc=sym[name]//2
        api.command(f'BREAK SET {pc}')
        for _ in range(20):
            api.frames(50)
            if api.command('READ_REGS')['pc']&0x7fff==pc: break
        assert api.command('READ_REGS')['pc']&0x7fff==pc,('break not reached',name,api.command('READ_REGS'),read('gameBits',2).hex())
        api.command('BREAK CLEAR ALL')
    cases=[]
    for name,state,runner in [('walker',1,False),('runner',1,True),('lander',2,False)]:
        stop('Game_HandleInput')
        for ty in range(3,7):
            for tx in range(5,11):
                rows=bytearray(8)
                if ty==5: rows[1]=255
                put('SPIRAM',0xc00+(ty*76+tx)*8,rows)
        put('SRAM',sym['levelMeta']+4,[2,2])
        put('SRAM',sym['spawned'],[2]); put('SRAM',sym['saved'],[0]); put('SRAM',sym['dead'],[0])
        for start in range(0,240,120): put('SRAM',sym['gameWork']+start,bytes(120))
        put('SRAM',sym['cameraX'],[0,0]); put('SRAM',sym['cameraY'],[0,0])
        raw=struct.pack('<hhBBBBBB',60,40,state|16,0,0,0,128 if runner else 0,0)
        put('SPIRAM',0xfda8,raw)
        put('SRAM',sym['gameWork'],[60,40,0,state|16|(128 if runner else 0),0,0,0,0])
        bits=read('gameBits',2)
        put('SRAM',sym['gameBits']+1,[(bits[1]&0x87)|(8<<3)])
        put('SRAM',sym['levelMeta']+7+8,[2])
        put('SRAM',sym['input']+2,[16,0,60,40]) # pressed INPUT_A, cursor foot
        finish_call(api,'Game_HandleInput')
        assigned=api.memory('SPIRAM',0xfda8,10)
        assert (assigned[4]&63==50 and assigned[9]==255) if state==2 else (assigned[4]&63==49 and assigned[5]&8),(name,'assignment not accepted',assigned.hex())
        assert read('levelMeta',21)[15]==1,(name,'inventory not consumed')
        positions=[]
        expected_positions=[60,60,60,59] if state==2 else [60,58 if runner else 59]
        for tick,expected in enumerate(expected_positions):
            stop('physicsTick'); finish_call(api,'physicsTick')
            actor=api.memory('SPIRAM',0xfda8,10)
            x,y=struct.unpack_from('<hh',actor)
            pose=50 if state==2 and tick<2 else 49
            assert (x,y,actor[4]&63)==(expected,40,pose),(name,expected,actor.hex())
            positions.append(x)
        cases.append(dict(name=name,positions=positions,normal_assignment_path=True))
    return dict(passed=True,cases=cases)
