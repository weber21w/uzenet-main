"""Compare cached AVR sprite pixels with an independent SAT/atlas compositor.

Frozen synthetic scenes isolate renderer correctness, not gameplay speed.
"""
import hashlib,json
from check import Emulator,OUT,skip_presentation,start_local

def main():
    e=Emulator(OUT/'sprite-check');a=e.api
    try:
        a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
        start_local(e,1,True);skip_presentation(e,True)
        entry=next(v for k,v in e.sym.items() if k=='WolfGameSample' or k.startswith('WolfGameSample.'))
        a.command('STEP_INTO');a.command(f'RUN_TO {entry//2}');a.wait();a.command('STEP_OUT');a.wait()
        def put(offset,values):a.command('WRITE_MEM SRAM '+str((e.sym['wolf_game']+offset)&4095)+' '+' '.join(str(int(v)) for v in values))
        put(0x40,[3]);put(0x1f4,[1])
        e.write('wolf_graphics_started',1)
        atlas=bytes(map(int,(OUT/'game_sprites.h').read_text().split('{',1)[1].split('}',1)[0].split(',')))
        payload=(OUT/'WOLF.DAT').read_bytes();base=json.loads((OUT/'assets.json').read_text())['game']['stage_offset']
        cases=0
        for step,cam in enumerate((0,-4,-8,-1020,-1024,0)):
            ys=[192]*64;xt=[0]*128
            for n in range(24):
                slot=10+n;ys[slot]=(n*11+step*7)%140
                xt[slot*2]=(n*17+step*9)%256;xt[slot*2+1]=(n*14+step*2)%148
            # Nine overlapping sprites exercise the eight-sprite line limit.
            for n in range(9):
                ys[n]=50;xt[n*2]=80+n*2;xt[n*2+1]=(n*10+step*2)%148
            # Right-edge and wrapped top-edge clipping.
            ys[40]=255;xt[80:82]=[255,24]
            ys[41]=246;xt[82:84]=[0,34]
            put(0x200,ys);put(0x280,xt);put(0x103,[cam&255,(cam>>8)&255])
            put(0x70,[step&1]);put(0x1f6,[step%3==1]);put(0x1ff,[16])
            a.frames(48)
            bank=e.read('video_bank');camera=e.read('video_xbyte')
            expected=bytearray(b''.join(payload[base+r*320+camera:base+r*320+camera+64] for r in range(8,80)))
            sprites=[]
            for slot,y in enumerate(ys):
                sy=8+int((y-255 if y>=240 else y+1)/2)
                if not (sy<80 and sy+8>8):continue
                x=xt[slot*2]//2;tile=xt[slot*2+1]&254;flip=step&1
                if step%3==1 and tile>=64:flip^=1
                if tile>=148:flip=0
                sprites.append((x,sy,flip*2048+tile*8))
            for row in range(8,80):
                visible=[v for v in sprites if v[1]<=row<v[1]+8][:8]
                for x,sy,pattern in reversed(visible):
                    pixels=atlas[pattern+(row-sy)*2:pattern+(row-sy)*2+2]
                    for dx in range(4):
                        color=(pixels[dx//2]>>(0 if dx&1 else 4))&15;px=x+dx
                        if not color or px>=128:continue
                        at=(row-8)*64+px//2
                        expected[at]=(expected[at]&240)|color if px&1 else (expected[at]&15)|(color<<4)
            actual=b''.join(a.memory('SPIRAM',(bank<<16)+(row<<9)+camera,64) for row in range(8,80))
            if actual!=expected:
                a.screenshot(e.folder/'failure.png')
                diffs=[(i%64*2,i//64+8,x,y) for i,(x,y) in enumerate(zip(expected,actual)) if x!=y]
                raise AssertionError(('Sprite composition',step,cam,diffs[:20]))
            cases+=1
        assert not e.read('video_misses') and not e.read('wolf_lost_inputs')
        report={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
                'scope':'Frozen synthetic SAT scenes, not gameplay performance','cases':cases,
                'pixels_compared_per_case':9216,'priority_and_eight_sprite_limit':True,
                'clipping_scrolling_flip_transition_and_background_restoration':True}
        (OUT/'sprite-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    finally:e.close()
if __name__=='__main__':main()
