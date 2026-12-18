"""Compare the C/assembly frame builders and their cycle counts on actual AVR instructions."""
from pathlib import Path
import json,os,re,socket,subprocess,time
from emulator_api import Api
R=Path(__file__).resolve().parents[1];D=R/'build/assembly-probe';D.mkdir(parents=True,exist_ok=True)
def run(*args):return subprocess.check_output(list(map(str,args)),cwd=R,text=True,stderr=subprocess.STDOUT)
flags=['-mmcu=atmega644','-std=gnu99','-O2','-g','-mcall-prologues','-mrelax','-mstrict-X',
    '-fsigned-char','-fno-ipa-sra','-finline-limit=2','-ffunction-sections','-fdata-sections',
    '-DRCPROAM_VM_RAM_TILES=32','-I'+str(R),'-I'+str(D)]
# A nonrepeating flash pattern detects source-address errors across tile and
# page boundaries as well as incorrect pixel offsets.
seed=0x5a31;pattern=[]
for _ in range(16384):
    seed=(1664525*seed+1013904223)&0xffffffff;pattern.append(str(seed>>24))
(D/'vm_probe_tiles.inc').write_text(','.join(pattern)+'\n')
# Retain the production C particle implementation as the reference, with its
# actual art/palette plus transparent, opaque-black, ink and mixed-index frames.
app=(R/'RcProAm.c').read_text()
foot=app.split('/* footprints in screen tile cells */',1)[1].split('/* claim cells in the alternating order',1)[0]
foot=foot.split('#else',1)[1].split('#endif',1)[0]
(D/'vm_probe_footprints.inc').write_text('typedef struct{uint8_t x,y,visible,orientation,palette;} ProbeCar;\n'
    '#define RCP_SPRITE_SLOTS 8u\n#define RCP_CAR_SLOTS 4u\n#define RCPROAM_CAR_W 16u\n'
    '#define spr_fc rcproam_vm_edge_pixels\n#define spr_fr (rcproam_vm_edge_pixels+8u)\n'
    '#define spr_lc (rcproam_vm_edge_pixels+16u)\n#define spr_lr (rcproam_vm_edge_pixels+24u)\n'
    '__attribute__((noinline)) void RcpReferenceFootprints(const uint8_t *sprites,uint8_t fine_x,uint8_t fine_y){'
    'const ProbeCar *cars=(const void *)sprites;'+foot+'}\n')
pal=app.split('static const uint8_t particle_pal',1)[1].split(';',1)[0]
frames=app.split('static const uint8_t particle_px',1)[1].split(';',1)[0]
extra=[bytes(32),bytes([0x88]*32),bytes([0x77]*32),bytes((37*i+i//4)&255 for i in range(32))]
frames=frames.rsplit('}',1)[0]+''.join('{'+','.join(map(str,b))+'},\n' for b in extra)+'}'
body=app.split('static void BlitParticle8(',1)[1].split('/* Explicit custom ProcessSprites',1)[0]
body=body.split('#else',1)[1].split('#endif',1)[0]
(D/'vm_probe_particles.inc').write_text('#define RCP_PARTICLE_FRAMES 12u\n'
    'static const uint8_t particle_pal'+pal+';\nstatic const uint8_t particle_px'+frames+';\n'
    '__attribute__((noinline)) void RcpReferenceParticle(uint8_t frame,const uint8_t *tile_index,'
    'uint8_t cols,uint8_t xoff,uint8_t yoff,uint8_t ink){'+body+'}\n')
art=(R/'assets/car_sprites.c').read_text().split('const uint8_t rcproam_car_frame_pixels',1)[1].split('={',1)[1].split('};',1)[0]
raw=bytes(int(v,16) for v in re.findall('0x([0-9a-f]{2})',art))
compact=(R/'assets/car_frames_compact.c').read_text()
compressed=bytes(int(v,16) for v in re.findall('0x([0-9a-f]{2})',compact.split('rcproam_car_frames_lz[',1)[1].split('={',1)[1].split('};',1)[0]))
offsets=list(map(int,compact.split('rcproam_car_frame_offsets[17] PROGMEM={',1)[1].split('}',1)[0].split(',')))
sources=[compressed[offsets[i]:(offsets[i+1] if i<16 else len(compressed))] for i in range(17)]
for distance in range(1,126):
    sources.append(bytes(((distance+i)*13)&0x77 for i in range(distance))+bytes([127+distance,128-distance]))
for length in range(3,128):
    sources.append(bytes([0x35,128,length])+bytes((i*19)&0x77 for i in range(127-length)))
sources.append(bytes((i*29)&0x77 for i in range(128)))
blob=bytearray();offsets=[]
for i,source in enumerate(sources):
    result=bytearray();at=0
    while at<len(source):
        token=source[at];at+=1
        if token<128:result.append(token)
        else:
            distance=(token&127)+1;length=source[at];at+=1
            assert 3<=length<=128-len(result) and distance<=len(result)
            for _ in range(length):result.append(result[-distance])
    assert len(result)==128
    if i<17:assert result==raw[i*128:(i+1)*128]
    offsets.append(len(blob));blob+=source
(D/'vm_probe_expand.inc').write_text('#define EXPAND_SOURCE_COUNT '+str(len(sources))+'u\n'
    'static const uint8_t expand_blob[] PROGMEM={'+','.join(map(str,blob))+'};\n'
    'static const uint16_t expand_offsets[] PROGMEM={'+','.join(map(str,offsets))+'};\n'
    'static const uint8_t expand_car_pixels[] PROGMEM={'+','.join(map(str,raw))+'};\n')
try:
    run('avr-gcc',*flags,'-DRCP_VM_ASM_BUILDERS=0','-DRcProAmVmBuildRowAddresses=RcpReferenceRowAddresses',
        '-DRcProAmVmBuildEdgePixels=RcpReferenceEdgePixels','-DRcProAmVmBuildHotRows=RcpReferenceHotRows',
        '-DRcProAmVmBuildRamTileStreamSorted=RcpReferenceTileStream',
        '-c',R/'rcproam_spivram_mode.c','-o',D/'reference.o')
    run('avr-gcc',*flags,'-c',R/'tools/vm_builders_avr_test.c','-o',D/'test.o')
    for src,name in [('rcproam_vm_builders.s','builders'),('rcproam_car_blit.s','tiles'),('tools/vm_builders_abi_test.s','abi')]:
        run('avr-gcc',*flags,'-DRCP_VM_ASM_BUILDERS=1','-x','assembler-with-cpp','-Wa,-mno-link-relax','-c',R/src,'-o',D/(name+'.o'))
    # Use the production dispatch finalizer unchanged. Its raster targets are
    # inert labels here: only their stored addresses are compared by this test.
    raster=(R/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
    body=raster.split('RcProAmVmFinalizeHotTargets:',1)[1].split('/* Debug/compatibility aligned wrapper.',1)[0]
    equates='\n'.join(re.findall(r'^\.equ HOT_.*$',raster,re.M))
    targets=sorted(set(re.findall(r'pm\((rcproam_vm_\w+)\)',body)))
    (D/'finalizer.s').write_text('.section .text.RcProAmVmFinalizeHotTargets,"ax",@progbits\n'
        '.global RcProAmVmFinalizeHotTargets\n'+equates+'\nRcProAmVmFinalizeHotTargets:'+body+'\n'+
        '\n'.join(n+':\n.space 48' for n in targets)+'\n')
    run('avr-gcc',*flags,'-x','assembler-with-cpp','-Wa,-mno-link-relax','-c',D/'finalizer.s','-o',D/'finalizer.o')
    run('avr-gcc','-mmcu=atmega644','-mrelax','-Wl,--gc-sections','-Wl,--section-start=.rcp_aligned=0x800100',
        '-Wl,--section-start=.rcp_palette=0x800900','-Wl,--section-start=.data=0x800910',
        *[D/(n+'.o') for n in ['reference','test','builders','tiles','abi','finalizer']],'-o',D/'test.elf')
    run('avr-objcopy','-O','ihex','-R','.eeprom',D/'test.elf',D/'test.hex')
    run(R.parents[2]/'uzebox-master/bin/packrom',D/'test.hex',D/'test.uze',R/'gameinfo.properties')
except subprocess.CalledProcessError as exc:
    print(exc.output);raise
symbols={v[-1]:int(v[0],16) for line in run('avr-nm','-S',D/'test.elf').splitlines() if len(v:=line.split())==4}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nResidentBootloader=0\n')
with (D/'emulator.log').open('w') as log:
    process=subprocess.Popen([str(R/'build/emulator-sd/cuzebox'),str(D/'test.uze')],cwd=D,
        env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'},stdout=log,stderr=log)
    api=None
    try:
        for _ in range(150):
            try:api=Api(port,False);break
            except OSError:assert process.poll() is None;time.sleep(.1)
        assert api is not None
        api.command('LOAD_ROM WAIT '+str(D/'test.uze'));api.command('STACK_PROBE CLEAR')
        api.command('RUN_TO '+str(symbols['test_done']//2))
        deadline=time.monotonic()+120;progress=time.monotonic()+20
        while not api.command('GET_STATE')['paused']:
            assert time.monotonic()<deadline,'AVR builder probe timed out'
            if time.monotonic()>=progress:
                case=int.from_bytes(api.memory('SRAM',symbols['test_case'],2),'little')
                print('AVR probe running; current case',case,flush=True);progress+=20
            time.sleep(.02)
        def value(name,n=1):return int.from_bytes(api.memory('SRAM',symbols[name],n),'little')
        report=dict(passed=bool(value('test_passed')),failure=value('test_failure'),case=value('test_case',2),
            edge_cases=value('edge_cases',2),row_cases=value('row_cases',2),hot_cases=value('hot_cases',2),
            publish_cases=value('publish_cases',2),stream_cases=value('stream_cases',2),copy_cases=value('copy_cases',2),
            mask_cases=value('mask_cases',2),mask_c_cycles_max=value('mask_c_max',2),mask_asm_cycles_max=value('mask_asm_max',2),
            mask_c_empty_cycles=value('mask_c_zero',2),mask_asm_empty_cycles=value('mask_asm_zero',2),
            mask_c_full_far_cycles=value('mask_c_far',2),mask_asm_full_far_cycles=value('mask_asm_far',2),
            claim_cases=value('claim_cases',2),claim_c_cycles_max=value('claim_c_max',2),claim_asm_cycles_max=value('claim_asm_max',2),
            batch_cases=value('batch_cases',2),batch_c_cycles_max=value('batch_c_max',2),batch_asm_cycles_max=value('batch_asm_max',2),
            particle_cases=value('particle_cases',2),particle_c_cycles_max=value('particle_c_max',2),particle_asm_cycles_max=value('particle_asm_max',2),
            footprint_cases=value('footprint_cases',2),footprint_c_cycles_max=value('footprint_c_max',2),footprint_asm_cycles_max=value('footprint_asm_max',2),
            expand_cases=value('expand_cases',2),expand_old_cycles_max=value('expand_old_max',2),expand_asm_cycles_max=value('expand_asm_max',2),
            expand_real_cases=value('expand_real_cases',2),expand_real_old_cycles=value('expand_real_old_cycles',4),expand_real_asm_cycles=value('expand_real_asm_cycles',4),
            stream_c_cycles_max=value('stream_c_max',2),stream_asm_cycles_max=value('stream_asm_max',2),
            stack=api.command('STACK_PROBE'))
        for kind,reference in [('edge','c'),('row','c'),('hot','c'),('stream','c'),('copy','old'),('mask','c'),('claim','c'),('batch','c'),('particle','c'),('footprint','c'),('expand','old')]:
            for impl in [reference,'asm']:
                name=kind+'_'+impl+'_cycles';report[name]=value(name,4)
            count=report[kind+'_cases']
            if count:
                report[kind+'_'+reference+'_cycles_per_call']=report[kind+'_'+reference+'_cycles']/count
                report[kind+'_asm_cycles_per_call']=report[kind+'_asm_cycles']/count
                report[kind+'_cycle_reduction_percent']=100*(1-report[kind+'_asm_cycles']/report[kind+'_'+reference+'_cycles'])
        sizes={v[-1]:int(v[1],16) for line in run('avr-nm','-S',D/'test.elf').splitlines() if len(v:=line.split())==4}
        report['expand_real_cycle_reduction_percent']=100*(1-report['expand_real_asm_cycles']/report['expand_real_old_cycles'])
        report['function_bytes']={n:sizes[n] for n in ['RcpReferenceEdgePixels','RcProAmVmBuildEdgePixels','RcpReferenceRowAddresses','RcProAmVmBuildRowAddresses','RcpReferenceHotRows','RcProAmVmBuildHotRows','RcProAmVmPublishFrame','RcProAmVmBuildRamTileStreamSorted','RcpReferenceTileStream','RcpReferenceCopyTile64','RcpCopyTile64','RcpReferenceMaskList','RcProAmVmBuildMaskTileList','RcpReferenceClaimRect','RcpClaimSpriteRect','RcpReferenceCopyBatch','RcpCopyTilesFromIds','RcpReferenceParticle','RcpBlitParticle4','RcpReferenceFootprints','RcpBuildSpriteFootprints','RcpReferenceExpandCar3','RcpExpandCar3']}
        (D/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2),flush=True)
        assert report['passed'] and report['failure']==0
    finally:
        if api:api.close()
        process.terminate()
        try:process.wait(timeout=5)
        except subprocess.TimeoutExpired:process.kill();process.wait()
