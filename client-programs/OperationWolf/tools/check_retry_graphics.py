"""Real continue route plus an independent post-retry sprite pixel fixture."""
import argparse,hashlib,json
from check import Emulator,OUT
from check_campaign_avr import enter_stage,put

def case(stage,enhanced=False):
    from check_coproc_audio import CONFIG
    e=Emulator(OUT/('retry-graphics-enhanced'if enhanced else'retry-graphics')/str(stage),CONFIG if enhanced else'');a=e.api
    def card():return 0 if e.read('wolf_scene')else a.memory('SRAM',e.sym['old_dirty'],1)[0]
    def press():
        e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);a.frames(4)
        e.write('wolf_test_inputs',[120,72,4,0,160,72,0,0]);a.frames(90)
        e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);a.frames(4)
    def sprites():
        put(e,0x40,[3]);put(e,0x1f4,[1]);put(e,0x200,[192]*64)
        ys=[192]*64;ys[10]=50;put(e,0x200,ys)
        xt=[0]*128;xt[20:22]=[80,24];put(e,0x280,xt)
        put(e,0x103,[0,0])
    try:
        sample=enter_stage(e,stage,1)
        a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait();a.command('STEP_OUT');a.wait()
        # Warm a flipped/special-form cache before the real defeat route.
        sprites();put(e,0x70,[1]);put(e,0x1f9,[0,0x70])
        if 'wolf_graphics_started'in e.sym:e.write('wolf_graphics_started',1)
        a.frames(24)
        if stage==0:
            e.write('wolf_scenery_pending',[1,0,0,0]);a.frames(24)
        put(e,0x5b,[1]);put(e,0x108,[0]);put(e,0x105,[27]);put(e,0x40,[2]);a.frames(40)
        assert card()==26
        for expected in (30,2+stage,8+stage,29):
            press();assert card()==expected,('Retry route',stage,expected,card())
        e.write('wolf_test_inputs',[120,72,4,0,160,72,0,0])
        a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["show_stage"]//2}');a.wait()
        e.write('wolf_scenery_pending',[255]*4);e.write('wolf_scenery_phase',64)
        a.command('STEP_OUT');a.wait()
        assert not e.read('wolf_scenery_pending',4) and not e.read('wolf_scenery_phase'),'Retry retained queued scenery damage'
        data=(OUT/'WOLF.DAT').read_bytes();meta=json.loads((OUT/'assets.json').read_text())['game']
        base=meta['stages'][stage]['offset']
        for row in range(8,80):
            expected_bg=data[base+row*320:base+row*320+256]
            actual_bg=a.memory('SPIRAM',(row<<9)+320,192)+a.memory('SPIRAM',65536+(row<<9)+320,64)
            assert actual_bg==expected_bg,('Retry retained scenery damage',stage,row)
        assert e.read('wolf_scene')and not e.read('wolf_error')
        # These source flags deliberately survive retry. The renderer must
        # nevertheless show the freshly loaded normal CHR, just like SMS VRAM.
        assert a.memory('SRAM',e.sym['wolf_game']+0x70,1)==b'\1'
        assert a.memory('SRAM',e.sym['wolf_game']+0x1f9,2)==b'\0\x70'
        e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);sprites();a.frames(24)
        atlas=(OUT/f'stage-{stage}-atlas.bin').read_bytes()
        actual_atlas=b''.join(a.memory('SPIRAM',(row<<9)+320,192)for row in range(80,112))
        assert actual_atlas==atlas,'Reloaded atlas bytes differ'
        data=(OUT/'WOLF.DAT').read_bytes();meta=json.loads((OUT/'assets.json').read_text())['game']
        base=meta['stages'][stage]['offset']
        expected=bytearray(b''.join(data[base+row*320:base+row*320+64]for row in range(8,80)))
        for dy in range(8):
            pixels=atlas[24*8+dy*2:24*8+dy*2+2]
            for dx in range(4):
                color=(pixels[dx//2]>>(0 if dx&1 else 4))&15
                if color:
                    px=40+dx;at=(33+dy-8)*64+px//2
                    expected[at]=(expected[at]&240)|color if px&1 else (expected[at]&15)|(color<<4)
        bank=e.read('video_bank');actual=b''.join(a.memory('SPIRAM',(bank<<16)+(row<<9),64)for row in range(8,80))
        diffs=[(i,x,y)for i,(x,y)in enumerate(zip(expected,actual))if x!=y]
        a.screenshot(e.folder/'after-retry.png')
        assert not diffs,('Post-retry normal sprite pixels',stage,diffs[:20])
        if enhanced:assert e.read('wolf_coproc_mode')==1 and not e.read('uart_rx_faults')
        return {'stage':stage,'normal_pixels_after_retry':True,'source_flags_retained':True,'atlas_exact':True,'scenery_reset':True}
    finally:e.close()

def main():
    p=argparse.ArgumentParser();p.add_argument('--enhanced',action='store_true');args=p.parse_args()
    cases=[case(stage,args.enhanced)for stage in (0,1)]
    report={'status':'passed','uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),
            'scope':'Actual continue path followed by a frozen sprite pixel fixture, not an unassisted playthrough','cases':cases}
    report['enhanced_audio']=args.enhanced
    (OUT/('retry-graphics-enhanced-checks.json'if args.enhanced else'retry-graphics-checks.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
