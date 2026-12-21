"""Exercise the resident BL5 asset loaders using the existing CUzeBox binary."""
from pathlib import Path
import json,shutil,socket,subprocess,time
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def main():
    folder=ROOT/'build/uze-bundle/emulator';folder.mkdir(parents=True,exist_ok=True)
    assert not list(folder.glob('*.DAT')), 'Single-file test requires no loose assets'
    for name in ('GAUNT128.UZE','Gauntlet.sym','Gauntlet.bin'):shutil.copy2(OUT/name,folder/name)
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    log=(folder/'emulator.log').open('w')
    proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log)
    api=None
    try:
        for _ in range(200):
            try:api=Api(port,skip_frontend=False);break
            except OSError:time.sleep(.1)
        assert api
        def run(name):
            api.command(f'RUN_TO {sym[name]//2}')
            try:api.wait()
            except TimeoutError:
                print('Loader timeout',name,api.command('READ_REGS'), 'error',get('s240_error'),
                      'buffer',api.memory('SRAM',sym['s240_lut'],32).hex(),flush=True)
                raise
        def get(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
        def put(name,value,n=1):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,value.to_bytes(n,'little'))))
        def finish():
            regs=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
            api.command(f'RUN_TO {ret}');api.wait()
            return api.command('READ_REGS')['regs'][24]
        def palette():
            colors=api.memory('SPIRAM',16,16);sequence=(OUT/'GUI.DAT').read_bytes()[:256]
            expected=bytes(colors[page*4+index] for page in range(4) for index in sequence)
            assert api.memory('SRAM',sym['s240_lut'],1024)==expected
        api.command('LOAD_ROM WAIT '+(folder/'GAUNT128.UZE').as_posix())
        signature=api.memory('FLASH',0xF002,6)
        assert signature[:4]==bytes.fromhex('b00710ad'),signature.hex()
        print('BL5 signature',signature.hex(),flush=True)
        run('gauntlet_frontend_ready')
        assert get('s240_error')==0
        print('Title loaded',flush=True)
        report=dict(passed=True,signature=signature.hex(),title_loaded=True,single_file=True)
        api.command('LOAD_ROM WAIT '+(folder/'GAUNT128.UZE').as_posix())
        run('gauntlet_boot_ready');put('gauntlet_frontend_skip',1);run('gauntlet_frame_ready')
        assert not get('s240_error') and get('gauntlet_ready') and get('player_enabled')
        report['gameplay_loaded']=True
        palette();report['gameplay_palette_verified']=True
        print('Gameplay loaded',flush=True)
        world_tiles=api.memory('SPIRAM',127258,1766)
        api.command('SET_INPUT 0 8 1000');api.command('STEP_INTO');run('PauseLoad')
        guard_start=sym['__bss_end']&65535;guard_end=api.command('READ_REGS')['sp']-64
        assert guard_end>guard_start
        api.command(f'WRITE_MEM SRAM {guard_start&4095} '+' '.join(['165']*(guard_end-guard_start)))
        assert finish()==0,'PauseLoad failed'
        actual=api.memory('SRAM',sym['s240_lut'],3328)
        expected=(OUT/'PAUSE.DAT').read_bytes()[512:]
        assert len(expected)==3328
        holes={1281+y*256+x for y in range(8) for x in (93,94,255)}
        assert all(a==b for i,(a,b) in enumerate(zip(actual,expected)) if i not in holes),[(i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b and i not in holes][:12]
        guard=api.memory('SRAM',guard_start,guard_end-guard_start)
        report['pause_load_stack_guard']=next((i for i,v in enumerate(guard) if v!=165),len(guard))
        assert report['pause_load_stack_guard']>=32,report
        report['pause_asset_bytes_verified']=3328-len([i for i in holes if i<3328])
        run('gauntlet_frame_ready');assert get('monster_paused')
        api.command('SET_INPUT 0 0 1000')
        for _ in range(2):api.command('STEP_INTO');run('gauntlet_frame_ready')
        api.command('SET_INPUT 0 8 1000');api.command('STEP_INTO');run('gauntlet_frame_ready')
        for _ in range(3):
            if not get('monster_paused'):break
            api.command('STEP_INTO');run('gauntlet_frame_ready')
        assert not get('monster_paused') and not get('s240_error')
        palette();assert api.memory('SPIRAM',127258,1766)==world_tiles
        report['pause_world_restore']=True
        print('Pause load/restore passed',flush=True)
        api.command('SET_INPUT 0 0 1000')
        routes=(OUT/'ROUTES.DAT').read_bytes();count=int.from_bytes(routes[8:10],'little')
        level=get('gauntlet_level')
        target=next(routes[46+i*4+1] for i in range(count) if routes[46+i*4]==level)
        put('exit_next',target);put('player_transition',1);put('player_exit',1)
        flags=api.memory('SPIRAM',97088+0xc4,1)[0]&~0x90
        api.command(f'WRITE_MEM SPIRAM {97088+0xc4} {flags}')
        api.command('STEP_INTO');run('RouteLoad');assert finish()==0
        report['route_seek_and_crc']=True
        print('Route loader passed',flush=True)
        api.command('LOAD_ROM WAIT '+(folder/'GAUNT128.UZE').as_posix())
        run('gauntlet_boot_ready');put('gauntlet_frontend_skip',1);put('gauntlet_demo',1);put('gauntlet_level',100)
        run('gauntlet_frame_ready');assert not get('s240_error') and get('gauntlet_demo')
        palette();report['demo_file_and_palette_verified']=True
        # Late levels come from the shared compressed dictionary. File offsets
        # still exceed 64 KiB; no loose DAT files exist in the virtual SD root.
        api.command('LOAD_ROM WAIT '+(folder/'GAUNT128.UZE').as_posix())
        run('gauntlet_boot_ready');put('gauntlet_frontend_skip',1);put('gauntlet_level',98)
        run('gauntlet_frame_ready');assert not get('s240_error') and get('gauntlet_level')==98
        palette();report['late_level_loaded']=99
        # Explicitly test absence rather than allowing the harness to seed BL5.
        api.command('EMU_SET resident_bootloader 0')
        # Disabling the resident image enables the emulator's saved-code-ROM
        # fallback. Clear only this isolated fixture's fallback image.
        (folder/'coderom.bin').write_bytes(bytes(65536))
        api.command('LOAD_ROM WAIT '+(folder/'GAUNT128.UZE').as_posix())
        assert api.memory('FLASH',0xF002,4)!=bytes.fromhex('b00710ad')
        run('gauntlet_error_ready')
        assert get('s240_error')==1 and get('s240_enabled')==2
        font=(folder/'Gauntlet.bin').read_bytes()[sym['error_font']:sym['error_font']+26*5]
        text='ERR BOOTLOADER REQUIRED';expected_error=bytearray(256);left=(32-len(text))//2
        for x,c in enumerate(text):
            if 'A'<=c<='Z':
                for y in range(7):
                    expected_error[y*32+left+x]=sum(((font[(ord(c)-65)*5+column]>>y)&1)<<(7-column) for column in range(5))
        assert api.memory('SRAM',sym['s240_pair_lut'],256)==expected_error
        report['missing_bl5_message']=text
        (ROOT/'build/uze-bundle/emulator-test.json').write_text(json.dumps(report,indent=2)+'\n')
        print(report,flush=True)
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()

if __name__=='__main__':main()
