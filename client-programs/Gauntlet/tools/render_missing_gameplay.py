"""Native render fixture with explicit SPI asset loading, no bootloader calls.

This checks composition while the new application is still over the BL5
budget. It does NOT certify the real SD loader or produce a playable package.
"""
import json,struct
from emulator_calls import Calls,ROOT
from missing_gameplay_fixture import build
from export_special_art import SOURCE,DESTINATION,SIZE,PALETTES,data

def main():
    out=ROOT/'build/missing-gameplay';report=[]
    with Calls(build(),out/'render',resident_bootloader=False) as c:
        c.call('SpiRamInitGetSize')
        for level,second in ((11,3),(11,0),(99,3)):
            c.put('s240_enabled',0);c.put('s240_busy',1)
            c.call('SetRenderingParameters',[(24,36,1),(22,1,1)])
            blob=(ROOT/f'default/LVL{level:03d}.DAT').read_bytes()
            pack=blob[512:512+108225] if len(blob)!=108225 else blob
            assert len(pack)==108225 and pack[:4]==b'GAU1'
            c.write('SPIRAM',0,pack)
            c.write('SPIRAM',127258,pack[101376:103424])
            c.write('SPIRAM',DESTINATION,data())
            pal=pack[PALETTES+(12+second)*94:PALETTES+(13+second)*94]
            c.write('SPIRAM',126912,pal[:88])
            c.write('SPIRAM',DESTINATION+SIZE,bytes(v for b in pal[88:] for v in (b>>4,b&15)))
            c.write('SPIRAM',106836,pack[99136+0x5b0:99136+0x5c0])
            gui=(ROOT/'default/GUI.DAT').read_bytes()
            c.write('SPIRAM',106852,gui[:256]);c.write('SPIRAM',130690,gui[513:891]);c.write('SPIRAM',119895,gui[891:991])
            c.write('SRAM',c.sym['hero_background'],pal[:32])
            c.write('SRAM',c.sym['hero_colors'],pal[64:80]+bytes((pal[83]|(pal[87]<<4),)))
            heroes=(ROOT/'default/HEROES.DAT').read_bytes()
            for who,hero in enumerate((3,second)):
                record=heroes[16+hero*3204:16+(hero+1)*3204];mapping=pal[80+who*4:84+who*4]
                frames=bytes((mapping[b>>4]<<4)|mapping[b&15] for b in record[4:3076])
                c.write('SPIRAM',120256+who*3072,frames)
                arrows=bytes(v for b in record[3076:] for v in ((mapping[b>>6]<<4)|mapping[(b>>4)&3],(mapping[(b>>2)&3]<<4)|mapping[b&3]))
                c.write('SPIRAM',126400+who*256,arrows)
            c.put('player_class',3);c.write('SRAM',c.sym['other']+28,bytes((second,)))
            c.put('player_count',2 if second==0 else 1);c.put('gauntlet_level',level)
            c.put('player_x',pack[11813]);c.put('player_y',pack[11814]);c.put('player_transition',0)
            c.call('MonstersInit')
            slot=next(s for s in pack[11825:11825+pack[11824]] if pack[96064+s*8+2]);m=pack[96064+slot*8:96072+slot*8]
            c.put('player_px',m[0]*8,2);c.put('player_py',min(440,m[1]*8+56),2);c.call('CameraUpdate',[(24,0,1)])
            c.put('cached_x',255);c.put('cached_y',255);c.put('sprite_count',0);c.put('hud_valid',0)
            c.call('WorldPalette');c.call('Prepare');c.call('PlayerSpritesDraw')
            c.put('s240_busy',0);c.put('s240_enabled',1)
            c.call('SetRenderingParameters',[(24,36,1),(22,192,1)])
            c.call('WaitVsync',[(24,3,1)])
            path=out/f'render-level-{level+1}-second-{second}.bmp';c.api.screenshot(path)
            report.append(dict(level=level+1,second=second,image=str(path),error=c.api.memory('SRAM',c.sym['s240_error'],1)[0]))
    (out/'render.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
if __name__=='__main__':main()
