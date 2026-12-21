"""Independent full-frame oracle from the uncompressed original sprite exports."""
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]


def check(api,s):
    def read(name,n=1):return int.from_bytes(api.memory('SRAM',s[name],n),'little')
    scene=read('boss_scene')
    raw=(ROOT/('default/boss/CELLOREF.DAT' if scene else 'default/boss/ARENAREF.DAT')).read_bytes()
    normal=(ROOT/'default/combat/SPRITES.DAT').read_bytes()
    boss=(ROOT/'default/boss/BOSSREF.DAT').read_bytes()
    fall=(ROOT/'default/boss/FALLREF.DAT').read_bytes()
    expected=[(raw[(y//8*20+x//8)*32+(y&7)*4+(x&7)//2]>>(0 if x&1 else 4))&15
              for y in range(128) for x in range(160)]
    attrs=api.memory('SRAM',s['attributes'],360)
    expected_attrs=bytearray(raw[11520:11880])
    if read('dialogue'):
        for row in range(10,16):expected_attrs[row*20+1:row*20+19]=bytes([7])*18
    assert attrs==expected_attrs,('Boss palette groups',list(attrs[:20]),list(expected_attrs[:20]))
    palette=api.memory('SRAM',s['live_palette'],128)
    reward=read('boss_reward')
    expected_palette=bytearray(raw[11960:12088])
    if reward and not scene:
        from room_pack import read_pack
        colors=read_pack((ROOT/'default/rooms/packs/1_06_00_0.RPK').read_bytes())['parts']['palettes_dac'][49:52]
        for group in range(8):
            for ink,c in zip((12,13,15),colors):expected_palette[group*16+ink]=c
    if scene:
        import re
        from export_ladx import SRC,rgb_values,dac
        colors=rgb_values((SRC/'code/entities/bank36.asm').read_text().split('InstrumentPalette::')[1].split('cycleInstrumentItemColor::')[0])
        colors=[tuple((v>>3)*255//31 for v in c) for c in colors]
        tick=read('opening_tick',2)
        elapsed=512-read('boss_death',2) if reward==3 else 0
        at=((tick-elapsed)&65535)>>3&15
        for group in range(8):
            for ink,c in zip((12,13,15),(0,dac(colors[at*2]),dac(colors[at*2+1]))):expected_palette[group*16+ink]=c
        if reward==3:
            step=max(0,min(7,(elapsed-192)//32))
            expected_palette=bytearray(min(7,(c&7)+step)|(min(7,((c>>3)&7)+step)<<3)|(min(3,(c>>6)+(step//2))<<6) for c in expected_palette)
        if reward>=4:
            expected_palette=bytearray([255]*128);expected_palette[112:]=raw[12072:12088]
    assert palette==expected_palette,('Scene palette',scene,reward)
    def draw(x,y,g):
        remote=128<=g<160
        if remote:g&=31
        elif g>=160:g-=32
        if g>=188:data,base,index=fall,0x1000,g-188
        elif g>=152:data,base,index=boss,0xa000,g-152
        else:data,base,index=normal,0x6c00,g
        at=int.from_bytes(data[index*150+148:index*150+150],'little')-base
        pixels=[c for v in data[at:at+128] for c in (v>>4,v&15)]
        for yy in range(16):
            for xx in range(16):
                px,py=x+xx,y+yy
                if not(0<=px<160 and 0<=py<128):continue
                c=pixels[yy*16+xx];p=py*160+px
                if c and not(attrs[py//8*20+px//8]&128 and 8<=expected[p]<=11):
                    expected[p]=c|8 if remote else c
    tick=read('opening_tick',2);actors=api.memory('SRAM',s['actors'],18)
    if not scene and read('boss_death',2)<160:
        for part,delta in ((4,46),(3,36),(2,24),(1,12)):
            x,y=api.memory('SPIRAM',0x14d00+((read('boss_index')-delta)&127)*2,2)
            draw(x,y,216+(0 if part<3 else 1 if part==3 else 2+((tick>>3)&1)))
        x,y=actors[6:8]
        for q in range(4):draw(x-8+(q&1)*16,y-8+(q>>1)*16,184+read('boss_pose')*4+q)
    if reward==1 and not scene:
        x,y=actors[6:8];draw(x,y-(read('boss_x',2)>>4),223)
    if scene and not reward:draw(actors[6],actors[7],225)
    if scene and reward==2:
        parts=api.memory('SRAM',s['boss_parts'],6)
        for i in range(3):
            p=int.from_bytes(parts[i*2:i*2+2],'little');age=p&255
            if age<56:
                x=actors[0]+(-10-(age+3)//4 if p&256 else 10+age//4)
                y=actors[1]-8-(age*3+15)//16
                draw(max(0,min(144,x)),max(0,min(112,y)),226+((p>>9)&1))
    for who in (0,2):
        x,y,d,hp,swing,inv=actors[who*6:who*6+6]
        if who==0 and scene and reward:
            if reward<4:draw(x,y,224);draw(x,max(0,y-12),225)
            continue
        if who==0 and reward==2 and not scene:
            draw(x,y,224);draw(x,max(0,y-12),223)
            continue
        falling=read('boss_fall') if who==0 else 0
        if falling:
            elapsed=96-falling
            if elapsed<64:draw(x,y,220+min(2,elapsed//16))
            continue
        if not hp or inv&4:continue
        jump=read('jump_time') if who==0 else 0
        y=max(0,y-jump*(32-jump)//32)
        if swing:
            f=api.memory('FLASH',s['swing_frames']+(d*3+(0 if swing>11 else 1 if swing>8 else 2))*6,6)
            for i in range(2):
                dx=int.from_bytes(f[2+i*2:3+i*2],'little',signed=True)
                dy=int.from_bytes(f[3+i*2:4+i*2],'little',signed=True)
                draw(max(0,min(144,x+dx)),max(0,min(112,y+dy)),f[i])
        else:draw(x,y,(128 if who else 0)+13+d*2+((tick>>3)&1))
    if read('dialogue'):
        for y in range(80,128):
            for x in range(8,152):expected[y*160+x]=1 if x in (8,151) or y in (80,127) else 0
        page=read('dialogue_page');count=read('dialogue_char');record=1 if reward==4 else 0
        font=(ROOT/'default/combat/TEXTFONT.DAT').read_bytes()
        for i in range(count):
            g=raw[16000+record*160+1+page*32+i];tile=font[g*32:(g+1)*32]
            for yy in range(8):
                for xx in range(8):
                    c=tile[yy*4+xx//2];expected[(88+(i//16)*16+yy)*160+16+(i%16)*8+xx]=(c>>(0 if xx&1 else 4))&15
    actual=[c for v in api.memory('SPIRAM',0x12000,10240) for c in (v>>4,v&15)]
    differences=[]
    for p,(a,b) in enumerate(zip(actual,expected)):
        group=attrs[p//160//8*20+(p%160)//8]*16
        if palette[group+a]!=palette[group+b]:differences.append((p%160,p//160,a,b))
    assert not differences,('Boss source pixels',len(differences),differences[:12])
