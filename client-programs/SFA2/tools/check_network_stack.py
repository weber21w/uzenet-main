"""Measure combat SP per AVR instruction using the private stack-probe emulator.

Run under WSL after build_stack_probe_emulator.py and check_compact_avr.py.
No game instructions, timing, published ROM or emulator are modified.
"""
from pathlib import Path
import argparse, hashlib, json, os, re, shutil, socket, struct, subprocess, time
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/network-stack';G=R/'build/audio-fifo'
F=Path('/mnt/c/uzenet-master/custom-firmware/build')
def run(*args,cwd=O):return subprocess.check_output(list(map(str,args)),cwd=cwd,text=True)
def symbols(path):
    return {a[-1]:int(a[0],16) for l in path.read_text().splitlines() if len(a:=l.split()) in (3,4)}
def main():
    parser=argparse.ArgumentParser();parser.add_argument('--profile',choices=['baseline','compact'],default='compact');parser.add_argument('--ids',default=','.join(map(str,[*range(14),15])));parser.add_argument('--report-name');parser.add_argument('--rom',type=Path);parser.add_argument('--symbols',type=Path);args=parser.parse_args()
    D=O/args.profile;D.mkdir(parents=True,exist_ok=True)
    sym=symbols(args.symbols or ((F/'sfa2-fit-compact.sym') if args.profile=='compact' else G/'SFA2-walk.sym'))
    static=(sym['__bss_end']&65535)-256
    if args.profile=='compact':
        dependency=D/'WALK.DAT'
        if not dependency.exists():os.link(G/'WALK.DAT',dependency)
        (D/'gameinfo.properties').write_text((G/'gameinfo.properties').read_text())
        run(R.parents[1]/'tools/packrom/packrom',F/'sfa2-fit-compact.hex','SFA2.uze','gameinfo.properties',cwd=D)
        rom=D/'SFA2.uze'
    else:rom=R/'default/SFA2.uze'
    if args.rom:
        # Keep the emulated SD directory small and isolated from export files.
        rom=D/'SFA2.uze';shutil.copy2(args.rom.resolve(),rom)
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
    api=proc=None;report={'passed':False,'profile':args.profile,'static_sram_bytes':static,'stack_capacity_bytes':4096-static,'cases':[]}
    log=(D/'emulator.log').open('w')
    try:
        proc=subprocess.Popen([str(O/'emulator/cuzebox'),str(rom)],cwd=D,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)
        for _ in range(150):
            try:api=Api(port,False);break
            except OSError:
                if proc.poll() is not None:raise RuntimeError((D/'emulator.log').read_text())
                time.sleep(.1)
        assert api,'API did not start'
        # A known SPH/SPL cross-page frame: committed SP 0x0ff0, then CALL
        # plus two PUSH => 0x0fec. Half-written SP 0x0f20 is not a real frame.
        asm=D/'stack-fixture.S';asm.write_text('''#include <avr/io.h>
.global __start,probe_begin,probe_end
__start:
 cli
 ldi r16,0x10
 out _SFR_IO_ADDR(SPH),r16
 ldi r16,0x20
 out _SFR_IO_ADDR(SPL),r16
probe_begin:
 ldi r16,0x0f
 out _SFR_IO_ADDR(SPH),r16
 ldi r16,0xf0
 out _SFR_IO_ADDR(SPL),r16
 rcall nested
probe_end:
 rjmp probe_end
nested:
 push r16
 push r17
 pop r17
 pop r16
 ret
''')
        run('avr-gcc','-mmcu=atmega644','-nostdlib',asm,'-o',D/'stack-fixture.elf')
        run('avr-objcopy','-O','ihex',D/'stack-fixture.elf',D/'stack-fixture.hex')
        (D/'stack-fixture.properties').write_text('name=Stack observer test\nyear=2026\n')
        run(R.parents[1]/'tools/packrom/packrom','stack-fixture.hex','stack-fixture.uze','stack-fixture.properties',cwd=D)
        fs={a[-1]:int(a[0],16) for l in run('avr-nm',D/'stack-fixture.elf').splitlines() if len(a:=l.split())==3}
        api.command('LOAD_ROM WAIT '+str(D/'stack-fixture.uze'))
        api.command(f'RUN_TO {fs["probe_begin"]//2}');api.wait();api.command('STACK_PROBE CLEAR')
        api.command(f'RUN_TO {fs["probe_end"]//2}');api.wait();v=api.command('STACK_PROBE')
        assert v['minimum_sp']==0xfec and v['raw_minimum_sp']==0xf20,v
        report['observer_fixture']=v
        api.command('LOAD_ROM WAIT '+str(rom));api.combat_boot(sym)
        def go(label='walk_presented'):
            api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
        def write(n,v,off=0):api.command(f'WRITE_MEM SRAM {(sym[n]+off)&4095} '+' '.join(map(str,v)))
        def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
        def checkpoint(name):
            v=api.command('STACK_PROBE');v.update(scene=name,stack_bytes=0x10ff-v['minimum_sp'],gap_bytes=v['minimum_sp']+1-(sym['__bss_end']&65535))
            report['cases'].append(v);print(json.dumps(v),flush=True);assert v['gap_bytes']>=0,('stack collision',v)
        api.command('STACK_PROBE CLEAR');go();checkpoint('initial combat asset load')
        profiles=json.loads((G/'command-grab-source.json').read_text());meta=json.loads((G/'assets.json').read_text())
        for identity in map(int,args.ids.split(',')):
            api.command('SET_INPUT 0 0 3');api.frames(3)
            api.command('SET_INPUT 0 8 3');go('GameReset')
            write('game_player',[identity]);write('game_opponent',[(identity+2)%3 if identity<3 else identity])
            api.command('SET_INPUT 0 0 3');go()
            while not read('walk_ready'):go()
            api.frames(200);go('GameSnapshot');write('presentation_mode',[0]);write('game_prefight',[0,0]);write('game_mode',[0]);write('game_difficulty',[2])
            write('game',[144,144],135)
            api.command('STACK_PROBE CLEAR')
            go('AudioGameEvents');write('game_sfx',[9,8]);write('game_voice',[255,255]);go()
            active=read('spiram_adpcm_sfx_active',2)
            assert active&255 and active>>8,('both SFX channels must be active',identity,active)
            # Physical pad inputs: walk, jump attacks, crouch attacks, QCF,
            # QCB and double QCF. CPU opponent and music continue normally.
            inputs=[(128,60),(16|1024,24),(0,24),(32|2048,30),(0,20),(32,3),(160,3),(128|1024,24),(0,28),(32,3),(96,3),(64|2048,36),(0,24),(32,3),(160,3),(128,3),(32,3),(160,3),(128|1024|512|2,40),(0,120)]
            states=set()
            for pad,frames in inputs:
                api.command(f'SET_INPUT 0 {pad} {frames+5}');api.command('STEP_INTO');api.frames(frames);go()
                raw=api.memory('SRAM',sym['game'],145);states.update([raw[2],raw[12]])
                if api.command('STACK_PROBE')['minimum_sp']<(sym['__bss_end']&65535)-1:checkpoint('stack collision detected during input sequence')
            checkpoint(f'fighter {identity}: CPU combat, input motions, music + dual SFX')
            report['cases'][-1]['states_sampled']=sorted(states)
            report['cases'][-1]['initial_dual_sfx_active']=bool(active&255 and active>>8)
            if identity in (9,10,11):
                for move in {9:[36,47],10:[82],11:[33,44,47]}[identity]:
                    go('GameSnapshot');write('game_mode',[1]);write('presentation_mode',[0]);write('game_prefight',[0,0]);api.command('SET_INPUT 0 0 3')
                    raw=bytearray(145);raw[28]=raw[58]=37;raw[141:143]=bytes([40,40])
                    struct.pack_into('<h8B',raw,0,160,20,0,0,144,0,0,0,0)
                    struct.pack_into('<h8B',raw,10,180,21,0,1,144,0,0,0,0);raw[144]=128
                    profile=next(p['profile'] for p in profiles if p['fighter']=={9:'birdie',10:'akuma',11:'zangief'}[identity] and p['move']==move)
                    write('command_throw_profile',struct.pack('<H',profile));write('sequence_age_high',[0,0]);write('command_victim_pose',struct.pack('<H',meta['fighter_registry'][identity][0]));write('game',raw)
                    api.command('STACK_PROBE CLEAR');api.command('STEP_INTO');api.frames(200);go();checkpoint(f'fighter {identity}: command throw {move}')
            # KO backdrop + both audio channels, rendering and meter updates.
            go('AudioGameEvents');write('game_sfx',[9,8]);write('game_voice',[255,255]);write('game_super_ko',[150]);write('game_meter_flash',[32,32])
            api.command('STACK_PROBE CLEAR');api.command('STEP_INTO');api.frames(170);go();checkpoint(f'fighter {identity}: super KO backdrop / audio / HUD')
        combat=[c for c in report['cases'] if c['scene']!='initial combat asset load']
        worst=max(combat,key=lambda c:c['stack_bytes']);report.update(passed=True,worst_combat=worst,rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),hardware_tested=False,scope='Instruction-level observed peak including video/audio interrupts in exercised offline combat paths. UART is inactive in this suite; check_network_game.py separately exercises the integrated online client. Not a static proof of every reachable path.')
    finally:
        if api:
            if not report['passed']:
                try:
                    api.command('PAUSE');report['failure_probe']=api.command('STACK_PROBE');report['failure_regs']=api.command('READ_REGS');report['failure_game']=list(api.memory('SRAM',sym['game'],145));report['failure_loader']={n:list(api.memory('SRAM',sym[n],1)) for n in ['walk_error','walk_ready']};print(json.dumps({'failure_probe':report['failure_probe'],'regs':report['failure_regs'],'loader':report['failure_loader']}),flush=True)
                except Exception as exc:report['failure_debug_error']=str(exc)
            api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
        log.close();(O/(args.report_name or args.profile+'-stack.json')).write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({'worst_combat':report['worst_combat'],'stack_capacity':report['stack_capacity_bytes']}),flush=True)
if __name__=='__main__':main()
