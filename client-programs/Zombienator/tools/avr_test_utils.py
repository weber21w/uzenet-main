import os,socket,subprocess,sys,time,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1]
U=Path(os.environ.get('UZEBOX_ROOT',str(R.parents[2]/'uzebox-master')))
from emulator_api import Api
EMULATOR=Path(os.environ.get('ZOMBIE_EMULATOR',str(R/'build/network-stack/emulator/cuzebox')))
def symbols(elf):
    lines=subprocess.check_output(['avr-nm',str(elf)],text=True).splitlines()
    return {p[-1]:int(p[0],16) for line in lines if len(p:=line.split())==3}
def launch(directory,rom):
    directory.mkdir(parents=True,exist_ok=True)
    # The virtual SD mounts the ROM's folder; do not mount the build tree.
    isolated=directory/rom.name
    if rom.resolve()!=isolated.resolve():shutil.copy2(rom,isolated)
    rom=isolated
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (directory/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nRenderPath=3\nSpiRamPagesMode=3\n')
    log=(directory/'emulator.log').open('w')
    p=subprocess.Popen([str(EMULATOR)],cwd=directory,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'},stdout=log,stderr=log)
    for _ in range(100):
        try:a=Api(port,False);break
        except OSError:
            if p.poll() is not None:raise RuntimeError((directory/'emulator.log').read_text())
            time.sleep(.1)
    else:p.terminate();raise RuntimeError('Emulator startup timeout')
    a.command('LOAD_ROM WAIT '+str(rom));return a,p,log
def close(a,p,log):
    a.close();p.terminate()
    try:p.wait(timeout=5)
    except subprocess.TimeoutExpired:p.kill();p.wait()
    log.close()
