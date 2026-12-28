"""Verify every emitted DAC pixel and cycle in the actual AVR renderer."""
import json
import hashlib
from PIL import Image
from check import Emulator,OUT
def main():
    e=Emulator(OUT/'raster');a=e.api
    try:
        a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
        a.command('VIDEO_BEAM ENABLE')
        def goto(name):
            a.command('STEP_INTO');a.command(f'RUN_TO {e.sym[name]//2}');a.wait()
        goto('WolfVideo');entry=a.command('VIDEO_BEAM READ')
        base=e.read('video_bank')<<16
        stage=a.memory('SPIRAM',base,57344)
        palette=a.memory('SRAM',e.sym['wolf_palette'],256)
        overlay=a.memory('SRAM',e.sym['wolf_overlay'],128)
        cursors=a.memory('SRAM',e.sym['wolf_cursor_y'],2)
        positions=set(range(240,360));starts=[];render=[]
        for physical in range(167):
            goto('wolf_line_end');beam=a.command('VIDEO_BEAM READ')
            row=physical//2;packed=stage[row*512:row*512+64]
            mask=sum((16<<(p*2)if abs(row-cursors[p])<=3 else 0)|(32<<(p*2)if row==cursors[p]else 0)for p in range(2))
            colors=[palette[((b>>s)&15)|(overlay[i*2+(s==0)]&mask)]for i,b in enumerate(packed)for s in(4,0)]
            expected=[c for i,c in enumerate(colors) for _ in range(6 if i==127 else 11)]
            matches=[offset for offset in range(240,360) if beam['pixels'][offset:offset+len(expected)]==expected]
            assert matches,('DAC mismatch',physical,set(beam['pixels']),set(expected))
            positions.intersection_update(matches);starts.append(beam['line_start_abs']);render.append(colors)
        assert len(positions)==1,positions
        assert set(b-a for a,b in zip(starts,starts[1:]))=={1820},sorted(set(b-a for a,b in zip(starts,starts[1:])))
        assert starts[0]-entry['line_start_abs']==1820
        goto('WolfFinish');finish=a.command('VIDEO_BEAM READ')
        assert finish['line_start_abs']-starts[-1]==1820
        im=Image.new('RGB',(128,84))
        im.putdata([((c&7)*255//7,((c>>3)&7)*255//7,((c>>6)&3)*85)
                    for row in render[::2] for c in row]);im.save(OUT/'title-dac.png')
        report={'status':'passed','physical_lines':167,'logical_rows':84,'pixels_checked':21376,
                'uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
                'line_cycles':1820,'pixel_cycles':11,'first_pixel_cycle':next(iter(positions))}
        (OUT/'raster-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
    finally:e.close()
if __name__=='__main__':main()
