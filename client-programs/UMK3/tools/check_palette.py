"""Check displayed HUD colors and neutral arena palette against the prior build."""
import json
from pathlib import Path
from native_picture import asset_dir
import numpy as np
from PIL import Image
from psx_assets import Disc
from psx_backgrounds import Arena,STAGES

OUT=asset_dir()


def colors(p):
    p=np.asarray(p,dtype=int)
    return np.stack(((p&7)*255//7,((p>>3)&7)*255//7,(p>>6)*85),axis=-1)


def exercise(api,symbols,reset):
    cases=[]
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,size=1):return scene.read(n,size)
    def write(n,v):scene.write(n,v)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def raster():
        p=np.frombuffer(api.memory('SPIRAM',read('walk_front')[0]*65536,10240),np.uint8).reshape(128,80)
        return np.stack((p>>4,p&15),axis=-1).reshape(128,160)
    write('mk_stage',[8])
    for _ in range(4):run('mk_presented')
    for health in (100,75,50,25,0):
        reset(1);run('mk_world_clock_ready');write('mk_damage',[100-health,0,100-health,0]);run('mk_presented')
        p=np.frombuffer(read('walk_palette',16),np.uint8);c=colors(p)
        assert c[0].tolist()==[255,0,0] and c[1].tolist()==[255,255,255]
        assert 173 in p and 82 in p and 9 not in p,'shared palette lost neutral grays or restored olive shadows'
        pixels=raster();filled=health*62//100
        expected=np.array([2]*filled+[0]*(62-filled),np.uint8)
        for y in range(3,9):
            assert np.array_equal(pixels[y,4:66],expected),'P1 health colors/fill'
            assert np.array_equal(pixels[y,94:156],expected[::-1]),'P2 mirrored health colors/fill'
            assert all(pixels[y,x]==1 for x in (3,66,93,156)),'white health border'
        if health==50:Image.fromarray(c[pixels].astype(np.uint8)).resize((640,512),Image.Resampling.NEAREST).save(OUT/'palette-hud-emulator.png')
        cases.append(dict(health=health,test='both mirrored health bars: pale-gold health, bright-red damage, white borders'))
    root=Path(__file__).resolve().parents[1]
    # Exact16-byte palette from the historical loading-before ROM. Keep the
    # comparison reproducible without distributing an obsolete runtime ROM.
    old=bytes((7,255,191,216,32,182,101,92,84,81,4,2,9,64,16,0))
    historical=root/'build/loading-before/UMK3.UZE'
    if historical.exists():assert historical.read_bytes()[61952:61968]==old
    disc=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')));exe=disc.get('MK3.EXE');samples=[]
    for i in range(len(STAGES)):
        a=np.asarray(Arena(disc,exe,i).image().convert('RGB'))[::4,::4].astype(int)
        mask=(a.max(-1)-a.min(-1)<=16)&(a.mean(-1)>=40)&(a.mean(-1)<=200)
        samples.append(a[mask])
    disc.file.close();samples=np.concatenate(samples)
    metrics=[]
    for palette in (old,p):
        rgb=colors(list(palette));nearest=((samples[:,None]-rgb[None,1:])**2).sum(-1).argmin(-1)+1;actual=rgb[nearest]
        balance=(actual[:,0]+actual[:,1])/2-actual[:,2]-(samples[:,0]+samples[:,1])/2+samples[:,2]
        metrics.append(dict(mean_absolute_color_bias=float(np.mean(np.abs(balance))),mean_chroma=float(np.mean(actual.max(-1)-actual.min(-1))),mean_squared_error=float(np.mean((samples-actual)**2))))
    assert metrics[1]['mean_absolute_color_bias']<metrics[0]['mean_absolute_color_bias'],'neutral arena shade tint increased'
    assert metrics[1]['mean_chroma']<metrics[0]['mean_chroma'] and metrics[1]['mean_squared_error']<metrics[0]['mean_squared_error'],'neutral arena reproduction did not improve'
    return dict(passed=True,cases=cases,neutral_samples=len(samples),previous_palette=metrics[0],current_palette=metrics[1])
