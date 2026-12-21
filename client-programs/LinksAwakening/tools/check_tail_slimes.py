"""Tail Cave's authored slime encounters through the linked AVR renderer."""
import json
from emulator_test import ROOT
from test_scanout import symbols
from room_pack import read_pack
from room_assets import rgb555
from export_ladx import dac

def check(api,travel,run_to,frames,press,symbol_table=None):
    s=symbol_table if symbol_table is not None else symbols('combat')
    src=ROOT/'default/combat'
    rooms=json.loads((src/'dungeons.json').read_text())['rooms']
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def room(raw):
        r=next(r for r in rooms if r['map']==0 and r['raw_room']==raw)
        travel(r);write('banner_build',[0]);write('live_banner',[0]);write('link_ready',[0]);return r
    result={};r=room(0x13)
    # Freeze AI with exploration, then replace only the player draw call. This
    # checks the real atlas/bank/packed blitter against original OAM ink/colors.
    raw=(ROOT/f'default/dungeons/D00-{r["index"]:02X}.bin').read_bytes()
    p=read_pack((ROOT/'default/rooms/packs/1_13_00_0.RPK').read_bytes())['parts']
    obj=p['sprites_4bpp'];colors=[dac(c) for c in rgb555(p['palettes_rgb555'][64:128])]
    write('entity_count',[0]);write('actors',[48,64,0,6,0,0]);write('attack',[0]);write('cut_time',[0]);frames(3)
    checked=0
    for graphic,tile,palette,flip,centered in ((65,0x56,2,False,True),(66,0x56,2,True,True),(111,0x52,0,False,False),(112,0x54,0,False,False),(113,0x56,0,False,True)):
        ink=[c for b in obj[tile*32:(tile+2)*32] for c in (b>>4,b&15)]
        for offset in range(64):
            x=48+(offset&7);y=64+(offset>>3);run_to('Draw')
            for reg,value in ((24,x),(22,y),(20,graphic)):api.command(f'WRITE_REG R{reg} {value}')
            run_to('opening_prepare_end')
            fb=api.memory('SPIRAM',0x12000+64*80,24*80)
            pal=api.memory('SRAM',s['live_palette'],128)
            for yy in range(64,88):
                for xx in range(48,72):
                    cell=yy//8*20+xx//8;attr=raw[11520+cell]
                    c=(raw[cell*32+yy%8*4+xx%8//2]>>(0 if xx&1 else 4))&15
                    expected=pal[attr*16+c]
                    if x<=xx<x+16 and y<=yy<y+16:
                        sx=xx-x
                        if not centered or 4<=sx<12:
                            source=(11-sx if flip else sx-4) if centered else (sx if sx<8 else 15-sx)
                            c=ink[(yy-y)*8+source]
                            if c:expected=colors[palette*4+c]
                    actual=(fb[(yy-64)*80+xx//2]>>(0 if xx&1 else 4))&15
                    assert pal[attr*16+actual]==expected,('Original slime pixels',graphic,offset,xx,yy)
            checked+=1
    result['original_oam_pixels_and_restoration_all_64_offsets']=checked
    # Actual local simulation, including dormant immunity and emergence.
    room(0x15);press(10);write('physics',[0]*80);write('entity_count',[1]);write('invincible',[255]);write('link_ready',[0])
    write('actors',[64,64,3,6,0,0,80,64,0,1,155,0]);write('attack',[14]);frames(1)
    assert api.memory('SRAM',s['actors']+9,1)==b'\x01','Dormant Zol was sword-killed'
    write('attack',[0]);frames(48)
    assert (api.memory('SRAM',s['actors']+8,1)[0]>>2)&7 in (2,3),'Zol never emerged'
    # Exposed Zols accept both local and trusted remote sword hits.
    for remote in (False,True):
        write('actors',[64,64,3,6,0,0,80,64,16,1,155,16]);write('attack',[0 if remote else 14])
        write('link_peer',[read('world_room'),read('interior'),60,64,70]);write('link_ready',[int(remote)]);write('link_peer_age',[0])
        write('assist_pending',[int(remote)]);write('assist_x',[80]);write('assist_y',[64]);frames(1)
        assert api.memory('SRAM',s['actors']+9,3)==bytes([0,254,16]),('Exposed Zol hit',remote)
    # Gel clings harmlessly, slows movement through the existing handler,
    # then releases. A sword kill uses the ordinary personal poof/drop path.
    room(0x13);press(10);write('physics',[0]*80);write('entity_count',[1]);write('attack',[0])
    write('actors',[64,64,3,6,0,0,64,64,0,1,28,0]);frames(1)
    assert api.memory('SRAM',s['actors']+11,1)[0]>=128 and api.memory('SRAM',s['actors']+3,1)==b'\x06'
    frames(46);assert api.memory('SRAM',s['actors']+11,1)[0]<128
    write('actors',[64,64,3,6,0,0,80,64,0,1,28,0]);write('attack',[14]);frames(1)
    assert api.memory('SRAM',s['actors']+9,3)==bytes([0,254,16])
    result['dormant_immunity_emergence_local_remote_kills_gel_cling_release']=True
    room(0x15);press(10);write('physics',[0]*80);write('entity_count',[4]);write('invincible',[255])
    times=[];peak=0
    for offset in range(64):
        write('actors',[16,16,3,6,0,0]+[v for x,y in ((48,48),(80,48),(48,80),(80,80)) for v in (x+(offset&7),y+(offset>>3),20,1,155,20)])
        write('link_peer',[read('world_room'),read('interior'),128,80,70]);write('link_ready',[1]);write('link_peer_age',[0]);write('attack',[12])
        a=run_to('opening_prepare_begin');b=run_to('opening_prepare_end');times.append(b-a);peak=max(peak,read('live_count'))
        assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
    assert max(times)<212800 and peak<=53,(max(times),peak)
    result['four_hopping_zols_two_players_sword_64_offsets']=dict(worst_cycles=max(times),peak_tiles=peak)
    write('link_ready',[0]);frames(2);return result
