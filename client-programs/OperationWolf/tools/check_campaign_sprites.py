"""Independent pixel oracle for all mission atlases, including special forms.

Frozen scenes exercise rendering only; these are not gameplay measurements.
"""
import hashlib,json
from check import Emulator,OUT
from check_campaign_avr import enter_stage,enter_ambush,put

def main():
    from check_sprite_sort import verify
    native_sort=verify()
    cases=[];payload=(OUT/'WOLF.DAT').read_bytes();meta=json.loads((OUT/'assets.json').read_text())['game']
    for stage in range(7):
        e=Emulator(OUT/'campaign-sprites'/str(stage));a=e.api
        try:
            if stage==6:sample=enter_ambush(e,0)
            else:
                sample=enter_stage(e,stage);a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait()
            a.command('STEP_OUT');a.wait()
            put(e,0x40,[3]);put(e,0x1f4,[1])
            e.write('wolf_graphics_started',1)
            atlas=(OUT/f'stage-{stage}-atlas.bin').read_bytes();base=meta['stages'][stage]['offset']
            for step,(cam,flip,transition,special) in enumerate(((0,0,False,False),(4,1,False,False),(1020,0,True,False),(0,0,False,True),(4,1,True,True))):
                special=special and stage in (1,5)
                ys=[192]*64;xt=[0]*128
                for n in range(24):
                    slot=10+n;ys[slot]=(n*11+step*7)%140
                    xt[slot*2]=(n*17+step*9)%256;xt[slot*2+1]=(n*14+step*2)%256
                for n in range(9):ys[n]=50;xt[n*2:n*2+2]=[80+n*2,(n*10+step*2)%148]
                ys[40]=255;xt[80:82]=[255,24];ys[41]=246;xt[82:84]=[0,34]
                put(e,0x200,ys);put(e,0x280,xt);put(e,0x103,[cam&255,cam>>8])
                put(e,0x70,[flip]);put(e,0x1f6,[transition]);put(e,0x1ff,[16])
                ptr=(0x7000 if stage==1 else 0x8800) if special else 0
                put(e,0x1f9,[ptr&255,ptr>>8]);a.frames(80)
                bank=e.read('video_bank');camera=e.read('video_xbyte')
                expected=bytearray(b''.join(payload[base+r*320+camera:base+r*320+camera+64] for r in range(8,80)))
                sprites=[]
                for slot,y in enumerate(ys):
                    sy=8+int((y-255 if y>=240 else y+1)/2)
                    if not (sy<80 and sy+8>8):continue
                    x=xt[slot*2]//2;tile=xt[slot*2+1]&254;form=flip
                    if transition and tile>=64:form^=1
                    if tile>=(37,36,36,34,16,16,34)[stage]*4:form=0
                    if special and (not transition or tile<64):form=2
                    sprites.append((x,sy,form*2048+tile*8))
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
                diffs=[(i%64*2,i//64+8,x,y) for i,(x,y) in enumerate(zip(expected,actual)) if x!=y]
                assert not diffs,('Mission pixels',stage,step,diffs[:20])
                cases.append({'stage':stage,'case':step,'special_form':bool(special),'pixels':9216})
            assert not e.read('video_misses') and not e.read('wolf_lost_inputs')
            print('Mission',stage+1,'sprite forms and pixels passed',flush=True)
        finally:e.close()
    report={'status':'passed','uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),'scope':'Frozen pixel fixtures, not gameplay','native_sort':native_sort,'cases':cases}
    (OUT/'campaign-sprite-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
