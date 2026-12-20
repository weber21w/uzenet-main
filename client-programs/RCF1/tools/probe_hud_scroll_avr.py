"""Sweep real camera preparation and compare the stationary HUD's pixels."""
from pathlib import Path
import hashlib,json
from PIL import Image

def check_hud_scroll(api,symbols,directory,pump,require_stable=True):
    directory=Path(directory);directory.mkdir(parents=True,exist_ok=True)
    camera=symbols['prepare_track_camera']//2
    api.command('RUN_TO '+str(camera));api.wait()
    baseline=None;cases=[]
    for coarse in range(2):
        for fy in range(8):
            for fx in range(8):
                x=128+coarse*8+fx;y=128+coarse*8+fy
                for reg,value in [(24,x&255),(25,x>>8),(22,y&255),(23,y>>8)]:
                    api.command(f'WRITE_REG R{reg} {value}')
                api.command('STEP_INTO');api.wait()
                api.command('RUN_TO '+str(camera));api.wait()
                pump()
                state=api.memory('SRAM',symbols['rcproam_vm']+8,6)
                assert state==bytes([x&255,x>>8,y&255,y>>8,fx,fy]),list(state)
                assert api.memory('SRAM',symbols['rcproam_vm_hud_active'],1)==b'\x02'
                path=directory/f'{coarse}-{fx}-{fy}.bmp'
                api.command('SCREENSHOT '+str(path))
                with Image.open(path) as frame:
                    frame=frame.convert('RGB')
                    # Native capture's first HUD pixel row is render line+1.
                    # Compare its left checker tile and surrounding blanking;
                    # speed/position digits elsewhere may legitimately change.
                    band=frame.crop((64,37,100,45))
                    pixels=band.tobytes()
                    if baseline is None:baseline=pixels
                    changed=sum(pixels[i:i+3]!=baseline[i:i+3] for i in range(0,len(pixels),3))
                    cases.append(dict(x=x,y=y,fx=fx,fy=fy,changed=changed,
                        sha256=hashlib.sha256(pixels).hexdigest(),size=frame.size))
    report=dict(passed=not any(c['changed'] for c in cases),cases=cases)
    (directory/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    print('HUD_SCROLL',json.dumps(dict(passed=report['passed'],cases=len(cases),
        changed_cases=sum(c['changed']!=0 for c in cases),max_changed=max(c['changed'] for c in cases))),flush=True)
    if require_stable:assert report['passed'],'HUD pixels changed with camera phase; see hud-scroll/results.json'
    return report
