"""Attribute executed AVR cycles, including zero-sized assembly labels.

Profiles are separate from the uninstrumented frame-rate measurements. No
runtime or cartridge changes are made by this diagnostic.
"""
import argparse,bisect,collections,hashlib,json,subprocess
from check import Emulator,OUT

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--stage',type=int,default=0);ap.add_argument('--players',type=int,choices=(1,3),default=1);ap.add_argument('--fields',type=int,default=120);ap.add_argument('--combat',action='store_true');args=ap.parse_args()
    folder=OUT/'profiles'/f'{args.stage}-{args.players}-{"combat" if args.combat else "idle"}'
    e=Emulator(folder);a=e.api
    try:
        if args.stage:
            from check_campaign_avr import enter_stage
            sample=enter_stage(e,args.stage,args.players)
            a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait();a.command('STEP_OUT');a.wait();e.write('wolf_test_override',0)
        else:
            a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
            a.command('SET_INPUT 0 8 4');a.frames(120)
            if args.players==3:a.command('SET_INPUT 1 8 4')
            a.frames(12)
        while e.read('wolf_ticks',2)<300:a.frames(min(32,max(1,300-e.read('wolf_ticks',2))))
        keys=('wolf_presented','wolf_ticks','wolf_fields');before={k:e.read(k,2) for k in keys}
        a.command('PROFILE CLEAR');a.command('PROFILE ON')
        if args.combat:
            for at in range(0,args.fields,16):
                n=min(16,args.fields-at);step=at//16
                for p in range(2 if args.players==3 else 1):
                    direction=(128 if (step//4+p)%2==0 else 64)|(16 if step%8<4 else 32)
                    a.command(f'SET_INPUT {p} {1|direction|(256 if step%8==p*3 else 0)} {n}')
                a.frames(n)
        else:a.frames(args.fields)
        a.command('PROFILE OFF');after={k:e.read(k,2) for k in keys}
        samples=[]
        for at in range(0,32768,48):samples.extend(a.command(f'READ_PROFILE {at} 48')['samples'])
        symbols={};sizes={}
        for line in subprocess.check_output(['avr-nm','-n','-S',str(OUT/'OPWOLF.elf')],text=True).splitlines():
            f=line.split()
            if len(f) not in (3,4) or f[-2].lower() not in ('t','w'):continue
            start=int(f[0],16);name=f[-1]
            if len(f)==4:sizes[name]=int(f[1],16)
            symbols[start]=name
        starts=sorted(symbols);byname=collections.Counter()
        for s in samples:
            if not s['cycles']:continue
            idx=bisect.bisect_right(starts,s['pc']*2)-1
            name=symbols[starts[idx]] if idx>=0 else 'unknown'
            byname[name]+=s['cycles']
        def addr(name):return e.sym[name]
        def category(pc,name):
            if addr('WolfVideo')<=pc<addr('um_request.part.0') or addr('update_sound')<=pc<addr('WaitUs'):return 'Video scanout, sync and UART interrupt service'
            if addr('swap_grenade')<=pc<=addr('wz_5989')+8 or addr('wolf_rb')<=pc<addr('clock_fields'):return 'Gameplay simulation (including native source kernels)'
            if addr('WolfAimPad')<=pc<addr('WolfInputDecode')+sizes['WolfInputDecode'] or addr('WolfInputReset')<=pc<addr('wolf_rb') or addr('field_tick')<=pc<addr('field_tick')+sizes['field_tick']:return '60 Hz input and cursor preparation'
            if addr('WolfInputDecode')+sizes['WolfInputDecode']<=pc<addr('WolfInputReset') or name=='WolfDrawSprites':return 'Sprite pixel fetch and blending (excluding SPI routines)'
            if name.startswith(('SpiRam','spiram','iwlp','irlp')):return 'SPI transfer routines (rendering)'
            if name in ('compose','background','mark','pixel','hud','text_row.part.0','overlay_palette'):return 'Scene construction, dirty regions and HUD'
            if name=='bus_wait':return 'SPI/display access wait'
            if name in ('sample_step','clock_fields','now_ms','net_poll') or name.startswith(('WolfNet','um_','ump_','Uart')):return 'Input scheduling / network polling'
            if name=='main':return 'Main loop / presentation pacing'
            return 'Other / library routines'
        groups=collections.Counter()
        for s in samples:
            if not s['cycles']:continue
            pc=s['pc']*2;idx=bisect.bisect_right(starts,pc)-1;name=symbols[starts[idx]] if idx>=0 else 'unknown'
            groups[category(pc,name)]+=s['cycles']
        total=sum(groups.values())
        report={'uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
            'stage':args.stage,'players':args.players,'combat':args.combat,'fields':(after['wolf_fields']-before['wolf_fields'])&65535,
            'source_ticks':(after['wolf_ticks']-before['wolf_ticks'])&65535,'pictures':(after['wolf_presented']-before['wolf_presented'])&65535,
            'total_profiled_cycles':total,'groups':[{'category':n,'cycles':c,'percent':100*c/total} for n,c in groups.most_common()],
            'functions_excluding_callees':[{'function':n,'cycles':c,'percent':100*c/total} for n,c in byname.most_common(40)],
            'top_instructions':a.command('PROFILE_TOP 20 CYCLES')['entries']}
        (folder/'samples.json').write_text(json.dumps(samples));(folder/'profile.json').write_text(json.dumps(report,indent=2)+'\n')
        print(json.dumps({k:v for k,v in report.items() if k not in ('top_instructions',)},indent=2))
    finally:e.close()
if __name__=='__main__':main()
