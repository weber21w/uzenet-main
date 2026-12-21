"""Step the saved original-game reference and capture RAM at a fixed PAL line.

Requires the private FS-UAE/Kickstart setup in build/amiga-rom-audit. Uses an
isolated X display; the disk and saved baseline are never modified. Original
RAM addresses are specific to that baseline, not assumed universal symbols.
"""
from pathlib import Path
import argparse,json,os,re,subprocess,time
import pexpect
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True)
p.add_argument('--frames',type=int,default=64);p.add_argument('--keys',default='')
p.add_argument('--separate',action='store_true')
p.add_argument('--setup-keys',default='')
p.add_argument('--setup-frames',type=int,default=0)
p.add_argument('--setup-until-x',type=int)
p.add_argument('--release-frames',type=int,default=2)
p.add_argument('--no-screenshots',action='store_true')
p.add_argument('--display',default=':94');p.add_argument('--warmup',type=int,default=4)
a=p.parse_args();out=a.output.resolve();out.mkdir(parents=True,exist_ok=True)
env=dict(os.environ,DISPLAY=a.display,SDL_AUDIODRIVER='dummy')
emulator=R/'build/amiga-rom-audit/emulator/local/usr/bin/fs-uae'
config=R/'build/amiga-rom-audit/kick30.fs-uae'
log=(out/'console.log').open('w')
child=pexpect.spawn(str(emulator),[str(config)],cwd=str(R),env=env,encoding='utf-8',timeout=30)
child.logfile=log
window=None;held=a.keys.split() if a.keys else []
def x(*args):return subprocess.check_output(['xdotool',*map(str,args)],env=env,text=True).strip()
def command(text):
    assert len(text)<100, 'UAE console line limit'
    child.sendline(text);child.expect(r'(?m)^>');return child.before
rows=[]
capture_at=set()
try:
    child.expect('on_restore_state_finished path =')
    time.sleep(2)
    window=x('search','--name','FS-UAE').splitlines()[-1]
    x('windowfocus','--sync',window);time.sleep(.2)
    for attempt in range(3):
        x('key','alt+d')
        try:child.expect(r'(?m)^>',timeout=5);break
        except pexpect.TIMEOUT:
            if attempt==2:raise
    for _ in range(a.warmup):command('fs 313')
    if a.setup_keys:
        setup=a.setup_keys.split()
        for key in setup:x('keydown',key)
        reached=False
        for _ in range(a.setup_frames):
            command('fs 313')
            if a.setup_until_x is not None:
                probe=out/'setup-x.bin'
                command(f'S {probe.relative_to(R)} 26180 2')
                if int.from_bytes(probe.read_bytes(),'big')==a.setup_until_x:
                    reached=True;break
        if a.setup_until_x is not None:assert reached, 'Requested setup X was not reached'
        for key in setup:x('keyup',key)
        for _ in range(14):command('fs 313')
    if a.separate:
        x('keydown','Left')
        for _ in range(72):command('fs 313')
        x('keyup','Left')
        for _ in range(14):command('fs 313')
    vpos=int(re.search(r'VPOS: ([0-9a-fA-F]+)',command('c'))[1],16)
    command(f'fs {313-vpos+100}')
    def sample(index):
        name=out/f'ram-{index:03d}.bin'
        command(f'S {name.relative_to(R)} 26000 4000')
        assert name.stat().st_size == 0x4000, name.stat().st_size
        text=command('c')
        tod=int(re.search(r'TOD ([0-9a-fA-F]+)',text)[1],16)
        ram=name.read_bytes()
        actors=[dict(pose=ram[b+12],previous_pose=ram[b+13],script_index=ram[b+14],state=ram[b+15],x=int.from_bytes(ram[b+8:b+10],'big'),y=int.from_bytes(ram[b+10:b+12],'big'),health=int.from_bytes(ram[b+36:b+40],'big')) for b in [0x178,0xcc8]]
        if rows and actors[0]['pose']!=rows[-1]['actors'][0]['pose']:capture_at.add(index+3)
        if index in capture_at and not a.no_screenshots:subprocess.run(['import','-window',window,str(out/f'frame-{index:03d}.png')],env=env,check=True)
        rows.append(dict(index=index,cia_a_tod=tod,ram=name.name,actors=actors,vpos=int(re.search(r'VPOS: ([0-9a-fA-F]+)',text)[1],16)))
    sample(0)
    for key in held:x('keydown',key)
    for frame in range(1,a.frames+1):
        command(f"fs {313-rows[-1]['vpos']+100}");sample(frame)
    for key in held:x('keyup',key)
    held=[]
    # Record enough release fields for slow actions when requested.
    for frame in range(a.frames+1,a.frames+a.release_frames+1):
        command(f"fs {313-rows[-1]['vpos']+100}");sample(frame)
    assert all(99<=r['vpos']<=101 for r in rows), 'Scanline alignment'
    for delta in [v['cia_a_tod']-u['cia_a_tod'] for u,v in zip(rows,rows[1:])]:
        assert delta==1,('Not one PAL field',delta)
    subprocess.run(['import','-window',window,str(out/'final.png')],env=env,check=True)
    (out/'trace.json').write_text(json.dumps(dict(keys=a.keys,held_fields=a.frames,release_fields=a.release_frames,separated=a.separate,setup_keys=a.setup_keys,setup_frames=a.setup_frames,setup_until_x=a.setup_until_x,frames=rows,one_field_steps=True,ram_base=0x26000),indent=2)+'\n')
    print(json.dumps(dict(output=str(out),fields=len(rows)-1,keys=a.keys)))
finally:
    for key in held:
        try:x('keyup',key)
        except Exception:pass
    if child.isalive():
        child.sendline('q')
        try:child.expect(pexpect.EOF,timeout=5)
        except pexpect.TIMEOUT:child.terminate(force=True)
    child.close();log.close()
