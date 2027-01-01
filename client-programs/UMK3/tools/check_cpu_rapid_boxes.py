"""Native HP/LP strike boxes on both CPU punch hands, from retail STRKTBL."""
import struct
from pathlib import Path
from native_fixture import Scene
from psx_assets import Disc
from source_combat import STRIKE_TABLES,CHARACTERS,check_executable

def exercise(api,symbols,reset):
    d=Disc(next((Path(__file__).resolve().parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
    exe=d.get('MK3.EXE');d.file.close();base=check_executable(exe)
    def data(address,fmt):return struct.unpack_from(fmt,exe,address-base+2048)
    s=Scene(api,symbols);cases=[]
    from native_picture import asset_dir
    import json
    fighters=json.loads((asset_dir()/'reactions.json').read_text())['fighters']
    def raw(n,size=2):return s.raw(n,size)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():run('mk_input_ready');s.store('mk_input_raw',bytes(4));run('mk_simulated')
    def scaled(x,percent):return (1 if x>=0 else -1)*(abs(x)*percent//100)
    for slot,f in enumerate((1,2,3,5,6,4,7,8)):
      for mirror in (False,True):
       for low in (0,1):
        reset(f,mirror);s.store('mk_no_repell',[255]);s.store('mk_dispatch_first',[slot&1])
        cpu=s.limits()['left']+160;other=cpu+(-32 if mirror else 32)
        s.place_roots([other<<16,cpu<<16]);s.face_players()
        for n in ('cpu_native_unbound','cpu_native_moving'):s.store(n,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_rapid',bytes(4));s.store('cpu_native_seeded',[1]);s.store('cpu_native_leaf',[7 if low else 21]);s.store('mk_game_mode',[0])
        table,=data(STRIKE_TABLES+CHARACTERS[slot]*4,'<I');address,=data(table+(3 if low else 2)*4,'<I')
        x,y,w,h,*_=data(address,'<hhhhHHH')
        for t in range(21):
            if t==20:
                # Move the victim beyond range: this checks the second hand's
                # real collision query without fabricating another hit.
                other=cpu+(-120 if mirror else 120);s.place_roots([other<<16,cpu<<16])
            field()
            if t not in (9,20):continue
            root=s.world()[1]*2+48+(raw('position_fraction')[1]>>3)
            left=root+(-scaled(x,80) if mirror else scaled(x-w,80))
            top=scaled(y,85)-fighters[slot]['ground']
            expected=(left,top,left+scaled(w,80),top+scaled(h,85))
            actual=struct.unpack('<hhhh',raw('mk_attack_box',16)[8:16])
            assert actual==expected,(f,mirror,low,t,'fixed CPU strike on both hands',actual,expected)
            assert raw('mk_strike_kind')[1]==low and raw('mk_punch_variant')[1]==low+(2 if t==20 else 0)
            assert not raw('cpu_native_unbound',1)[0]
            cases.append(dict(test='retail native CPU punch strike box',fighter=f,mirror=mirror,low=low,field=t,expected=list(expected),actual=list(actual),retail_strike=3 if low else 2))
      print('Native CPU punch boxes passed:',f,flush=True)
    return dict(passed=True,cases=cases,production_ready=False,scope='64 native strike-box comparisons on both hands of HP/LP, eight fighters and both directions. Retail STRKTBL is the coordinate oracle; this is separate from natural AI and overall source parity.')
