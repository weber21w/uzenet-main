"""Freeze real body poses on AVR and compare pre/post-packing display pixels."""
import argparse,hashlib,json,os,subprocess,sys
from pathlib import Path
from PIL import Image
import check_samsho4 as checks
from build_samsho4 import ROSTER

def exercise(api,symbols):
    def read(name,n=1):return api.memory('SRAM',symbols[name],n)
    def write(name,data,offset=0):api.command(f'WRITE_MEM SRAM {(symbols[name]&4095)+offset} '+' '.join(map(str,data)))
    def tap(port,button):
        api.command(f'SET_INPUT {port} 0 4');api.frames(5)
        api.command(f'SET_INPUT {port} {button} 4');api.frames(8)
    def scene(menu):
        for _ in range(1000):
            api.frames(10)
            if read('game_menu')==bytes([menu]) and read('walk_ready')==b'\1' and read('walk_error')==b'\0':return
        raise AssertionError(('Scene timeout',menu))
    def pixels():
        rows=read('walk_scanrows',387);commands=[]
        for y in range(118):
            entry=rows[y*3:y*3+3];address=(entry[0]<<16)+int.from_bytes(entry[1:],'big');commands.append(f'READ_MEM SPIRAM {address} 80')
        result=bytearray()
        for start in range(0,len(commands),8):
            for item in api.commands(commands[start:start+8]):result.extend(item['values'])
        return bytes(result),read('walk_palette',16)
    system=json.loads((checks.OUT/'system-action-reference.json').read_text());recovery=json.loads((checks.OUT/'recovery-reference.json').read_text())
    scene(2);tap(0,128);tap(0,8);scene(1);cases=[];images=[]
    selected=set(map(int,os.environ.get('SAMSHO4_RENDER_FIGHTERS',','.join(map(str,range(13)))).split(',')))
    for identity,(name,_) in enumerate(ROSTER):
        if identity not in selected:continue
        write('game_player',[identity]);write('game_opponent',[identity]);tap(0,256);tap(1,256);scene(0)
        api.command('SET_INPUT 0 0 6000');api.command('SET_INPUT 1 0 6000');write('game_prefight',[0,0]);api.frames(8)
        poses=set()
        for proof in [*system[name].values(),*(p for side in recovery[name] for p in side)]:
            sequence=proof['poses'];poses.update((sequence[0],sequence[len(sequence)//2],sequence[-1]))
        samples=[(label+'_'+str(n),proof['poses'][n]) for label,proof in system[name].items() for n in sorted({0,len(proof['poses'])//2,len(proof['poses'])-1})] if os.environ.get('SAMSHO4_RENDER_SYSTEM_ONLY')=='1' else [(str(pose),pose) for pose in sorted(poses)]
        for sample,pose in samples:
            for face in (0,1):
                api.command(f'RUN_TO {symbols["scene_poses_done"]//2}');api.wait()
                for port in (0,1):
                    x=120+port*40;write('game',list(x.to_bytes(2,'little'))+[2,0,face^port,252,0,0,0,0],port*10)
                    write('ss4',list(pose.to_bytes(2,'little')),port*53+1);write('ss4',[255,0],port*53+48)
                write('game',[44,1,0,0,0,0,0,0],20);write('game_seconds',[60]);write('round_subsecond',[60])
                api.frames(8);image,palette=pixels()
                cases.append(dict(fighter=name,sample=sample,pose=pose,face=face,pixels_sha256=hashlib.sha256(image+palette).hexdigest()))
                if os.environ.get('SAMSHO4_RENDER_IMAGES')=='1' or len(images)<4 and identity in (0,8) and face==0:
                    picture=Image.new('P',(160,118));picture.putdata([n for byte in image for n in (byte>>4,byte&15)])
                    colors=[v for p in palette for v in ((p&7)*255//7,((p>>3)&7)*255//7,(p>>6)*85)]
                    picture.putpalette(colors+[0]*(768-len(colors)));picture.convert('RGB').save(checks.OUT/f'{name}-render-{pose}-{face}.png');images.append(pose)
        assert read('walk_error')==b'\0' and read('walk_missed')==b'\0'
        print('Captured AVR body pixels',name,len(samples)*2,flush=True);tap(0,4);scene(1)
    return dict(passed=True,cases=cases,screen_pixels_per_case=160*118,mirror_costumes=True)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--reference',type=Path);p.add_argument('--candidate',type=Path);p.add_argument('--capture',action='store_true');args=p.parse_args()
    if args.capture:checks.exercise=exercise;checks.main('render-fixture-checks.json');return
    if not args.reference or not args.candidate:p.error('--reference and --candidate required')
    for out in (args.reference,args.candidate):
        subprocess.run([sys.executable,__file__,'--capture'],check=True,env={**os.environ,'SAMSHO4_TEST_OUT':str(out.resolve()),'SAMSHO4_ROM':str((out/'SAMSHO4.uze').resolve())})
    old,new=[json.loads((out/'render-fixture-checks.json').read_text()) for out in (args.reference,args.candidate)]
    comparable=lambda r:[{k:v for k,v in c.items() if k!='pose'} for c in r['cases']]
    assert old['passed'] and new['passed'] and comparable(old)==comparable(new),'Rendered body pixels changed'
    result=dict(passed=True,rom_sha256=new['rom_sha256'],reference_rom_sha256=old['rom_sha256'],cases=len(new['cases']),compared_pixels=len(new['cases'])*160*118,costumes=2,byte_exact=True,scope='Universal actions' if os.environ.get('SAMSHO4_RENDER_SYSTEM_ONLY')=='1' else 'Body pose sample')
    (args.candidate/'render-pixel-checks.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
