"""Measure gameplay updates with the canonical CUzeBox; default level nine."""
import argparse,hashlib,json,shutil,socket,subprocess,time
from pathlib import Path
import check_emulator as em
import emulator_host
from check_emulator import Api,ROOT,OUT

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--firmware-dir',default='default')
    parser.add_argument('--label',default='after')
    parser.add_argument('--level',type=int,choices=range(1,102),default=9,
                        help='One-based game level; default 9. Use 10 to reproduce older reports.')
    parser.add_argument('--ticks',type=int,default=120)
    parser.add_argument('--players',type=int,choices=(1,2),default=1)
    parser.add_argument('--walk',action='store_true')
    parser.add_argument('--diagonal',action='store_true')
    parser.add_argument('--profile-update',type=int)
    parser.add_argument('--render-trace-update',type=int,help='Trace all handoffs within one update, with no fixed visible-player assumption')
    parser.add_argument('--checkpoint-update',type=int,
                        help='Trace five visible two-player checkpoints on one update')
    parser.add_argument('--stamp-update',type=int,
                        help='Trace six known stamps on the selected diagnostic update')
    parser.add_argument('--state-trace',action='store_true')
    parser.add_argument('--state-values',action='store_true')
    parser.add_argument('--fire',action='store_true')
    parser.add_argument('--second-input',action='store_true',help='Move/fire the second local hero too')
    parser.add_argument('--potion-update',type=int,action='append',default=[],
                        help='Give player one potions and press B on this zero-based update (repeatable)')
    parser.add_argument('--initial-bombs',type=int,choices=range(10),help='Seed inventory independently for shortened potion replays')
    parser.add_argument('--initial-frame',type=int,help='Pin the initial simulation frame for loader-independent comparisons')
    args=parser.parse_args()
    if args.second_input and args.players!=2:parser.error('--second-input requires two players')
    if any(not 0<=tick<args.ticks for tick in args.potion_update):parser.error('Potion update outside replay')
    if len(set(args.potion_update))!=len(args.potion_update) or len(args.potion_update)>9:
        parser.error('Choose up to nine distinct potion updates')
    if args.render_trace_update is not None:
        if not 0<=args.render_trace_update<args.ticks:parser.error('Render trace update outside replay')
        if args.checkpoint_update is not None or args.stamp_update is not None:parser.error('Choose one breakpoint trace mode')
        if any(0<=args.render_trace_update-t<=2 for t in args.potion_update):parser.error('Trace away from potion observation windows')
    firmware=ROOT/args.firmware_dir
    folder=ROOT/'build/monster-animation'/args.label
    folder.mkdir(parents=True,exist_ok=True)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    log=(folder/'emulator.log').open('w')
    proc=emulator_host.launch(folder/'GAUNT128.UZE',folder,log)
    api=None
    try:
        for _ in range(200):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        assert Path(api.command('GET_ROM_INFO')['path']).resolve()==(folder/'GAUNT128.UZE').resolve()
        def get(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n],z),'little')
        def put(n,v,z=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v.to_bytes(z,'little'))))
        def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait();return api.command('READ_REGS')['cycle']
        # Select the one-based requested level before the first world load.
        put('gauntlet_level',args.level-1);run('MonstersInit');put('player_count',args.players);run('gauntlet_frame_ready')
        assert get('gauntlet_level')==args.level-1 and not get('s240_error')
        assert get('player_count')==args.players
        fixture_start=dict(health=get('player_health',2),other_health=int.from_bytes(api.memory('SRAM',sym['other']+4,2),'little'),active=get('monster_active'))
        assert fixture_start['health'] and (args.players==1 or fixture_start['other_health']),fixture_start
        if args.initial_frame is not None:put('game_frame',args.initial_frame&65535,2)
        if args.initial_bombs is not None:put('player_bombs',args.initial_bombs)
        elif args.potion_update:put('player_bombs',len(args.potion_update))
        potion_events=[]
        potion_states={}
        schema=None
        if args.state_trace:
            from tas_checkpoint import fields
            schema=fields(api,firmware)
        start=get('s240_missed');start_yields=get('s240_yields') if 's240_yields' in sym else 0
        samples=[];profile=None;states=[];checkpoints=[];stamps=[]
        for tick in range(args.ticks):
            mask=(128 if tick<60 else 32 if tick<180 else 64 if tick<240 else 16) if args.walk else 0
            if args.diagonal and args.walk:
                mask|=32 if tick<60 else 64 if tick<180 else 16 if tick<240 else 128
            if args.fire and tick%20<8:mask|=256
            if args.second_input:
                second=((mask&80)<<1)|((mask&160)>>1)
                if args.fire and (tick+4)%20<8:second|=256
                api.command(f'SET_INPUT 1 {second} 1000')
            potion=tick in args.potion_update
            if potion:
                before_bombs=get('player_bombs')
                mask|=1
            api.command(f'SET_INPUT 0 {mask} 1000');api.command('STEP_INTO')
            begin=run('gauntlet_update_begin')
            if tick==args.profile_update:api.command('PROFILE CLEAR');api.command('PROFILE ON')
            if tick==args.stamp_update:
                for stamp in range(6):
                    entry=run('Stamp');regs=api.command('READ_REGS');rr=regs['regs']
                    x,y=rr[24],rr[22];refs=api.memory('SRAM',rr[20]+rr[21]*256,4)
                    palettes=api.memory('SRAM',rr[18]+rr[19]*256,4)
                    before=[]
                    for i in range(4):
                        cell=(y+(i>>1))*64+((x+(i&1))&63)
                        before.append([api.memory('SPIRAM',4128+cell,1)[0],api.memory('SPIRAM',7968+cell,1)[0]])
                    row=dict(x=x,y=y,mask=rr[16],refs=list(refs),palettes=list(palettes),before=before)
                    ret=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
                    api.command(f'RUN_TO {ret}');api.wait()
                    row['cycles']=api.command('READ_REGS')['cycle']-entry;stamps.append(row)
            traced=None
            if tick==args.render_trace_update:
                from trace_render_deadline import trace_update
                events,traced=trace_update(api,sym)
                (folder/'render-trace.json').write_text(json.dumps(dict(tick=tick,events=events),indent=2)+'\n')
            logic=traced['gauntlet_monsters_end'] if traced else run('gauntlet_monsters_end')
            if potion:
                event=dict(tick=tick,bombs_before=before_bombs,bombs_after=get('player_bombs'),
                           cursor=get('bomb_cursor'),active=get('monster_active'))
                potion_events.append(event)
            if any(0<=tick-press<=2 for press in args.potion_update):
                potion_states[tick]=dict(bombs=get('player_bombs'),cursor=get('bomb_cursor'))
            draw=traced['PlayerSpritesDraw'] if traced else run('PlayerSpritesDraw')
            if tick==args.checkpoint_update:
                checkpoints.append(dict(shots=list(api.memory('SRAM',sym['shots'],12)),enemy_shots=list(api.memory('SPIRAM',120160,36)),lobbers=list(api.memory('SPIRAM',97088+0x2f,14)),hint=get('render_enemy_shots'),monster_tick=get('monster_tick',2)))
                assert args.players==2,'Five-checkpoint tracing expects two visible players'
                def trace_checkpoint(checkpoint):
                    entry=run('RenderCheckpoint');regs=api.command('READ_REGS')
                    def raster():
                        values={n:get(n,2 if n=='s240_frames' else 1) for n in ('sync_phase','sync_pulse','first_render_line','s240_frames','sprite_count')}
                        values['timer1']=int.from_bytes(api.memory('IO',132,2),'little')
                        return values
                    row=dict(checkpoint=checkpoint,reserve=regs['regs'][24],begin_cycle=entry,
                             caller=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')*2,
                             begin=raster())
                    api.command(f"RUN_TO {row['caller']//2}");api.wait()
                    row.update(end_cycle=api.command('READ_REGS')['cycle'],end=raster())
                    checkpoints.append(row)
                for checkpoint in range(5):trace_checkpoint(checkpoint)
                shot_begin=run('DrawShots');shot_budget=api.command('READ_REGS')['regs'][24]
                shot_end=run('gauntlet_draw_hud')
                checkpoints.append(dict(shot_batch_cycles=shot_end-shot_begin,budget=shot_budget))
                inventory=(get('player_keys')<<4)|get('player_bombs')
                if not get('join_notice') and (get('hud_valid')!=1 or get('hud_inventory')!=inventory or get('hud_health',2)!=get('player_health',2) or get('hud_treasure',2)!=get('player_treasure',2)):
                    trace_checkpoint('hud')
                checkpoints.append(dict(hud={n:get(n,2 if n in ('player_health','hud_health') else 1) for n in ('hud_valid','hud_glyph_count','player_notice','player_health','hud_health')}))
            end=traced['gauntlet_frame_ready'] if traced else run('gauntlet_frame_ready')
            if tick==args.profile_update:
                api.command('PROFILE OFF')
                profile=[]
                # Replies are byte-bounded: a 128-entry request can silently
                # return fewer samples when counters have more digits.
                for base in range(0,32768,512):
                    profile+=api.commands([f'READ_PROFILE {pc} 64' for pc in range(base,base+512,64)])
                covered=[s['pc'] for block in profile for s in block['samples']]
                assert covered==list(range(32768)), 'Incomplete instruction profile'
            samples.append(dict(tick=tick,cycles=end-begin,logic=logic-begin,prepare=draw-logic,draw=end-draw,
                                missed=get('s240_missed'),work=get('monster_work'),tiles=get('monster_tiles',2) if 'monster_tiles' in sym else None,
                                health=get('player_health',2),moves=get('monster_moves',2) if 'monster_moves' in sym else None))
            if 's240_yields' in sym:samples[-1]['yielded']=get('s240_yields')
            if schema:
                ram=api.memory('SRAM',0,4096)
                state=b''.join(bytes(ram[(address+i)&4095] for i in range(size)) for name,address,size in schema)
                state+=api.memory('SPIRAM',96064,3072)+api.memory('SPIRAM',120000,256)
                row=dict(tick=tick,state_sha256=hashlib.sha256(state).hexdigest())
                if args.state_values:
                    row['values']={name:bytes(ram[(address+i)&4095] for i in range(size)).hex() for name,address,size in schema}
                    row['spi']=state[sum(size for name,address,size in schema):].hex()
                    row['cache']=api.memory('SRAM',sym['s240_cache'],1952).hex()
                if tick%60==0 or tick==args.ticks-1:
                    row['world_sha256']=hashlib.sha256(api.memory('SPIRAM',0,131072)).hexdigest()
                states.append(row)
        report=dict(binary_sha256=hashlib.sha256((folder/'GAUNT128.UZE').read_bytes()).hexdigest(),
                    fixture_start=fixture_start,level=args.level,players=args.players,walk=args.walk,diagonal=args.diagonal,fire=args.fire,updates=len(samples),missed_frames=(get('s240_missed')-start)&255,
                    average_cycles=sum(s['cycles'] for s in samples)/len(samples),max_cycles=max(s['cycles'] for s in samples),samples=samples)
        if args.second_input:report['second_input']=True
        if args.potion_update:
            for event in potion_events:
                samples_after=[dict(tick=t,**potion_states[t]) for t in range(event['tick'],event['tick']+3)
                               if t in potion_states]
                event['observations']=samples_after
                event['consumed_in_window']=any(s['bombs']<event['bombs_before'] for s in samples_after)
            report['potions']=potion_events
            report['final_potion_inventory']=get('player_bombs')
        report['partial_frames']=((get('s240_yields')-start_yields)&255) if 's240_yields' in sym else 0
        for field,initial,key in [('missed',start,'missed_frames'),('yielded',start_yields,'partial_frames')]:
            values=[initial]+[s.get(field,0) for s in samples]
            report[key]=sum((b-a)&255 for a,b in zip(values,values[1:]))
        report['black_frames']=report['missed_frames']-report['partial_frames']
        assert report['black_frames']>=0
        (folder/'profile.json').write_text(json.dumps(report,indent=2)+'\n')
        if profile is not None:(folder/'pc-profile.json').write_text(json.dumps(profile)+'\n')
        if checkpoints:(folder/'checkpoints.json').write_text(json.dumps(checkpoints,indent=2)+'\n')
        if stamps:(folder/'stamps.json').write_text(json.dumps(stamps,indent=2)+'\n')
        if states:(folder/'state-trace.json').write_text(json.dumps(dict(fields=[(n,z) for n,a,z in schema],states=states),indent=2)+'\n')
        print(json.dumps({k:v for k,v in report.items() if k!='samples'},indent=2))
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()

if __name__=='__main__':main()
