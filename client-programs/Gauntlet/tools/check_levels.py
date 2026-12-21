"""Load all SD levels on the AVR and compare their maps, actors and scanout."""
import json
import socket
import subprocess
import time
import sys
from pathlib import Path
from PIL import Image
from check_emulator import Api,ROOT,OUT,CAPTURES

def crc16(data):
    crc=65535
    for value in data:
        crc^=value
        for _ in range(8):crc=(crc>>1)^ (0xa001 if crc&1 else 0)
    return crc

def main():
    with socket.socket() as probe:
        probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
    config=OUT/'config.cfg';old=config.read_bytes() if config.exists() else None
    config.write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    start=int(sys.argv[sys.argv.index('--resume')+1]) if '--resume' in sys.argv else 0
    report={'passed':False,'levels':[]}
    if start:
        previous=json.loads((OUT/'levels-checks.json').read_text())
        assert previous['levels']==list(range(start)),('Invalid resume checkpoint',start)
        report['levels']=previous['levels']
        report['resumed_at_pack']=start
    proc=None;api=None;log=(OUT/'levels-emulator.log').open('w')
    try:
        proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(OUT/'GAUNT128.UZE')],cwd=OUT,startupinfo=startup,stdout=log,stderr=log)
        end=time.monotonic()+30
        while time.monotonic()<end:
            try:api=Api(port);break
            except OSError:
                if proc.poll() is not None:raise RuntimeError(('emulator exit',proc.returncode))
                time.sleep(.2)
        if api is None:raise RuntimeError('API unavailable')
        assert Path(api.command('GET_ROM_INFO')['path']).resolve()==(OUT/'GAUNT128.UZE').resolve()
        symbols={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
        def read(name,n=1):return int.from_bytes(api.memory('SRAM',symbols[name]&4095,n),'little')
        def write(name,value,n=1):api.command(f'WRITE_MEM SRAM {symbols[name]&4095} '+' '.join(map(str,value.to_bytes(n,'little'))))
        def run(label):api.command(f'RUN_TO {symbols[label]//2}');api.wait()
        def settle():
            # CUzeBox presents asynchronously: a breakpoint may leave the last
            # pre-scroll image in its capture buffer. Render complete settled
            # frames and allow the UI presentation before reading that buffer.
            api.command('SET_INPUT 0 0 12');api.frames(8)
            time.sleep(.05)
        manifest=json.loads((OUT/'levels.json').read_text())
        api.command('LOAD_ROM WAIT '+(OUT/'GAUNT128.UZE').as_posix())
        if start:
            run('gauntlet_level_loaded');write('player_enabled',0);write('monster_paused',2);run('gauntlet_frame_ready')
        for entry in manifest['levels'][start:]:
            level=entry['id'];pack=(OUT/entry['file']).read_bytes()
            if level:write('gauntlet_level_request',level)
            run('gauntlet_level_loaded')
            assert read('gauntlet_level')==level and not read('s240_error')
            assert read('gauntlet_asset_crc',2)==crc16(pack+(OUT/'HEROES.DAT').read_bytes()[8:10]),('SD checksum',level)
            write('player_enabled',0);write('monster_paused',2);run('gauntlet_frame_ready')
            # Validate both banks, all map/attribute cells, actor records, and
            # source metadata. SD CRC covers every byte fed to the SPI loader.
            for address,size in [(4128,7680),(11808,10),(15808,384),(107424,380),(96064,3072),(16384,260),(65500,260),(80436,268)]:
                if size:assert api.memory('SPIRAM',address,size)==pack[address:address+size],('SPI data',level,address)
            x0=max(0,min(272,pack[11813]*8-112));y0=max(0,min(288,pack[11814]*8-88))
            write('s240_x',x0,2);write('s240_y',y0,2);settle()
            assert read('monster_tick',2)==0 and not read('s240_busy')
            assert not read('s240_missed') and not read('s240_error')
            assert (read('s240_x',2),read('s240_y',2))==(x0,y0)
            assert (read('cached_x'),read('cached_y'))==(x0//8,y0//8)
            path=CAPTURES/f'loaded-{level:03d}.bmp';api.screenshot(path)
            raw=Image.open(path).convert('RGB');im=Image.new('RGB',(240,192));bad=0
            for y in range(192):
                for x in range(240):
                    xx,yy=x+x0,y+y0;cell=yy//8*64+xx//8
                    t=pack[4128+cell];p=pack[7968+cell]
                    v=pack[32+t*16+(yy&7)*2+(xx&7)//4]
                    c=pack[16+p*4+((v>>(6-2*(xx&3)))&3)]
                    expected=((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85)
                    actual=raw.getpixel((8+int(((x+.5)*6-2)*624/1440),37+y))
                    bad+=actual!=expected;im.putpixel((x,y),actual)
            assert not bad,('render mismatch',level,bad)
            im.save(CAPTURES/f'loaded-{level:03d}.png')
            report['levels'].append(level);print('Verified level',level+1,flush=True)
        # Actual controls: wrap from bonus -> level one, advance ten, reload.
        for mask,want in [(4|128,0),(4|16,10),(4|8,10),(4|64,9)]:
            api.command(f'SET_INPUT 0 {mask} 120');run('gauntlet_level_loaded')
            assert read('gauntlet_level')==want,('browser',mask,read('gauntlet_level'))
            write('monster_paused',2);run('gauntlet_frame_ready');settle()
        assert not read('s240_missed') and not read('s240_error')
        report.update(passed=True,pixels_verified=len(report['levels'])*240*192,sd_bytes_verified=manifest['sd_bytes'],
                      spi_capacity=131072,missed_frames=read('s240_missed'),browser_controls=True)
    except Exception as exc:
        report['error']=repr(exc)
        if api:
            report['runtime']={k:read(k) for k in ('gauntlet_level','gauntlet_level_request','gauntlet_ready','s240_error','s240_missed','player_enabled')}
            print(report['runtime'],flush=True)
        raise
    finally:
        (OUT/'levels-checks.json').write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        if proc is not None:
            if proc.poll() is None:proc.terminate()
            proc.wait()
        log.close()
        if old is None:config.unlink(missing_ok=True)
        else:config.write_bytes(old)
    print(json.dumps({k:v for k,v in report.items() if k!='levels'},indent=2))
if __name__=='__main__':main()
