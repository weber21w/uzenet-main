"""Field-by-field game-state trace across every fighter pair.

Each pair fights 420 fields of seeded input drawn from motion commands,
charges, button clusters, jumps and holds, so every special, throw and
projectile path is entered. After each field the static game state (every
SRAM variable outside video, audio, disk and input buffers) is read by name.

TRACE_SAVE=path writes the trace from this ROM; TRACE_REF=path compares this
ROM's trace with it and reports the first differing field and variables.
Use it to show a refactor leaves gameplay tick-identical. Only the pairs both
traces hold are compared. TRACE_RENUMBER='name:old=new,...' maps a byte
variable's values in the reference trace, for a change that only renumbers
them (mk_projectile:14=15,15=16 when Stryker's burst took kind 13).
TRACE_ADDRESSES='name:offset,...' names little-endian u32 SPI addresses
inside a variable: when the asset file grows they move, so each such field
must follow one consistent old-to-new address map and the rest of the
variable must match. TRACE_PAIRS='1v2,3v5' runs only those pairings.
`check_trace.py OLD NEW` compares two saved traces.
"""
import hashlib,json,os,random,struct
from pathlib import Path
from native_picture import asset_dir
from native_fixture import Scene
OUT=asset_dir()
FIELDS=420
DRAWING={'span_left','span_right','freeze_draw','freeze_draw_count','freeze_dirty','freeze_old','freeze_pending','mk_freeze_count','mk_freeze_blast','back','flip','mk_shown','mk_shot_draw','blood_scene','mk_draw_air','mk_banner_shown',
         'mk_slide_shown','mk_stage_shown','clone_stamps','input_irq_tick','line','row_end','full','valid','bounds','current_bounds','effects_dirty','shot_dirty','shot_bounds','banner_dirty','render_tick','mk_deadline_work','mk_presentations','mk_front_presentations','mk_row_scratch'}
# Timing, rendering, audio, disk and input-plumbing state may differ with code
# speed or layout; none of it feeds the simulation.
SKIP=('walk_','audio_','mixer','un_','fs','disk_','input_queue','sync','joypad','vsync','tile','mk_audio','mk_load',
      'mk_sfx','mk_music','mk_world_tick','mk_presented','mk_frame','oldmotion','oldfighter','mk_input_clock_phase',
      'ground_cache','__','CSWTCH','CardType','FatFs','spiram_','music_','sfx_','producer_','fadeActive')
def drawing(name):
    return name in DRAWING or name.startswith(('draw_','buffer_','hud_','shot_draw','old_shot','history_','blood_old','world_'))
U,D,L,R,RUN=16,32,64,128,4096  # Uzebox pad bits; buttons are 1,2,256,512,1024,2048


def variables(symbol_file):
    out=[];cache=None
    for line in Path(symbol_file).read_text().splitlines():
        p=line.split()
        if len(p)==3 and p[2]=='walk_cache':cache=int(p[0],16)&4095  # assembly: no size
        if len(p)!=4 or p[2] not in 'bBdD':continue
        address,size,name=int(p[0],16),int(p[1],16),p[3].split('.lto_priv.')[0]
        if not 0x800100<=address<0x801000 or any(name.startswith(s) for s in SKIP):continue
        out.append((name,address&4095,size))
    # Game state the engine keeps inside the disk cache between loads.
    out+=[('walk_cache[28:36]',cache+28,8),('walk_cache[122:168]',cache+122,46),('walk_cache[228:256]',cache+228,28)]
    return sorted(out)


def script(seed):
    rng=random.Random(seed);pads=[]
    buttons=[1,2,256,512,1024,2048,1|256,2|512,1024|512|2048]
    while len(pads)<FIELDS:
        f,b=R,L
        kind=rng.randrange(10)
        btn=rng.choice(buttons)
        if kind==0:steps=[f,0,f,f|btn]
        elif kind==1:steps=[D,D|f,f|btn]
        elif kind==2:steps=[b,0,f,f|btn]
        elif kind==3:steps=[D,D|b,b|btn]
        elif kind==4:steps=[b,0,b,b|btn]
        elif kind==5:steps=[f,D,b|btn]
        elif kind==6:steps=[D,0,D,D|btn]
        elif kind==7:steps=[rng.choice([U,U|f,U|b]),0,0,btn]
        elif kind==8:steps=[btn]*rng.randrange(1,8)+[0]
        else:steps=[rng.choice([0,f,b,D,512,f|512,b|512])]*rng.randrange(1,6)
        for s in steps:pads+= [s]*rng.randrange(2,4)
    return pads[:FIELDS]


def exercise(api,symbols,reset):
    scene=Scene(api,symbols)
    names=variables(api.symbol_file)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def state():
        ram=api.memory('SRAM',256,3840)
        return [ram[a-256:a-256+s] for _,a,s in names]
    trace={};starts={}
    ref=json.loads(Path(os.environ['TRACE_REF']).read_text()) if os.environ.get('TRACE_REF') else None
    fighters=[1,2,3,4,5,6,7,8]
    for a in fighters:
        for b in fighters:
            if os.environ.get('TRACE_PAIRS') and f'{a}v{b}' not in os.environ['TRACE_PAIRS'].split(','):continue
            reset(a);scene.write('mk_fighter',[a,b]);scene.write('mk_roster',[a,b])
            for name in ('oldfighter',):
                if name in symbols:scene.write(name,[a,b])
            scene.write('mk_x',[44,74]);scene.face_players()
            # FightRam (shake, combo message, CPU plan) sits in the untraced
            # loading raster; clear it so no banner carries across pairings.
            scene.write('mk_load_bitmap',[0]*20)
            p0,p1=script(f'p0 {a} {b}'),script(f'p1 {a} {b}')
            mirror=lambda k:(k&~(L|R))|(L if k&R else 0)|(R if k&L else 0)
            # Frames drawn between fields depend on code speed, so the video
            # clock is replaced by one sample per field: ConsumeInput's
            # floor(irq*55/60) on a counter that starts with each pairing.
            scene.write('mk_game_ticks',[0,0]);clock=0
            rows=[]
            run('mk_input_ready')
            # The reset's settling frames simulate a speed-dependent number of
            # fields, so each pairing starts from the reference ROM's state.
            key=f'{a}v{b}'
            if ref and key in ref['starts']:
                image=dict(zip(ref['names'],ref['starts'][key]))
                for name,address,size in names:
                    if name in image and not drawing(name):api.command(f'WRITE_MEM SRAM {address} '+' '.join(str(v) for v in bytes.fromhex(image[name])))
            starts[key]=[v.hex() for v in state()]
            for n in range(FIELDS):
                if n:run('mk_input_ready')
                scene.write('mk_input_raw',list(struct.pack('<2H',p0[n],mirror(p1[n]))))
                irq=1200+n;phase=irq%12;tick=irq-irq//12-(phase!=0)
                scene.write('mk_input_phase',[phase]);scene.write('mk_input_tick',[int(phase!=1)])
                scene.write('mk_input_clock',list(struct.pack('<H',tick)));scene.write('mk_input_elapsed',list(struct.pack('<H',(tick-clock)&65535 if n else 1)))
                clock=tick;run('mk_simulated')
                rows.append(state())
            trace[f'{a}v{b}']=rows
            print(a,b,hashlib.sha256(b''.join(b''.join(r) for r in rows)).hexdigest()[:16],flush=True)
    assert scene.raw('walk_missed',1)[0]==0
    data={k:[[v.hex() for v in row] for row in rows] for k,rows in trace.items()}
    report=dict(passed=True,fields=FIELDS,variables=len(names),pairs=len(trace))
    if os.environ.get('TRACE_SAVE'):
        Path(os.environ['TRACE_SAVE']).write_text(json.dumps(dict(names=[n for n,_,_ in names],starts=starts,trace=data)))
    if ref:report.update(compare(ref,dict(names=[n for n,_,_ in names],trace=data)))
    return report


def compare(ref,new):
    """Compare a new trace with a reference trace, pair by pair and field by
    field, under TRACE_RENUMBER and TRACE_ADDRESSES (module docstring)."""
    rnames=ref['names'];own={m:i for i,m in enumerate(new['names'])};theirs={m:i for i,m in enumerate(rnames)}
    common=[n for n in rnames if n in own]
    report=dict(missing=sorted(set(rnames)^set(own)))
    renumber={}
    for rule in filter(None,os.environ.get('TRACE_RENUMBER','').split(';')):
        name,values=rule.split(':');renumber[name]={int(a):int(b) for a,b in (v.split('=') for v in values.split(','))}
    addresses={}
    for rule in filter(None,os.environ.get('TRACE_ADDRESSES','').split(',')):
        name,offset=rule.rsplit(':',1);addresses.setdefault(name,[]).append(int(offset))
    moved={}  # old address -> new address, shared by every listed field
    def same(m,mine,old):
        if m in renumber:old=bytes(renumber[m].get(v,v) for v in bytes.fromhex(old)).hex()
        if mine==old:return True
        if m not in addresses:return False
        a,b=bytearray(bytes.fromhex(old)),bytearray(bytes.fromhex(mine))
        for o in addresses[m]:
            x,y=int.from_bytes(a[o:o+4],'little'),int.from_bytes(b[o:o+4],'little')
            # Equal is fine too: a field the game has not rewritten since the
            # start state was copied from the reference still holds its value.
            if x!=y and moved.setdefault(x,y)!=y:return False
            a[o:o+4]=b[o:o+4]=bytes(4)
        return a==b
    first={};report['compared_pairs']=sorted(k for k in new['trace'] if k in ref['trace'])
    for key in report['compared_pairs']:
        for n,(mine,old) in enumerate(zip(new['trace'][key],ref['trace'][key])):
            for m in common:
                if m not in first and not same(m,mine[own[m]],old[theirs[m]]):first[m]=(key,n)
    # Drawing runs between simulated fields; how far it got when a field
    # ends depends on code speed, not on the game.
    drawn={m:v for m,v in first.items() if drawing(m)}
    report['drawing_differs']=sorted(drawn)
    report['moved_addresses']=len(moved)
    game={m:v for m,v in first.items() if m not in drawn}
    assert not game,('game state differs (variable: pair, field)',game)
    assert len(set(moved.values()))==len(moved),'two old addresses map to one new address'
    report['compared']=True
    return report


if __name__=='__main__':
    import sys
    print(json.dumps(compare(json.loads(Path(sys.argv[1]).read_text()),json.loads(Path(sys.argv[2]).read_text())),indent=1))
