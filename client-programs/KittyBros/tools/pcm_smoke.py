"""Verify the actual AVR PCM mixer: samples, pointer bounds and silent endings."""
import hashlib
import json
import os
from pathlib import Path
import socket
import subprocess
import sys

sys.dont_write_bytecode=True
root=Path(__file__).resolve().parents[1]
exe=Path(sys.argv[1]).resolve()
sys.path.insert(0,str(exe.parent/'tools'))
from cuzebox_api import CUzeBoxApi
out=root/'build/cat-audio/emulator'
out.mkdir(parents=True,exist_ok=True)
(out/'config.cfg').write_text('ApiServer=0\nFrameRateLimiter=0\n')
with socket.socket() as s:
    s.bind(('127.0.0.1',0)); port=s.getsockname()[1]
process=subprocess.Popen([str(exe),'--headless','--paused','--api-port',str(port)],cwd=out,
    env=dict(os.environ,SDL_VIDEODRIVER='invalid-headless-test',SDL_AUDIODRIVER='invalid-headless-test'),
    stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,creationflags=subprocess.CREATE_NO_WINDOW)
client=CUzeBoxApi(port=port)
results={}
try:
    client.wait_ready(15)
    def cmd(text):
        r=client.command(text); assert r.get('ok'),(text,r); return r
    def run(frames):
        cmd(f'RUN_FRAMES {frames}'); client.wait_run_complete(timeout=30)
    def addr(name): return cmd('READ_SYMBOL '+name)['addr']
    def read(address,count): return bytes(cmd(f'READ_MEM SRAM {address} {count}')['values'])
    cmd(f'LOAD_ROM WAIT {root/"default/KittyBros.uze"}')
    cmd(f'LOAD_SYMBOLS {root/"default/KittyBros.elf"}')
    run(360)
    pcm=addr('mixer')+24
    for name,event in [('chirp',5),('meow',8),('yowl',7)]:
        cmd('AUDIO_SCOPE CLEAR')
        cmd(f'WRITE_MEM SRAM {addr("soundEvent")} {event}')
        run(2)
        state=read(pcm,10)
        assert state[0]==200 and int.from_bytes(state[1:3],'little')==130,state
        pos=int.from_bytes(state[4:6],'little')
        end=int.from_bytes(state[8:10],'little')
        assert pos<end and int.from_bytes(state[6:8],'little')==1,state
        source=cmd('AUDIO_SCOPE SOURCE 512')
        assert source['count']>=256 and source['max']-source['min']>20,source
        assert not source['rail_low'] and not source['rail_high'],source
        run(40)
        final=read(pcm,10)
        assert final[0]==0 and int.from_bytes(final[4:6],'little')==end-1,final
        quiet=cmd('AUDIO_SCOPE SOURCE 512')
        assert quiet['max']-quiet['min']<=1,quiet
        results[name]=dict(playing=list(state),finished=list(final),
            min=source['min'],max=source['max'],silence_min=quiet['min'],silence_max=quiet['max'])
    cmd(f'SCREENSHOT {out/"title-pcm.bmp"}')
    results['rom_sha256']=hashlib.sha256((root/'default/KittyBros.uze').read_bytes()).hexdigest()
    (out/'results.json').write_text(json.dumps(results,indent=2)+'\n')
    print('PASS: actual AVR chirp/meow/yowl output, no clipping, PCM pointer bounds and silent endings')
    cmd('QUIT'); process.wait(timeout=10)
finally:
    client.close()
    if process.poll() is None:
        process.terminate(); process.wait(timeout=10)
