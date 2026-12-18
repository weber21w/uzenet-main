"""Match car descriptors and tile/pixel output from the same preparation call.

Per-field descriptor reads can straddle project_car and preparation. That was
harmless for conservative rectangles but gives false omissions for opacity.
Debugger boundaries here add no AVR instructions or persistent SRAM.
"""
from pathlib import Path
import json,re,struct
R=Path(__file__).resolve().parents[1]
def check_opacity(api,symbols,directory,pump):
    directory=Path(directory);directory.mkdir(parents=True,exist_ok=True)
    app=(R/'assets/car_sprites.c').read_text()
    def data(name):
        body=app.split('const uint8_t '+name,1)[1].split('={',1)[1].split('};',1)[0]
        return bytes(int(v,16) for v in re.findall('0x([0-9a-fA-F]{2})',body))
    art=data('rcproam_car_frame_pixels');palettes=data('rcproam_car_palettes')
    prepare=next(n for n in symbols if n.startswith('ProcessSpritesCustom'))
    def mem(n,size=1):return api.memory('SRAM',symbols[n],size)
    def write(n,data):api.command(f'WRITE_MEM SRAM {symbols[n]&65535} '+' '.join(map(str,data)))
    cases=[];checked=0
    for sample in range(128):
        api.command('RUN_TO '+str(symbols[prepare]//2));api.wait()
        fx,fy=mem('rcproam_vm',14)[12:14]
        phase_x=sample&7;phase_y=(sample>>3)&7
        dx=(phase_x-fx)&7;dy=(phase_y-fy)&7
        cars=bytearray()
        for car in range(4):
            x=48+40*(car&1)+dx;y=40+40*(car>>1)+dy
            cars+=bytes([x,y,1,(sample+car*7)&63,car])
        for car in range(4):
            x,y=cars[car*5:car*5+2];cars+=bytes([x+4,y-8,sample>>6,4+car,0x38])
        write('cars',cars)
        late=mem('rcp_mux_late')[0]
        api.command('STEP_OUT');api.wait()
        yields=(mem('rcp_mux_late')[0]-late)&255
        count=mem('rcproam_vm_ram_tile_used')[0]
        cells=struct.unpack('<'+'H'*count,mem('rcproam_vm_ram_tiles_list',count*2))
        pixels=mem('rcproam_vm_ram_tiles',2048);missing=[];expected=set()
        for car in range(4):
            x,y,_,o,pal=cars[car*5:car*5+5];fold=o&31;source=min(fold,32-fold)
            required={};frame=art[source*128:(source+1)*128]
            for py in range(16):
                for px in range(16):
                    v=frame[py*8+px//2]>>(0 if px&1 else 4)&15
                    if not v:continue
                    sx=x+fx+(15-px if o>32 else px);sy=y+fy+(15-py if 16<o<=48 else py)
                    cell=(sy//8)*256+sx//8;required[sx,sy]=(cell,palettes[pal*16+v])
            expected.update(cell for cell,_ in required.values())
            if not {cell for cell,_ in required.values()}<=set(cells):missing.append(car);continue
            for (sx,sy),(cell,color) in required.items():
                actual=pixels[cells.index(cell)*64+(sy&7)*8+(sx&7)]
                assert actual==color,('matched sprite pixel mismatch',sample,car,sx,sy,actual,color)
                checked+=1
        cases.append(dict(sample=sample,phase=[phase_x,phase_y],badges=bool(sample>>6),
            allocated=count,opaque_car_cells=len(expected),missing_cars=missing,deadline_yields=yields))
        api.frames(1);pump()
    report=dict(passed=True,matched_preparation=True,cases=cases,pixel_checks=checked,
        missing_cars=sum(len(c['missing_cars']) for c in cases),
        omission_frames=sum(bool(c['missing_cars']) for c in cases),
        deadline_yields=sum(c['deadline_yields'] for c in cases),
        car_presentations=4*len(cases),hardware_tested=False)
    (directory/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    print('OPACITY_MATCHED',json.dumps({k:report[k] for k in ['passed','pixel_checks','missing_cars','omission_frames','car_presentations','deadline_yields']}),flush=True)
    return report
