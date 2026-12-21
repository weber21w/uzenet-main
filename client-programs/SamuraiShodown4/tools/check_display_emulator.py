"""Boot the built ROM in CUzeBox and capture its actual video output."""
import json,shutil,socket,subprocess,time,sys
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
SPI_MODE='--spi' in sys.argv
OUT=ROOT/('build/spi-display' if SPI_MODE else 'build/display')
ROM_NAME='SFA2-spi' if SPI_MODE else 'SFA2-still'
EMU=OUT/'cuzebox.exe'
shutil.copy2(ROOT.parent/'Gauntlet/default/cuzebox.exe',EMU)
RUN=OUT/'standalone' if SPI_MODE else OUT
RUN.mkdir(parents=True,exist_ok=True)
if SPI_MODE:
    shutil.copy2(OUT/'SFA2.uze',RUN/'SFA2.uze')
    assert not list(RUN.glob('*.dat')) and not list(RUN.glob('*.DAT')),'Standalone test must contain no companion data files'
with socket.socket() as probe:
    probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
config=RUN/'config.cfg';old=config.read_bytes() if config.exists() else None
config.write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;sock=None;stream=None
report={'passed':False}
log=(OUT/'emulator.log').open('w')
try:
    rom=RUN/'SFA2.uze' if SPI_MODE else OUT/(ROM_NAME+'.uze')
    proc=subprocess.Popen([str(EMU),str(rom)],cwd=RUN,startupinfo=startup,stdout=log,stderr=log)
    end=time.monotonic()+25
    while time.monotonic()<end:
        try:sock=socket.create_connection(('127.0.0.1',port),timeout=2);break
        except OSError:
            if proc.poll() is not None:raise RuntimeError('Emulator exited; see emulator.log')
            time.sleep(.2)
    assert sock is not None,'No emulator API connection'
    sock.settimeout(15);stream=sock.makefile('rb');hello=json.loads(stream.readline())
    def command(s):
        sock.sendall((s+'\n').encode());r=json.loads(stream.readline())
        assert r.get('ok'),(s,r)
        return r
    command('RUN_FRAMES 120')
    end=time.monotonic()+25
    while not command('GET_STATE')['paused']:
        assert time.monotonic()<end,'Emulator did not reach 120 frames'
        time.sleep(.05)
    if SPI_MODE:
        sym={p[-1]:int(p[0],16)&4095 for line in (OUT/(ROM_NAME+'.sym')).read_text().splitlines() if len(p:=line.split()) in (3,4)}
        def memory(region,address,size):
            data=bytearray()
            while len(data)<size:
                data.extend(command(f'READ_MEM {region} {address+len(data)} {min(256,size-len(data))}')['values'])
            return bytes(data)
        error=memory('SRAM',sym['sfa_error'],1)[0]
        ready=memory('SRAM',sym['sfa_ready'],1)[0]
        assert error==0 and ready==1,('SD/SPI startup',error,ready)
        pack=(OUT/'SFA2.DAT').read_bytes();meta=json.loads((OUT/'assets.json').read_text())
        assert memory('SPIRAM',0,len(pack))==pack,'SD -> SPI asset mismatch'
        start=meta['background_bytes']
        assert memory('SRAM',sym['sfa_palette'],48)==pack[start:start+48]
        assert memory('SRAM',sym['sfa_cache'],meta['cache_bytes'])==pack[start+48:]
        report.update(sd_to_spi_bytes_verified=len(pack),spi_to_sram_cache_bytes_verified=meta['cache_bytes'],startup_error=error,standalone_uze=True,external_dat_files=0)
    info=command('SCREENSHOT_CAPTURE');image=bytearray()
    while len(image)<info['size']:
        image.extend(command(f'SCREENSHOT_READ {len(image)} 4096')['values'])
    (OUT/'emulator-capture.bmp').write_bytes(image);command('SCREENSHOT_CLEAR')
    raw=Image.open(OUT/'emulator-capture.bmp').convert('RGB')
    raw.save(OUT/'emulator-capture.png')
    decoded=Image.new('RGB',(160,192));expected=(OUT/('expected.dac' if SPI_MODE else 'picture.bin')).read_bytes();bad=0
    for y in range(192):
        for x in range(160):
            # CUzeBox raw capture maps its 1440-cycle aperture to 624 columns.
            pixel=raw.getpixel((8+int(((x+.5)*9-2)*624/1440),37+y))
            c=expected[y*160+x];want=((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85)
            bad+=pixel!=want;decoded.putpixel((x,y),pixel)
    decoded.save(OUT/'emulator-native.png')
    decoded.resize((640,480),Image.Resampling.NEAREST).save(OUT/'emulator-display.png')
    assert bad==0,('Emulator pixel mismatches',bad)
    report.update(passed=True,frames_run=120,pixels_verified=30720,pixel_mismatches=bad,screenshot=info,state=command('GET_STATE'))
finally:
    if stream:stream.close()
    if sock:sock.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    log.close()
    if old is None:config.unlink(missing_ok=True)
    else:config.write_bytes(old)
    (OUT/'emulator-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
