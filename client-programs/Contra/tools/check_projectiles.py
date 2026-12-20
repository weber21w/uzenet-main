"""Compare the scene compositor and verify interleaved projectile fields in AVR."""
import argparse,ctypes as C,hashlib,json,os,re,shutil,socket,statistics,subprocess,time
from pathlib import Path
from emulator_api import Api
from gameplay_types import Game
R=Path(__file__).resolve().parents[1];O=R/'build/jungle'
EXE=Path(os.environ.get('CUZEBOX',str(R.parents[2]/'tools/CUzeboxEX/cuzebox')))
def run(rom,symbol_file,name,phases):
    sym={p[-1]:int(p[0],16) for line in symbol_file.read_text().splitlines() if len(p:=line.split())==3}
    d=O/('projectiles-'+name);d.mkdir(exist_ok=True);shutil.copy2(rom,d/'CONTRA.UZE')
    (d/'config.cfg').write_text('RenderPath=3\nSpiRamPagesMode=3\nFrameRateLimiter=0\nResidentBootloader=1\n')
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    log=(d/'log.txt').open('w')
    proc=subprocess.Popen([str(EXE),'--headless','--paused','--unthrottled','--api-port',str(port),'--data-dir',str(d/'user-data'),str(d/'CONTRA.UZE')],cwd=d,
        env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)
    try:
        for _ in range(200):
            try:a=Api(port);break
            except OSError:assert proc.poll() is None;time.sleep(.05)
        else:raise TimeoutError('API startup')
        def read(n,k=1):return int.from_bytes(a.memory('SRAM',sym[n],k),'little')
        def goto(n):
            a.command('STEP_INTO');a.command('RUN_TO '+str((sym[n] if isinstance(n,str) else n)//2));a.wait()
        def game():return Game.from_buffer_copy(a.memory('SRAM',sym['jungle_game'],C.sizeof(Game)))
        def put(g):a.command(f'WRITE_MEM SRAM {sym["jungle_game"]&4095} '+' '.join(map(str,bytes(g))))
        def shot_snapshot():return a.memory('SRAM',sym['projectile_points'],read('projectile_count')*3)
        def overlay_pixel():
            n=read('projectile_count');assert n
            p=shot_snapshot();x=int.from_bytes(p[:2],'little');y=p[2];view=read('front_camera_world',2)//4
            assert 0<=x-view<64
            assert a.memory('SPIRAM',(read('video_high')+y)*256+view%192+x-view,1)==b'\0'
        a.command('LOAD_ROM WAIT '+str(d/'CONTRA.UZE'));a.frames(900)
        a.command('SET_INPUT 0 8 65535');a.frames(2);a.command('SET_INPUT 0 0 65535');a.frames(125)
        goto('JunglePresented');g=game();g.paused=1;g.players=2;g.extra_event=10
        g.player.invincible=g.player2.invincible=0
        for e in g.enemies:C.memset(C.addressof(e),0,C.sizeof(e))
        for i,b in enumerate(g.bullets):
            C.memset(C.addressof(b),0,C.sizeof(b));b.active=1 if i<10 else 2;b.x=44+i*14;b.y=50+(i%7)*20
        put(g);a.frames(12)
        # Decode the existing shared return point, without instrumenting either
        # ROM: the first CALL here selects the layered compositor. The mobile
        # branch returns to the same address after its out-of-line call.
        flash=rom.read_bytes()[512:61952];start=sym['JungleComposeStart'];end=None
        for at in range(start,start+64,2):
            if flash[at:at+2]==b'\x0e\x94' and int.from_bytes(flash[at+2:at+4],'little')*2==sym['compose_layered']:
                end=at+4;break
        assert end
        cycles=[];restored=[];runs=[]
        for _ in range(30):
            goto('JungleComposeStart');first=a.command('READ_REGS')['cycle'];goto(end)
            cycles.append((a.command('READ_REGS')['cycle']-first)&0xffffffff)
            restored.append(read('jungle_last_restore_bytes',2));runs.append(read('jungle_last_restore_runs',2))
            goto('JunglePresented')
        print(name,'scene samples',statistics.median(cycles),statistics.median(restored),flush=True)
        result=dict(scene_cycles_median=statistics.median(cycles),scene_restore_bytes_median=statistics.median(restored),
            scene_restore_runs_median=statistics.median(runs),shots=14,uze_sha256=hashlib.sha256(rom.read_bytes()).hexdigest())
        # Count executed renderer/SPI instructions across complete frame pairs,
        # including both overlay passes. Exclude raster/IRQ and busy waiting.
        first_draw=read('jungle_presented',2);first_field=read('jungle_fields',2)
        a.command('PROFILE CLEAR');a.command('PROFILE ON');a.frames(120);a.command('PROFILE OFF')
        labels=sorted((int(p[0],16),p[-1]) for line in symbol_file.read_text().splitlines() if len(p:=line.split())==3 and p[1] in ('t','T'))
        work_cycles=0;by_name={}
        prefixes=('renderer_','compose_','mark','background_restore','JungleBlit','Projectiles','JungleProjectile','SpiRam','spiram','write_stage_row','service_projectiles','__udivmodhi4')
        for (start,label),(end,_) in zip(labels,labels[1:]):
            if not label.startswith(prefixes):continue
            count=0
            for pc in range(start//2,end//2,48):
                count+=sum(s['cycles'] for s in a.command(f'READ_PROFILE {pc} {min(48,end//2-pc)}')['samples'])
            by_name[label]=count;work_cycles+=count
        draws=(read('jungle_presented',2)-first_draw)&65535
        result['profile']=dict(fields=(read('jungle_fields',2)-first_field)&65535,draws=draws,
            renderer_spi_cycles=work_cycles,renderer_spi_cycles_per_draw=work_cycles/draws,cycles_by_label=by_name,
            excludes=['raster and interrupts','busy waits','inlined main-loop object preparation'])
        if phases:
            g=game()
            for b in g.bullets:b.active=0
            g.paused=0;g.bullets[0].active=1;g.bullets[0].x=100;g.bullets[0].y=70;g.bullets[0].vx=1024
            put(g);observed=[]
            for _ in range(16):
                goto('JungleProjectilesPresented');field=read('jungle_fields',2);last=read('last_present',2)
                assert (field-last)&65535==1
                p=shot_snapshot();assert len(p)==3
                assert int.from_bytes(p[:2],'little')==game().bullets[0].x//4
                assert a.memory('SRAM',sym['jungle_palette'],1)[0]==(7 if field&1 else 63)
                overlay_pixel();before=read('jungle_projectile_presented',2)
                goto('JunglePresented');scene_field=read('jungle_fields',2)
                assert scene_field==field+1,(field,scene_field)
                assert shot_snapshot()==p,'Scene draw advanced projectile positions'
                assert read('jungle_projectile_presented',2)==before
                assert a.memory('SRAM',sym['jungle_palette'],1)[0]==(7 if scene_field&1 else 63)
                overlay_pixel();observed.append([field,scene_field,int.from_bytes(p[:2],'little')])
            assert all(b[0]-a[0]==2 for a,b in zip(observed,observed[1:]))
            # Save a scene byte under the player; overlap three shots, then
            # remove them. Reversing saved-byte restoration must recover it.
            g=game();g.paused=1
            for b in g.bullets:b.active=0
            put(g);a.frames(8);goto('JunglePresented')
            y=39;x=11;address=(read('video_high')+y)*256+x
            clean=a.memory('SPIRAM',address,1)
            for b in g.bullets[:3]:b.active=1;b.x=x*4;b.y=y*2+16
            put(g);goto('JungleProjectilesPresented');assert read('projectile_count')==3
            address=(read('video_high')+y)*256+x;assert a.memory('SPIRAM',address,1)==b'\0'
            for b in g.bullets:b.active=0
            put(g);a.frames(10);goto('JunglePresented')
            address=(read('video_high')+y)*256+x;assert a.memory('SPIRAM',address,1)==clean,'Projectile trails under actor'
            result['phase_samples']=observed;result['overlap_restore']=True
            a.screenshot(d/'cleared.png')
            result['timing']={n:read(n,2 if n.startswith('jungle_') else 1) for n in ('jungle_late_draws','audio_underruns','pcm_underruns','video_misses')}
            assert all(result['timing'][n]==0 for n in ('audio_underruns','pcm_underruns','video_misses'))
        return result
    finally:
        try:a.command('QUIT');a.close()
        except Exception:pass
        proc.terminate();proc.wait();log.close()
def main():
    parser=argparse.ArgumentParser();parser.add_argument('--baseline',type=Path,default=O/'pre-assembly');args=parser.parse_args()
    # Index zero belongs exclusively to the overlay once pixels are composed.
    # Transparent sprite nibbles never reach the framebuffer through JungleBlit.
    assert all(v&15 and v>>4 for v in (O/'LEVEL.4BPP').read_bytes())
    first=int(re.search(r'OPAQUE_SPRITE_FIRST (\d+)',(O/'sprites.h').read_text())[1])
    data=(O/'JUNGLE.DAT').read_bytes()
    for sprite in json.loads((O/'assets.json').read_text())['sprites'][first:]:
        assert all(v&15 and v>>4 for v in data[sprite['address']:sprite['address']+sprite['bytes']])
    current=run(R/'build/jungle/direct/CONTRA.UZE',O/'CONTRA.sym','current',True)
    baseline=args.baseline
    previous=run(baseline/'CONTRA.UZE',baseline/'CONTRA.sym','baseline',False) if baseline.exists() else None
    report=dict(passed=True,uze_sha256=current['uze_sha256'],current=current,baseline=previous,palette_zero_reserved=True,hardware_tested=False)
    (O/'projectile-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
