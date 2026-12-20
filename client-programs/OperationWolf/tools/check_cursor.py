"""Verify 60 Hz cursor masks and actual DAC overlay over cached world pixels."""
import hashlib,json
from check import Emulator,OUT,skip_presentation

def main():
    e=Emulator(OUT/'cursor');a=e.api
    try:
        a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
        e.write('wolf_test_override',1);e.write('wolf_test_inputs',[120,72,4,0,160,72,0,0]);a.frames(120);skip_presentation(e)
        e.write('wolf_test_inputs',[120,72,0,0,160,72,4,0]);a.frames(12)
        entry=next(v for k,v in e.sym.items() if k=='WolfGameSample' or k.startswith('WolfGameSample.'))
        a.command('STEP_INTO');a.command(f'RUN_TO {entry//2}');a.wait();a.command('STEP_OUT');a.wait()
        def put(offset,values):a.command('WRITE_MEM SRAM '+str((e.sym['wolf_game']+offset)&4095)+' '+' '.join(map(str,values)))
        put(0x40,[3]);put(0x1f4,[1]);put(0x200,[192]*64)
        a.frames(24)
        def goto(name):a.command('STEP_INTO');a.command(f'RUN_TO {e.sym[name]//2}');a.wait()
        # Frozen actors isolate rendering; they are not a gameplay benchmark.
        a.command('VIDEO_BEAM ENABLE');dac_pixels=0
        goto('WolfVideo');goto('WolfFinish')
        for x,y,xx,yy in ((8,0,240,128),(120,72,120,72),(126,63,128,64)):
            e.write('wolf_test_inputs',[x,y,0,0,xx,yy,0,0]);goto('WolfVideo')
            bank=e.read('video_bank');camera=e.read('video_xbyte')
            frame=a.memory('SPIRAM',bank<<16,57344)
            palette=a.memory('SRAM',e.sym['wolf_palette'],256)
            overlay=a.memory('SRAM',e.sym['wolf_overlay'],128)
            ys=a.memory('SRAM',e.sym['wolf_cursor_y'],2)
            assert list(ys)==[8+(y+7)//2,8+(yy+7)//2],list(ys)
            for physical in range(144):
                goto('wolf_line_end');beam=a.command('VIDEO_BEAM READ');row=8+physical//2
                offset=(row<<9)+(camera if 8<=row<80 else 0)
                packed=frame[offset:offset+64]
                mask=sum((16<<(p*2) if abs(row-ys[p])<=3 else 0)|(32<<(p*2) if row==ys[p] else 0) for p in range(2))
                colors=[palette[((b>>shift)&15)|(overlay[i*2+(shift==0)]&mask)] for i,b in enumerate(packed) for shift in (4,0)]
                expected=[c for i,c in enumerate(colors) for _ in range(6 if i==127 else 11)]
                assert beam['pixels'][304:304+len(expected)]==expected,('Cursor DAC mismatch',x,y,xx,yy,row)
                dac_pixels+=128
            goto('WolfFinish')
        before_fields=e.read('wolf_fields',2);before_pictures=e.read('wolf_presented',2)
        previous=None
        for sample in range(24):
            x=30+sample*4;e.write('wolf_test_inputs',[x,60,0,0,220-sample*4,90,0,0]);goto('WolfVideo')
            overlay=a.memory('SRAM',e.sym['wolf_overlay'],128)
            centers=((x+7)//2,(220-sample*4+7)//2)
            expected=bytearray(128)
            for p,cx in enumerate(centers):
                expected[cx]|=16<<(p*2)
                for at in range(cx-3,cx+4):expected[at]|=32<<(p*2)
            assert overlay==expected,('Stale cursor input',sample)
            assert overlay!=previous;previous=overlay
            goto('WolfFinish')
        fields=(e.read('wolf_fields',2)-before_fields)&65535
        pictures=(e.read('wolf_presented',2)-before_pictures)&65535
        assert fields==24,(fields,pictures)
        assert pictures<=13,(fields,pictures)
        assert not e.read('video_misses') and not e.read('wolf_lost_inputs')
        report={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
                'scope':'Frozen world cursor fixtures; active gameplay measured separately',
                'actual_dac_pixels_checked':dac_pixels,'dac_cases':3,'cursor_updates_in_24_fields':24,
                'world_pictures_during_cursor_motion':pictures,'pixel_cycles':11,'first_pixel_cycle':304}
        (OUT/'cursor-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    finally:e.close()
if __name__=='__main__':main()
