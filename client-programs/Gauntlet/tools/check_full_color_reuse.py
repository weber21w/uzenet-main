"""Compare retained pictures against forced full redraws in the real 256K ELF.

Debugger-staged renderer fixture; controller/BL5 flow is checked separately.
Every comparison decodes the actual SPI packets through the AVR DAC tables.
"""
import hashlib,json,struct
from pathlib import Path
from emulator_calls import Calls,ROOT
from full_color_word_assets import OUT as ASSETS,LAYOUT as L,INDEX
from full_color_levels import level_variants
from full_color_word_checks import check_restore_copies

GAME=ROOT/'build/full-color-256k/game'
OUT=ROOT/'build/full-color-256k/reuse-check'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    normal=hashlib.sha256((ROOT/'default/GAUNT128.UZE').read_bytes()).hexdigest()
    cartridge=hashlib.sha256((GAME/'GAUNT256.UZE').read_bytes()).hexdigest()
    catalog=(ASSETS/'FCLEVEL.DAT').read_bytes();scenes={}
    for n in range(354):
        level,variant,crc,at,length=INDEX.unpack_from(catalog,16+n*INDEX.size)
        if not variant:scenes[level]=catalog[at+12:at+length]
    atlas=(ROOT/'build/full-color-256k/ATLAS4.DAT').read_bytes();cases=[]
    pages=(1,2,3,4,6,7,8,9,10,11,12,13)
    with Calls(GAME,OUT/'emulator',spiram_pages_mode=4,rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        assert c.call('SpiRamInitGetSize')[0]==4
        restore_copy_checks=check_restore_copies(c,L)
        c.write('SPIRAM',131072,atlas)
        hb=c.sym['hero_background']
        def get(name,n=1):return int.from_bytes(c.api.memory('SRAM',c.sym[name],n),'little')
        def picture():
            stream=c.api.memory('SPIRAM',L['FC_WORD_VIEW_BASE'],L['FC_WORD_VIEW_BYTES'])
            tables={}
            for start in range(0,len(pages),8):
                batch=pages[start:start+8]
                tables.update({page:bytes(response['values']) for page,response in zip(batch,c.api.commands([f'READ_MEM SRAM {page*256} 256' for page in batch]))})
            result=bytearray()
            for at in range(0,len(stream),3):
                page,left,right=stream[at:at+3]
                result.extend(tables[page>>4][left:left+4]+tables[page&15][right:right+4])
            assert len(result)==504*200
            # The raster's 32-cell coarse window contains every fine-scroll
            # sample. The unused mirrored copy may intentionally remain clean.
            start=((get('s240_x',2)>>3)&31)*8
            window=b''.join(result[row*504+start:row*504+start+256] for row in range(200))
            return window,c.api.memory('SRAM',0x501,240)
        def check(label,reused,patched=None,reclaimed=None,verify=True):
            before=c.api.memory('SRAM',hb+30,1)[0]
            counters=c.api.memory('SRAM',hb+23,2)
            _,cycles=c.call('FullColorWordSceneRefresh')
            assert not get('s240_error'),('Renderer error',label,get('s240_error'))
            delta=(c.api.memory('SRAM',hb+30,1)[0]-before)&255
            assert bool(delta)==reused,('Reuse decision',label,delta,reused)
            after=c.api.memory('SRAM',hb+23,2)
            reclaim_delta=(after[0]-counters[0])&255;patch_delta=(after[1]-counters[1])&255
            if patched is not None:assert bool(patch_delta)==patched,('Patch decision',label,patch_delta,patched)
            if reclaimed is not None:assert bool(reclaim_delta)==reclaimed,('Reclaim decision',label,reclaim_delta,reclaimed)
            full_cycles=None
            if verify:
                expected=picture()
                # The reference restores both foreground copies and draws in
                # full with a fresh dictionary. Clear visible-copy and reuse;
                # bit4 forces the original per-frame dictionary reset.
                flags=c.api.memory('SRAM',hb+12,1)[0]
                c.write('SRAM',hb+12,bytes([(flags&~32)|16]))
                c.write('SRAM',hb+28,b'\0')
                _,full_cycles=c.call('FullColorWordSceneRefresh')
                actual=picture()
                if actual!=expected:
                    for n,(want,got) in enumerate(zip(expected,actual)):
                        (OUT/('mismatch-'+str(n)+'-retained.bin')).write_bytes(want)
                        (OUT/('mismatch-'+str(n)+'-full.bin')).write_bytes(got)
                    print('Mismatch',label,'camera',get('s240_x',2),get('s240_y',2),
                          'different bytes',[sum(a!=b for a,b in zip(want,got)) for want,got in zip(expected,actual)],flush=True)
                assert not get('s240_error') and actual==expected,('Retained/full pixels differ',label)
                flags=c.api.memory('SRAM',hb+12,1)[0]
                c.write('SRAM',hb+12,bytes([(flags&~16)|32]))
                # Changing copy modes needs a full rebuild. The reference
                # paints foreground into both copies; selected partial
                # restoration intentionally leaves the unused copy alone.
                # Without this rebuild, later dual-copy references can read
                # stale foreground from their always-left source packets.
                c.write('SRAM',hb+28,b'\0')
                c.call('FullColorWordSceneRefresh')
                assert not get('s240_error') and picture()==expected,('Selected-copy rebuild differs',label)
            cases.append(dict(level=level+1,label=label,reused=reused,patched=bool(patch_delta),
                reclaimed=bool(reclaim_delta),cycles=cycles,full_cycles=full_cycles,pixels_verified=verify,
                fixture_camera=[cx,cy]))
        def actor(slot,x,y,kind=18,direction=2,flags=1,hp=10,due=0):
            c.write('SPIRAM',15808+slot,bytes([kind]))
            c.write('SPIRAM',96064+slot*8,struct.pack('<6BH',x,y,kind,direction,hp,flags,due))
        for level,cx,cy in ((9,151,223),(37,503,223),(98,0,0),(98,503,280)):
            pack=next(level_variants(level))[1]
            c.write('SPIRAM',0,pack)
            c.write('SPIRAM',L['FC_WORD_SCENE_BASE'],scenes[level])
            c.write('SPIRAM',15808,bytes(128));c.write('SPIRAM',96064,bytes(1024))
            c.write('SPIRAM',120160,bytes(36))
            c.write('SPIRAM',97088+0x39,bytes([128])*4)
            for name,value,size in (('s240_x',cx,2),('s240_y',cy,2),('player_px',(cx+61)&511,2),('player_py',cy+41,2),
                ('player_count',1,1),('view_player',0,1),('player_enabled',1,1),('player_class',3,1),('player_health',820,2),
                ('player_pose',0,1),('player_exit',0,1),('player_transition',0,1),('dragon_scene',0,1),('s240_error',0,1),
                ('join_notice',0,1),('monster_tick',0,2),('link_state',0,1)):
                c.put(name,value,size)
            c.write('SRAM',c.sym['shots'],bytes(12));c.write('SRAM',hb,bytes(32))
            c.write('SRAM',hb+12,b'\x20')
            ax=((cx>>3)+5)&63;ay=(cy>>3)+6
            actor(2,ax,ay);actor(3,(ax+1)&63,ay,19,6,5)
            c.call('FullColorWordWorldRestore')
            check('cold',False);check('unchanged',True)
            c.put('player_health',819,2);check('health HUD only',True)
            c.put('player_health',0,2);check('dead hero fallback',False)
            c.put('player_health',819,2);check('revived hero',False)
            actor(2,ax,ay,hp=7,due=12345);check('health/cooldown metadata only',True)
            actor(2,ax,ay,flags=5);check('saved monster animation',False,patched=True)
            c.put('player_px',(cx+64)&511,2);check('hero movement',False)
            c.put('player_pose',8);check('hero animation',False)
            c.put('s240_x',(cx+1)&511,2);check('fine camera scroll',(cx>>3)==(((cx+1)&511)>>3))
            c.put('nes_cache_prefix',0);c.call('NesCache',[(24,2,1)])
            check('simulation borrowed the LUT',True)
            actor(127,((cx>>3)+40)&63,ay,25);check('offscreen final-slot birth',True)
            actor(127,((cx>>3)+41)&63,ay,25);check('offscreen final-slot movement',True)
            actor(127,(ax+3)&63,ay,25);check('visible final-slot birth',False,patched=True)
            c.write('SPIRAM',15808+127,b'\0');check('visible final-slot removal',False,patched=True)
            if level==9:
                for hero in (0,1,2,3):
                    c.put('player_class',hero);check('hero class '+str(hero),False)
                    check('same hero class '+str(hero),True)
                c.write('SRAM',c.sym['shots'],struct.pack('<HHBB',(cx+70)&511,cy+52,2,6))
                check('player arrow active',False)
                c.write('SRAM',c.sym['shots']+5,b'\0');check('player arrow removed',False)
                check('player arrow gone',True)
                c.write('SPIRAM',120160,struct.pack('<HHBB',(cx+75)&511,cy+56,2,1))
                check('enemy shot born',False);check('stationary enemy shot',True)
                c.put('monster_tick',1,2);check('opposite shot parity',False)
                c.put('monster_tick',2,2);check('rotated shot priority',False)
                c.write('SPIRAM',120160,bytes(36));check('enemy shot removed',False)
                c.put('monster_tick',3,2);check('no shots ignores parity',True)
                # Exercise the real static stamp invalidation hook under a hero.
                tx=((cx+64)&511)>>3;ty=(cy+41)>>3
                old=scenes[level][ty*64+tx]
                lookup=scenes[level][L['FC_WORD_LOOKUP_OFFSET']:L['FC_WORD_LOOKUP_OFFSET']+2048]
                key=next(k for k,v in enumerate(lookup) if v==old)
                c.write('SRAM',0x5c8,bytes([key&255,0,0,0,key>>8,0,0,0]))
                c.call('FullColorWordStamp',[(24,tx,1),(22,ty,1),(20,0x5c8,2),(18,0x5cc,2),(16,1,1)])
                check('unchanged terrain stamp beneath hero',True)
                key=next(k for k,v in enumerate(lookup) if v!=255 and v!=old)
                c.write('SRAM',0x5c8,bytes([key&255,0,0,0,key>>8,0,0,0]))
                c.call('FullColorWordStamp',[(24,tx,1),(22,ty,1),(20,0x5c8,2),(18,0x5cc,2),(16,1,1)])
                check('terrain changed beneath hero',False)
                c.put('player_count',2);check('local two-player fallback',False)
                c.put('player_count',1);check('return to single-player',False)
                c.put('link_state',3);check('network prediction fallback',False)
                c.put('link_state',0);check('return to offline',False)
                c.put('room_frames',60,2);check('treasure timer fallback',False)
                c.put('room_frames',0,2);check('return from treasure timer',False)
                # Recompose original-order overlap, including a stationary hero
                # and unchanged actors which straddle the region's boundary.
                for slot in (0,1,63,64,127):
                    actor(slot,get('player_px',2)>>3,get('player_py',2)>>3,18+slot%9)
                check('overlapping actor births under hero',False,patched=True)
                actor(63,ax,ay,22,flags=5);check('overlapping actor moves away',False,patched=True)
                actor(64,ax,ay,19,flags=0);check('actor becomes invisible',False,patched=True)
                for slot in range(16,24):actor(slot,ax,ay,due=0xabcd)
                check('dense eight-slot group',False,patched=True)
                actor(16,ax,ay,flags=5,due=0x1234)
                check('dense group animation',False,patched=True)
                for slot in range(17,23):c.write('SPIRAM',15808+slot,b'\0')
                check('sparse group endpoints with stale records',False,patched=True)
                for slot in (0,1,2,3,63,64,127,*range(16,24)):c.write('SPIRAM',15808+slot,b'\0')
                check('entire ordinary actor plane removed',False,patched=True)
                # Exercise all sixteen group bits and mask-cache entries.
                # Fifteen groups share one footprint, separate from group0.
                for group in range(16):actor(group*8,(ax+(8 if group else 0))&63,ay+(4 if group else 0))
                check('all sixteen visible actor groups',False,patched=True)
                actor(0,ax,ay,flags=5)
                check('only first group intersects region',False,patched=True)
                actor(120,(ax+8)&63,ay+4,flags=5)
                check('last group priority with cached middle group',False,patched=True)
                for group in range(16):c.write('SPIRAM',15808+group*8,b'\0')
                check('sixteen actor groups removed',False,patched=True)
                # Deliberately retain a live dictionary for many redraws; the
                # final comparison detects accumulated stale pixels/codes.
                for step in range(48):
                    if step%8==0:
                        expected=picture()
                        c.put('nes_cache_prefix',0);c.call('NesCache',[(24,2,1)])
                        check('live dictionary survives borrowed LUT '+str(step),True,verify=False)
                        assert picture()==expected,('Borrowed LUT changed retained pixels',step)
                        cases[-1]['cache_pixels_verified']=True
                    actor(127,(ax+step%9)&63,ay+step%5,18+step%9,direction=step%8,flags=1+(step%2)*4)
                    check('retained dictionary sequence '+str(step),False,verify=step==47)
                # Capacity failures must restore all foreground and redraw,
                # preserving pixels outside the patch. Force a genuine miss.
                for reason in ('hash','LUT'):
                    c.write('SRAM',hb+4,(512 if reason=='hash' else 0).to_bytes(2,'little'))
                    if reason=='LUT':
                        c.write('SRAM',hb+8,(256).to_bytes(2,'little'))
                        c.write('SRAM',hb+11,b'\x0b')
                    actor(126,(ax+11)&63,ay+8,26,direction=7,flags=5)
                    check(reason+' exhaustion retries full picture',False,patched=False,reclaimed=True)
                    c.write('SPIRAM',15808+126,b'\0');check(reason+' test actor removed',False,patched=True)
            if level==9:
                # Player arrows now retain/patch too. Lifetime alone is not a
                # visual dependency; births, direction, movement, overlaps and
                # removal must still match an uncached full reference.
                for hero in range(4):
                    c.put('player_class',hero);check('shot fixture hero '+str(hero),False)
                    for direction in range(8):
                        sx=(get('player_px',2)+6)&511;sy=get('player_py',2)+6
                        c.write('SRAM',c.sym['shots'],struct.pack('<HHBB',sx,sy,direction,6))
                        check('player shot '+str(hero)+'/'+str(direction),False,patched=True)
                        c.write('SRAM',c.sym['shots']+5,b'\x05')
                        check('player shot lifetime metadata',True,patched=False)
                        c.write('SRAM',c.sym['shots'],struct.pack('<HHBB',(sx+3)&511,sy+2,direction,4))
                        check('moving player shot',False,patched=True)
                    c.write('SRAM',c.sym['shots'],bytes(12));check('player shot removed '+str(hero),False,patched=True)
            # Coarse clipping, mirrored X seam, physical row seam, and alpha
            # edges all remain exact when only one actor's bounds change.
            for edge,x,y,visible in (('left',((get('s240_x',2)>>3)-1)&63,ay,True),
                             ('right',((get('s240_x',2)>>3)+30)&63,ay,True),
                             ('bottom',ax,(cy>>3)+23,True),('top',ax,max(0,(cy>>3)-1),True),
                             ('right unused backing',((get('s240_x',2)>>3)+31)&63,ay,False),
                             ('bottom unused backing',ax,(cy>>3)+24,False)):
                actor(127,x,y,25);check(edge+' edge birth',not visible,patched=visible)
                actor(127,x,y,25,flags=5);check(edge+' edge animation',not visible,patched=visible)
                c.write('SPIRAM',15808+127,b'\0');check(edge+' edge removal',not visible,patched=visible)
            if level==98 and cy==0:
                c.put('monster_tick',0,2)
                c.write('SPIRAM',120160,struct.pack('<HHBB',2,2,2,1))
                check('negative-edge enemy shot',False)
                actor(127,63,0,25);check('actor beneath negative-edge shot',False,patched=True)
                actor(127,63,0,25,flags=5);check('animation beneath negative-edge shot',False,patched=True)
                c.write('SPIRAM',15808+127,b'\0');check('removal beneath negative-edge shot',False,patched=True)
                c.write('SPIRAM',120160,bytes(36));check('negative-edge shot removed',False)
            # Fine camera movement retains the exact same guarded tile window.
            # Every axis offset and hero alignment must match an independent
            # full dual-copy redraw, including actors under the old/new hero.
            bx=get('s240_x',2)&~7;by=get('s240_y',2)&~7
            hx=(bx+64)&511;hy=min(by+48,456)
            c.put('s240_x',bx,2);c.put('s240_y',by,2)
            c.put('player_px',hx,2);c.put('player_py',hy,2)
            actor(0,(hx>>3)+1,hy>>3,18,flags=5)
            actor(1,(hx>>3)+2,(hy>>3)+1,19)
            check('fine-motion fixture setup',False)
            for hero in range(4):
                for fine in range(8):
                    c.put('player_class',hero);c.put('player_pose',(hero*8+fine)%24)
                    c.put('player_px',(hx+fine)&511,2);c.put('player_py',hy+((fine*5)&7),2)
                    c.put('s240_x',bx+fine,2);c.put('s240_y',by+((fine*3)&7),2)
                    check('fine hero/camera '+str(hero)+'/'+str(fine),False,patched=True)
            for fy in range(8):
                for fx in range(8):
                    c.put('s240_x',bx+fx,2);c.put('s240_y',by+fy,2)
                    check('camera-only fine '+str(fx)+'/'+str(fy),True,patched=False)
            for slot in (0,1):c.write('SPIRAM',15808+slot,b'\0')
            check('fine-motion overlapping actors removed',False,patched=True)
            if bx>=496:
                # Hero and arrow footprints cross both the world X wrap and
                # physical row199/0 while the guarded camera window is stable.
                for step in range(16):
                    px=(504+step)&511;py=392+step
                    c.put('player_px',px,2);c.put('player_py',py,2)
                    c.put('player_pose',step%24)
                    c.write('SRAM',c.sym['shots'],struct.pack('<HHBB',(px+6)&511,py+6,step&7,6))
                    check('moving hero/shot world and row seam '+str(step),False,patched=True)
                c.write('SRAM',c.sym['shots'],bytes(12));check('seam arrow removed',False,patched=True)
            if level==98 and cy==0:
                for slot in (0,1):
                    for sx,sy in ((2,2),(511,2),(2,7),(0,0),(7,7)):
                        c.write('SRAM',c.sym['shots']+slot*6,struct.pack('<HHBB',sx,sy,slot*4,6))
                        check('negative-edge player shot '+str(slot)+'/'+str(sx)+'/'+str(sy),False,patched=True)
                c.write('SRAM',c.sym['shots'],bytes(12));check('negative-edge player shots removed',False,patched=True)
            if level==9:
                c.put('s240_x',bx,2);c.put('s240_y',by,2)
                c.put('player_px',hx,2);c.put('player_py',hy,2)
                c.put('player_class',0);c.put('player_pose',0)
                check('continuous motion setup',False)
                for step in range(48):
                    c.put('player_px',(hx+((step*3)&7))&511,2)
                    c.put('player_py',hy+((step*5)&7),2);c.put('player_pose',step%24)
                    c.put('s240_x',bx+((step*3)&7),2);c.put('s240_y',by+((step*5)&7),2)
                    c.write('SRAM',c.sym['shots'],struct.pack('<HHBB',(hx+12+step%8)&511,hy+10,step&7,6))
                    check('continuous hero/camera/shot '+str(step),False,verify=step==47)
                    if step%8==7:
                        expected=picture();c.put('nes_cache_prefix',0);c.call('NesCache',[(24,2,1)])
                        check('moving picture survives native LUT borrowing '+str(step),True,verify=False)
                        assert picture()==expected,('Moving picture changed after native LUT borrowing',step)
                c.write('SRAM',c.sym['shots'],bytes(12));check('continuous motion arrow removed',False)
                # Full-path dictionary retention also needs a cold retry on
                # capacity failure, independently of a region draw.
                for reason,hero,pose in (('hash',1,23),('LUT',2,22)):
                    c.put('player_class',hero);c.put('player_pose',pose)
                    c.write('SRAM',hb+4,(512 if reason=='hash' else 0).to_bytes(2,'little'))
                    if reason=='LUT':c.write('SRAM',hb+11,b'\x0c')
                    c.put('s240_x',(get('s240_x',2)+8)&511,2)
                    check('full retained dictionary '+reason+' exhaustion',False,patched=False,reclaimed=True)
            # Old/new edge actors exercise entering/leaving visibility and
            # camera copy switches. Compare each step to an uncached full
            # draw, then repeat a chain without resetting between updates.
            for anchor in ((cx,cy),(248,192)) if level==9 else ((cx,cy),):
                c.write('SPIRAM',15808,bytes(128));c.write('SRAM',c.sym['shots'],bytes(12))
                mx,my=anchor;c.put('s240_x',mx,2);c.put('s240_y',my,2)
                for slot,(dx,dy) in enumerate(((-1,3),(0,3),(30,3),(31,3),(4,-1),(4,0),(4,23),(4,24))):
                    if 0<=(my>>3)+dy<60:
                        actor(slot*8,((mx>>3)+dx)&63,(my>>3)+dy,18+slot%9)
                c.call('FullColorWordWorldRestore');check('coarse edge fixture setup',False)
                moves=((8,0),(8,0),(-8,0),(-8,0),(0,8),(0,-8),(8,8),(-8,-8))
                for verify in (True,False):
                    for step,(dx,dy) in enumerate(moves):
                        ox=get('s240_x',2);mx=(ox+dx)&511;my=get('s240_y',2)+dy
                        c.put('s240_x',mx,2);c.put('s240_y',my,2)
                        switched=(dx==8 and (mx>>3)&31==0) or (dx==-8 and (mx>>3)&31==31)
                        check('coarse edge '+str(anchor)+'/'+str(verify)+'/'+str(step),False,
                              patched=not switched,verify=verify or step==len(moves)-1)
            for step,(mx,my) in enumerate((((cx+8)&511,cy),((cx+16)&511,cy),
                ((cx-8)&511,cy),(503,cy),(511,cy),(0,cy),(8,cy),(cx,cy))):
                retained=(get('s240_x',2)>>3)==(mx>>3) and (get('s240_y',2)>>3)==(my>>3)
                c.put('s240_x',mx,2);c.put('s240_y',my,2)
                check('consecutive camera move '+str(step),retained,verify=step==7)
            c.call('FullColorWordWorldRestore');check('modal rebuild invalidates snapshot',False)
            check('after modal rebuild',True)
    report=dict(passed=True,cases=cases,minimum_stack_guard=c.minimum_guard,cartridge_sha256=cartridge,
                restore_copy_checks=restore_copy_checks,
                normal_sha256=normal,scope='Native game renderer; 256x200 camera window and HUD vs forced full dual-copy pixels')
    assert normal==hashlib.sha256((ROOT/'default/GAUNT128.UZE').read_bytes()).hexdigest()
    (OUT/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
