"""Exercise real offroad effect selection and verify its composited pixels."""
from pathlib import Path
import json,re,struct
R=Path(__file__).resolve().parents[1]

def check_dust(api,symbols,directory,pump):
    directory=Path(directory);directory.mkdir(parents=True,exist_ok=True)
    def mem(n,size=1):return api.memory('SRAM',symbols[n],size)
    def write(n,data):api.command(f'WRITE_MEM SRAM {symbols[n]&65535} '+' '.join(map(str,data)))
    name=next(n for n in symbols if n.startswith('badges_step'))
    api.command('RUN_TO '+str(symbols[name]//2));api.wait()
    # Inspected GCC clone removes the constant slots pointer: frame is r24.
    api.command('WRITE_REG R24 16' if '.constprop.' in name else 'WRITE_REG R22 16')
    camera=struct.unpack('<HH',mem('rcproam_vm',14)[8:12])
    catalog=(R/'assets/track_catalog.bin').read_bytes();slot=(mem('rcp_track_bank')[0]-24)//2
    track=catalog[slot*0x20000:(slot+1)*0x20000]
    src=(R/'assets/track_surface.c').read_text().split('PROGMEM={',1)[1].split('};',1)[0]
    surfaces=bytes(int(v,16) for v in re.findall('0x([0-9a-fA-F]{2})',src))
    def surface(x,y):
        x+=camera[0];y+=camera[1];tile=track[(y//8)*128+x//8]
        return surfaces[tile*2+(y//4&1)]>>(4*(x//4&1))&15
    candidates=[(x,y) for y in range(32,168,8) for x in range(16,200,8)
        if all(surface(x+dx,y+dy)==3 for dy in range(0,16,4) for dx in range(0,16,4))]
    assert candidates,'no grass patch in current racing viewport'
    x,y=candidates[0]
    cars=bytearray(40);cars[:5]=bytes([x,y,1,32,0]);write('cars',cars);write('pos_flash',bytes(4))
    physical=bytearray(mem('phys',156));physical[2:6]=struct.pack('<HH',camera[0]+x+8,camera[1]+y+8)
    physical[6]=0;physical[8]=96;physical[17]=(physical[17]&0xc0)|3|(3<<3)
    write('phys',physical)
    api.command('STEP_OUT');api.wait()
    effects=mem('cars',40)[20:40];dust=effects[:5]
    assert dust==bytes([x+4,y-11,1,2,0]),list(dust)
    assert not any(effects[i*5+2] for i in range(1,4)),list(effects)
    prepare=next(n for n in symbols if n.startswith('ProcessSpritesCustom'))
    api.command('RUN_TO '+str(symbols[prepare]//2));api.wait();api.command('STEP_OUT');api.wait()
    count=mem('rcproam_vm_ram_tile_used')[0]
    cells=struct.unpack('<'+'H'*count,mem('rcproam_vm_ram_tiles_list',count*2))
    pixels=mem('rcproam_vm_ram_tiles',2048);fx,fy=mem('rcproam_vm',14)[12:14]
    app=(R/'RcProAm.c').read_text()
    raw=app.split('static const uint8_t particle_px',1)[1].split('PROGMEM={',1)[1].split('};',1)[0]
    frames=bytes(int(v,16) for v in re.findall('0x([0-9a-fA-F]{2})',raw))
    pal=app.split('static const uint8_t particle_pal',1)[1].split('PROGMEM={',1)[1].split('};',1)[0]
    palette=bytes(int(v,16) for v in re.findall('0x([0-9a-fA-F]{2})',pal))
    checked=0
    for py in range(8):
        for px in range(8):
            v=frames[64+py*4+px//2]>>(0 if px&1 else 4)&15
            if not v:continue
            sx=dust[0]+fx+px;sy=dust[1]+fy+py;cell=(sy//8)*256+sx//8
            assert cell in cells,('dust cell skipped',cell,list(cells))
            actual=pixels[cells.index(cell)*64+(sy&7)*8+(sx&7)]
            assert actual==palette[v],(px,py,actual,palette[v])
            checked+=1
    api.frames(1);pump()
    report=dict(passed=True,grass_patch=[x,y],camera=list(camera),descriptor=list(dust),opaque_pixels_checked=checked)
    (directory/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    print('OFFROAD_DUST',json.dumps(report),flush=True)
    return report
