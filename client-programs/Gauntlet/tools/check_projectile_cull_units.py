"""Run AVR reference fixtures in native CUzeBox without avr-gdb."""
import argparse,json,re,shutil,socket,struct,subprocess,time,zlib
from pathlib import Path
import check_emulator as em
import emulator_host

ROOT=em.ROOT


def section(path,name):
    source=subprocess.check_output(['avr-gcc','-E','-P','-x','assembler-with-cpp','-mmcu=atmega644',str(ROOT/path)],text=True)
    match=re.search(r'\.section[ \t]+\.text\.'+re.escape(name)+r',',source)
    if match is None:raise ValueError((path,name))
    end=re.search(r'^[ \t]*\.section[ \t]',source[match.end():],re.M)
    return source[match.start():match.end()+end.start() if end else len(source)]


def run_suite(suite):
    out=ROOT/'build/128k-projectile-cull/units'/suite;out.mkdir(parents=True,exist_ok=True)
    if suite=='compose':
        test=(ROOT/'tests/projectile_compose_test.c').read_text()
        assembly=''.join(section('foreground.S',n) for n in ('ComposeProjectile','ProjectilePrepare','ProjectileCompose','ProjectileSlots'))
        assembly+=section('video-init.S','ProjectileRowMask');cases=40960
    elif suite=='slots':
        test=(ROOT/'tests/projectile_slots_test.c').read_text()
        test=test.replace('ProjectileSlots(left,top,actual+1);','''ProjectileSlots(left,top,actual+1);
            u8 flags;asm volatile("in %0,__SREG__":"=r"(flags));
            u8 visible=0;for(u8 i=1;i<=6;++i)if(expected[i]!=255)visible=1;
            CHECK(!!(flags&64)==visible);''')
        assembly=section('foreground.S','ProjectileSlots');cases=256*64*68
    elif suite=='shot-draw':
        test=(ROOT/'tests/shot_draw_test.c').read_text()
        test+='\ns16 cull_px,cull_py;\n'
        assembly=section('foreground.S','DrawShots')+section('foreground.S','DivideByTen')+'''
.section .text.ProjectilePrepare,"ax",@progbits
.global ProjectilePrepare
ProjectilePrepare:
    sts cull_px,r24
    sts cull_px+1,r25
    sts cull_py,r22
    sts cull_py+1,r23
    set
    ret
.section .text.ProjectileCompose,"ax",@progbits
.global ProjectileCompose
ProjectileCompose:
    lds r24,cull_px
    lds r25,cull_px+1
    lds r22,cull_py
    lds r23,cull_py+1
    jmp ComposeProjectile
''';cases=86016
    elif suite=='pursuit':
        test=(ROOT/'tests/pursuit_test.c').read_text()
        test=test.replace('int main(void){', '''extern u8 Facing(s8,s8);
int main(void){
 const u8 faces[9]={5,4,3,6,4,2,7,0,1};
 for(s8 y=-1;y<=1;++y)for(s8 x=-1;x<=1;++x)CHECK(Facing(x,y)==faces[(y+1)*3+x+1]);''')
        assembly=subprocess.check_output(['avr-gcc','-E','-P','-x','assembler-with-cpp','-mmcu=atmega644',str(ROOT/'pursuit.S')],text=True)
        assembly+=section('normal-asm/monsters.S','Facing')+'\n.global Facing\n'
        cases=38400
    elif suite=='player-motion':
        test=(ROOT/'tests/player_motion_test.c').read_text().replace('../player-motion.inc',str(ROOT/'player-motion.inc'))
        assembly=section('player-motion.S','PlayerMotion');cases=32768
    elif suite=='player-motion-pure':
        test=(ROOT/'tests/player_motion_pure_test.c').read_text().replace('../player-motion.inc',str(ROOT/'player-motion.inc'))
        assembly=section('player-motion.S','PlayerMotion');cases=32768
    elif suite=='player-tick':
        test=(ROOT/'tests/player_tick_test.c').read_text()
        assembly=section('player-tick.S','PlayerTick');cases=32768
    elif suite=='checkpoint':
        test=(ROOT/'tests/render_checkpoint_busy_test.c').read_text()
        assembly=section('normal-asm/Gauntlet.S','RenderCheckpoint')+'\n.global RenderCheckpoint\n';cases=9216
    elif suite=='actor-scan':
        test=(ROOT/'tests/actor_scan_cached_test.c').read_text().replace('../nes-cache.h',str(ROOT/'nes-cache.h'))
        assembly=section('actor-scan.S','NesActorScan')+section('tests/reference/actor_scan_cached.S','NesActorScanReference');cases=1024
    elif suite=='movement':
        test=(ROOT/'tests/movement_spi_test.c').read_text().replace('../nes-cache.h',str(ROOT/'nes-cache.h'))
        test=test.replace('u8 s240_cache[2048];','u8 s240_cache[2048] __attribute__((aligned(256)));')
        assembly=''.join(section('actor-probes.S',n) for n in ('MoveMask','Occupy','PlayerBumpAt'))
        reference=(ROOT/'tests/reference/move_mask_scan.S').read_text().replace('.Lmask_', '.Lreference_mask_')
        reference=reference.replace('s240_cache+768','s240_cache+NES_CACHE_HEADS').replace('-(s240_cache))','-(s240_cache+NES_CACHE_LINKS))')
        assembly='#include "'+str(ROOT/'nes-cache.h')+'"\n'+assembly+reference
        assembly+=section('foreground.S','ClearDirection')
        assembly+='.section .progmem.direction_masks'+(ROOT/'foreground.S').read_text().split('.section .progmem.direction_masks',1)[1].split('.section',1)[0]
        registers=[0,*range(18,25),26,27,30,31]
        for name,target in [('SpiRamWriteU8','WriteByte'),('SpiRamWriteU16','WriteWord')]:
            assembly+=f'.global {name}\n{name}:\n'
            assembly+=''.join(f'    push r{r}\n' for r in registers)+f'    call {target}\n'
            assembly+=''.join(f'    pop r{r}\n' for r in registers[::-1])+'    ret\n'
        cases=38080
    elif suite in ('monster-move','slime'):
        test=(ROOT/'tests'/f"{suite.replace('-', '_')}_test.c").read_text()
        test=test.replace('../nes-cache.h',str(ROOT/'nes-cache.h'))
        test=test.replace('../slime.inc',str(ROOT/'slime.inc'))
        assembly=subprocess.check_output(['avr-gcc','-E','-P','-x','assembler-with-cpp','-mmcu=atmega644',
                                         str(ROOT/f'{suite}.S')],text=True)
        cases=32768 if suite=='monster-move' else 16384
    elif suite=='contact':
        test=(ROOT/'tests/contact_cache_test.c').read_text().replace('../nes-cache.h',str(ROOT/'nes-cache.h'))
        assembly=section('actor-probes.S','ContactAt');cases=4096
        # Match the production leaf contract around C reference mocks.
        # The real-ROM contact benchmark pins these preserved registers.
        for name in ('SpiRamReadU8','MovingX'):
            test=test.replace(name+'(', 'Mock'+name+'(')
            assembly+=f'\n.global {name}\n{name}:\n'
            registers=(19,20,21,26,27)
            assembly+=''.join(f'    push r{r}\n' for r in registers)
            assembly+=f'    call Mock{name}\n'
            assembly+=''.join(f'    pop r{r}\n' for r in registers[::-1])+'    ret\n'

    elif suite=='collision-cull':
        test=(ROOT/'tests/collision_cull_test.c').read_text().replace('../nes-cache.h',str(ROOT/'nes-cache.h'))
        test=test.replace('u8 s240_cache[2048];','u8 s240_cache[2048] __attribute__((aligned(256)));')
        assembly=''.join(section('actor-probes.S',n) for n in ('PlayerObstruction','DiagonalTarget'))
        assembly+=''.join(section('foreground.S',n) for n in ('ActorOverlap','DiagonalClearance'))
        cases=15360
    elif suite=='hero-rows':
        test=(ROOT/'tests/hero_rows_test.c').read_text().replace('../player_codec.h',str(ROOT/'player_codec.h'))
        test=test.replace('pair_encode[256] PROGMEM __attribute__((used))','pair_encode[256] PROGMEM __attribute__((used,aligned(256)))')
        test=test.replace('pair_decode[256] PROGMEM __attribute__((used))','pair_decode[256] PROGMEM __attribute__((used,aligned(256)))')
        assembly=''.join(section('video-init.S',n) for n in ('ComposeHeroRow','ComposeHeroRows'))
        assembly+=(ROOT/'tests/reference/pair_composition.S').read_text().replace('.Lhero_', '.Lreference_hero_');cases=4096
    elif suite=='stamp':
        test=(ROOT/'tests/stamp_test.c').read_text().replace('../default/level.h',str(ROOT/'default/level.h'))
        assembly=section('foreground.S','Stamp');cases=139264
    elif suite=='swap':
        test=(ROOT/'tests/player_swap_busy_test.c').read_text()
        groups=[('player_px',0,2),('player_py',2,2),('player_health',4,2),('player_treasure',6,2),('player_moves',8,2),
            ('s240_x',10,2),('s240_y',12,2),('player_x',14,2),('player_direction',16,1),('player_keys',17,1),
            ('player_bombs',18,1),('player_pose',19,1),('player_attack',20,2),('player_dirty',22,1),('bomb_held',23,1),
            ('player_firing',24,1),('player_rank',25,1),('player_notice',26,1),('player_exit',27,1),('player_class',28,1),
            ('player_upgrades',29,1),('player_teleport',30,1),('player_repellent',31,1),('player_repellent_time',32,1),('player_effects',33,4)]
        layout=['asm(".global other\\n.set other,other_raw+1");'];mapping=[None]*37
        for i,(name,offset,length) in enumerate(groups):
            physical=1+(i*7%25)*4
            layout.append(f'asm(".global {name}\\n.set {name},primary_raw+{physical}");')
            for j in range(length):mapping[offset+j]=physical+j
        assert all(value is not None for value in mapping) and len(set(mapping))==37
        layout.append('static const u8 byte_map[37] PROGMEM={'+','.join(map(str,mapping))+'};')
        (out/'swap-layout.h').write_text('\n'.join(layout)+'\n')
        assembly=section('actor-probes.S','PlayerSwap');cases=65536
    else:raise ValueError(suite)
    shutil.copytree(ROOT/'tests/reference',out/'reference',dirs_exist_ok=True)
    if suite=='stamp':
        p=out/'reference/stamp.c';p.write_text(p.read_text().replace('        monster_tiles+=count;',''))
    (out/'test.c').write_text(test);(out/'kernel.S').write_text(assembly)
    subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-fwrapv','-ffunction-sections','-fdata-sections',
        '-Wl,--gc-sections',str(out/'test.c'),str(out/'kernel.S'),'-o',str(out/'test.elf')],check=True)
    symbols=subprocess.check_output(['avr-nm','-n',str(out/'test.elf')],text=True)
    (out/'Gauntlet.sym').write_text(symbols)
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(out/'test.elf'),str(out/'test.bin')],check=True)
    code=(out/'test.bin').read_bytes();header=bytearray(512);header[:8]=b'UZEBOX\x01\0'
    struct.pack_into('<I',header,8,len(code));struct.pack_into('<I',header,334,zlib.crc32(code))
    rom=out/'GAUNT128.UZE';rom.write_bytes(header+code)
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nResidentBootloader=0\nAudioMasterVolume=0\n')
    log=(out/'emulator.log').open('w');proc=emulator_host.launch(rom,out,log);api=None
    try:
        em.OUT=out;deadline=time.monotonic()+25
        while api is None:
            try:api=em.Api(port,skip_frontend=False)
            except OSError:
                if proc.poll() is not None or time.monotonic()>deadline:raise
                time.sleep(.1)
        api.command('EMU_SET resident_bootloader 0');api.command('LOAD_ROM WAIT '+rom.as_posix())
        api.command(f'RUN_TO {sym["test_done"]//2}');deadline=time.monotonic()+240
        while not api.command('GET_STATE')['paused']:
            if time.monotonic()>deadline:raise TimeoutError(suite)
            time.sleep(.05)
        passed=api.memory('SRAM',sym['passed'],1)[0];failure=int.from_bytes(api.memory('SRAM',sym['failure'],2),'little')
        assert passed==1 and failure==0,(suite,passed,failure)
        if suite in ('player-tick','monster-move','slime','collision-cull','contact','player-motion','player-motion-pure','pursuit'):
            actual_cases=int.from_bytes(api.memory('SRAM',sym['cases'],2 if suite=='slime' else 4),'little')
            assert actual_cases==cases,(suite,actual_cases,cases)
        result=dict(passed=True,suite=suite,cases=cases,native_avr=True,
            scope={'pursuit':'38400 target/distance/stealth/repellent reference cases plus all nine Facing vectors using the shared table.', 'player-motion-pure':'Retained C with immutable per-endpoint collision oracle; exact effects/state, ordered query subsequence, all heroes/upgrades, sliding and coordinate wrap.', 'player-motion':'Retained C movement orchestration with exact ordered callbacks and changing per-probe mock results.', 'contact':'Independent contact-list oracle: ordered SPI/X reads, both cache bands, owner exclusion, Y boundaries, key half-width and X seams.', 'collision-cull':'Production overlap and clearance versus retained C: cached Y, kind filters, ordered actor lists, terrain corners and diagonals.', 'monster-move':'Retained C state and ordered movement effects; compares only direction-relevant bits at ClearDirection.', 'slime':'Retained C, all state bytes and ordered effects; compares only direction-relevant bits at ClearDirection.', 'player-tick':'Original C orchestration: 32768 button/player/state combinations, ordered callbacks, death/revival, teleport, pickups, potion edges, movement, shots and pose.', 'checkpoint':'Independent C checkpoint model, ordered callbacks, mutable handoff state, frame/counter wrap and no-publication cases.', 'actor-scan':'Retained scan and independent general-read mapping: full cache/ordered callback comparison, potion deletion, resume, budget, range/timer filters and mutated sentinel cursor.', 'movement':'4096 full and 32768 direction-filtered perimeter scans against retained AVR reference; 192 occupancy order/seam cases and 1024 bump dispatch cases.', 'stamp':'Normal non-diagnostic Stamp against retained C: exact tile/descriptor/SPI-row traces and scratch bytes.', 'hero-rows':'Retained arithmetic AVR row reference; all fine X/Y offsets, heights 0/8/16/24, four hurt values, clipped/exhausted slots and full cache guards.', 'swap':'Independent array oracle for all37 context bytes, scattered primary fields, every byte outside fields guarded and double swap restores original.'}.get(suite,'Original C reference; slots also checks SREG.T; shot orchestration uses always-visible mock leaves.'))
        (out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
        return result
    finally:
        if api:api.close()
        proc.terminate();proc.wait(timeout=10);log.close()


if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('suite',choices=('compose','slots','shot-draw','stamp','swap','hero-rows','movement','actor-scan','checkpoint','player-tick','monster-move','slime','collision-cull','contact','player-motion','player-motion-pure','pursuit','all'),default='all',nargs='?')
    args=parser.parse_args()
    for suite in (('compose','slots','shot-draw') if args.suite=='all' else (args.suite,)):run_suite(suite)
