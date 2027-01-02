"""Verify real loading banks, live HSync audio, retries and retained graphics."""
import argparse,hashlib,json,re,shutil,socket,subprocess,time
from pathlib import Path
from native_picture import asset_dir
from emulator_api import Api

ROOT=Path(__file__).resolve().parents[1]


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--artifacts',type=Path,default=asset_dir());parser.add_argument('--rom',type=Path);parser.add_argument('--sd-preset',choices=['SLOW','NORMAL','FAST']);parser.add_argument('--retry-fault',action='store_true');parser.add_argument('--diagnostic-program',type=Path);parser.add_argument('--run-dir',type=Path,required=True);parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args();art=args.artifacts.resolve();run=args.run_dir.resolve();run.mkdir(exist_ok=True,parents=True)
    rom=(args.rom or art/'UMK3.UZE').resolve();shutil.copy2(rom,run/'UMK3.UZE');blob=rom.read_bytes()
    binary=(art/'MK.bin').read_bytes();payload=(art/'UMK3.ALL').read_bytes()
    assert blob[61952:]==payload,'Data carrier payload differs from exported bank'
    if not args.diagnostic_program:assert blob[512:512+len(binary)]==binary,'ROM differs from linked program'
    program_path=run/'UMK3.UZE'
    if args.diagnostic_program:
        assert 61440<len((art/'MK.bin').read_bytes())<=65536,'Diagnostic is for oversized internal builds only'
        shutil.copy2(args.diagnostic_program,run/'loader.hex');program_path=run/'loader.hex'
    symbols={p[-1].split('.lto_priv.')[0]:int(p[0],16) for l in (art/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
    listing=(art/'MK.lss').read_text().split('<mk_loading_ready>:',1)[1]
    end=int(re.search(r'^\s*([0-9a-f]+):[^\n]*\bsts\b[^\n]*<walk_error>',listing,re.M)[1],16)+4
    config=run/'config.cfg';config.write_text('SpiRamPagesMode=8\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=0\n')
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    log=(run/'emulator.log').open('w');proc=subprocess.Popen([str(ROOT.parents[1]/'tools/CUzeboxEX/cuzebox'),'--headless','--paused','--unthrottled','--api-port',str(port),'--config',str(config),str(program_path)],cwd=run,stdout=log,stderr=log)
    api=None;report=dict(passed=False,uze_sha256=hashlib.sha256(blob).hexdigest(),loads=[],
        linked_program_sha256=hashlib.sha256(binary).hexdigest(),payload_sha256=hashlib.sha256(payload).hexdigest(),
        checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
    if args.diagnostic_program:
        report['diagnostic_data_carrier_sha256']=report.pop('uze_sha256')
        report['diagnostic_hex_sha256']=hashlib.sha256(args.diagnostic_program.read_bytes()).hexdigest()
        report['production_ready']=False;report['split_diagnostic_only']=True
    try:
        for _ in range(100):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        if args.sd_preset:report['sd_preset']=api.command('SD_PRESET '+args.sd_preset)
        api.command(f'RUN_TO {symbols["main"]//2}');api.wait()
        assert api.memory('FLASH',0,len(binary))==binary,'Emulator is not executing the linked program'
        report['emulator_flash_verified']=True
        guard=symbols['__bss_end']&65535
        api.command('STACK_PROBE ON')
        api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*16))
        assert api.memory('SRAM',guard,16)==bytes([165])*16,'loading stack reserve was not initialized'
        report['stack_guard_planted']=True
        def run_to(address):api.command('STEP_INTO');api.command(f'RUN_TO {address//2}');api.wait()
        def label(n):run_to(symbols[n])
        def value(n):return api.memory('SRAM',symbols[n],1)[0]
        def measure(name):
            label('mk_loading_ready');start=api.command('READ_REGS')['cycle']
            assert value('walk_error')==255 and value('mk_capture_input')==0
            assert api.memory('SRAM',symbols['pre_vsync_user_callback'],2)==bytes(2)
            assert int.from_bytes(api.memory('SRAM',symbols['post_vsync_user_callback'],2),'little')==symbols['CaptureInput']//2
            assert value('spiram_adpcm_music_active')==0 and api.memory('SRAM',symbols['spiram_adpcm_sfx_active'],2)==bytes(2)
            if args.retry_fault:
                api.command('SD_FAULT SET 0 REJECT 4 ONCE CMD 17')
            # Breakpoints/profile count real interrupts while foreground SD/SPI
            # transactions run. No simulated callbacks or stopped timer here.
            def hits(name):return api.command(f'READ_PROFILE {symbols[name]//2} 1')['samples'][0]['hits']
            api.command('PROFILE CLEAR');api.command('PROFILE ON');label('walk_video');api.command('PROFILE OFF')
            copies=hits('CopyDiskBank');cadence=[]
            for _ in range(2):
                api.command('PROFILE CLEAR');api.command('PROFILE ON');label('walk_video');api.command('PROFILE OFF')
                sample=api.command(f'READ_PROFILE {symbols["audio_mix_three"]//2} 1')['samples'][0]['hits']
                call=api.command(f'READ_PROFILE {symbols["update_sound"]//2} 1')['samples'][0]['hits']
                assert sample==call==262,(name,sample,call,'loading audio cadence')
                cadence.append(sample);copies+=hits('CopyDiskBank')
            api.command('PROFILE CLEAR');api.command('PROFILE ON');run_to(end);api.command('PROFILE OFF')
            stop=api.command('READ_REGS')['cycle'];copies+=hits('CopyDiskBank')
            if args.retry_fault:
                fault=api.command('SD_FAULT STATUS')
                assert fault['rules'][0]['fired']>0,(name,fault,'SD retry fault was not exercised')
                report.setdefault('retry_faults',[]).append(dict(load=name,rule=fault['rules'][0]))
            assert value('walk_error')==0
            if json.loads((art/'timer-bits.json').read_text()).get('storage')=='resident_spi' and name in ('cold_match','warm_match'):
                history=api.memory('SRAM',symbols['bounds']+444,symbols['mk_shot_slots']*2*5)
                assert history==bytes(len(history)),'SD scratch left stale projectile history'
                assert api.memory('SRAM',symbols['valid'],2)==bytes(2),'SD transition did not invalidate both planes'
                report.setdefault('history_reset_checks',[]).append(dict(load=name,bytes=len(history),both_planes_invalidated=True))
            report['loads'].append(dict(name=name,cycles=stop-start,seconds=(stop-start)/28636360,loading_samples_per_field=cadence,copy_bank_calls=copies))
            print(name,round((stop-start)/28636360,3),'emulated seconds',flush=True)
        def confirm():
            api.command(f'WRITE_MEM SRAM {symbols["mk_game_mode"]&4095} 0')
            api.command('SET_INPUT 0 8 1000')
        graphics_size=int(re.search(r'#define MK_ASSET_BYTES (\d+)UL',(art/'assets.h').read_text())[1])
        def menu_ready():
            if 'mk_title_ready' in symbols:
                label('mk_title_ready');api.frames(3);api.command('SET_INPUT 0 8 120');label('mk_front_ready')
                api.command('CLEAR_INPUT 0');api.frames(3)
            else:label('mk_front_ready')
        def constant(header,name):
            return int(re.search(r'#define '+name+r' (\d+)(?:UL)?', (art/header).read_text())[1])
        audio=(art/'AUDIO.DAT').read_bytes();world=(art/'WORLD.DAT').read_bytes()
        resident=constant('audio_assets.h','MK_AUDIO_RESIDENT_BYTES')
        audio_base=constant('audio_assets.h','MK_AUDIO_BASE')
        music_slot=constant('audio_assets.h','MK_MUSIC_SLOT')
        music_size=constant('audio_assets.h','MK_FIGHT_MUSIC_BYTES')
        world_slot=constant('world_assets.h','MK_WORLD_SLOT')
        table=re.search(r'mk_world_offsets[^=]*=\{([^}]+)\}',(art/'world_assets.h').read_text())[1]
        offsets=[int(v.removesuffix('UL')) for v in table.split(',')]
        report['bank_comparisons']=[]
        def bank(name,address,expected):
            actual=api.memory('SPIRAM',address,len(expected))
            assert actual==expected,(name,'resident bank mismatch')
            report['bank_comparisons'].append(dict(name=name,address=address,bytes=len(expected),sha256=hashlib.sha256(actual).hexdigest()))
        metadata=json.loads((art/'audio.json').read_text())
        def match_banks(prefix):
            stage=value('mk_stage');track=stage%3
            bank(prefix+'_resident_audio',audio_base,audio[:resident])
            for n,region in enumerate(metadata.get('far_voice_regions',[])):
                bank(prefix+'_voice_tail_'+str(n),region['address'],audio[region['disk_offset']:region['disk_offset']+region['bytes']])
            bank(prefix+'_music',music_slot,audio[resident+track*music_size:resident+(track+1)*music_size])
            bank(prefix+'_world',world_slot,world[offsets[stage]:offsets[stage+1]])
        measure('cold_menu')
        bank('cold_front',0,(art/'FRONT.DAT').read_bytes())
        bank('cold_resident_audio',audio_base,audio[:resident])
        for n,region in enumerate(metadata.get('far_voice_regions',[])):
            bank('cold_voice_tail_'+str(n),region['address'],audio[region['disk_offset']:region['disk_offset']+region['bytes']])
        menu_ready()
        confirm();measure('cold_match');api.command('CLEAR_INPUT 0')
        assert api.memory('SPIRAM',0,graphics_size)==blob[61952:61952+graphics_size],'cold fighter bank mismatch'
        match_banks('cold')
        label('mk_fight_ready');api.command(f'WRITE_MEM SRAM {symbols["mk_match_done"]&4095} 1')
        measure('return_to_menu');menu_ready();confirm();measure('warm_match');api.command('CLEAR_INPUT 0')
        assert api.memory('SPIRAM',0,graphics_size)==blob[61952:61952+graphics_size],'retained fighter bank mismatch'
        match_banks('warm')
        if 'graphics_loaded' in symbols:
            assert report['loads'][1]['copy_bank_calls']==3,'cold match must load graphics, music and world regions'
            assert report['loads'][3]['copy_bank_calls']==1,'warm match must copy only the front-overwritten graphics prefix'
        report['stack_probe']=api.command('STACK_PROBE STATUS')
        report['stack_guard_bytes']=16
        report['stack_guard_ok']=api.memory('SRAM',guard,16)==bytes([165])*16
        report['stack_reserve_ok']=bool(report['stack_probe']['enabled']) and report['stack_probe']['instructions']>0 and report['stack_probe']['minimum_sp']>=guard+15
        assert report['stack_guard_ok'] and report['stack_reserve_ok'],'loading stack reserve violated'
        report['resident_graphics_bytes_verified']=graphics_size*2;report['passed']=True
    finally:
        args.report.write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        proc.terminate()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.kill();proc.wait()
        log.close()


if __name__=='__main__':main()
