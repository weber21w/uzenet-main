"""Original ROM landing positions and fractional ledge-drop trajectories."""
import json
from pathlib import Path
from compile_rooms import load
from room_pack import read_pack
from ladx_rooms import physics_table
ROOT=Path(__file__).resolve().parents[1]


def references():
    rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
    world=json.loads((ROOT/'default/world/manifest.json').read_text())
    slots={s['index']:world['rooms'][s['record']] for s in world['slots'] if s['group']=='overworld'}
    result=[];flags=physics_table()
    for room in range(256):
        data=(ROOT/f'default/combat/R{room:02X}.DAT').read_bytes()
        physical=read_pack((ROOT/f'default/rooms/packs/0_{room:02X}_00_0.RPK').read_bytes())['parts']['physical']
        source_ledges=[i for i,obj in enumerate(physical) if flags[obj]==16]
        assert source_ledges==[i for i,f in enumerate(data[11880:11960]) if f==16],('Exported ledges',room)
        for cell in source_ledges:
            x=cell%10*16;y=cell//10*16-16
            if y<0:raise AssertionError(('Ledge without northern approach',room,cell))
            g=load(rom,slots[room],0,room,0,0,equipped=False)['g']
            # The collision routine scans the 16-row room-object buffer. Give
            # its lower half the actual neighboring room, before normalization.
            if room<240:
                below=read_pack((ROOT/f'default/rooms/packs/0_{room+16:02X}_00_0.RPK').read_bytes())['parts']['physical']
                for row in range(8):
                    for col in range(10):
                        at=0x711+(row+8)*16+col;v=below[row*10+col]
                        g.mem[0xd000+at]=v;g.wram[2][at]=v
            for address,value in {0xdbaf:2,0xff98:x+8,0xff99:y+16,0xff9e:3,0xff9f:x+8,0xff9a:0,0xff9b:0,0xffa0:y+16,0xffa2:0,0xffa3:0,
                                  0xffdc:8,0xc11c:0,0xc5a8:0,0xc149:0,0xfff2:0,0xffcb:0,
                                  0xffcc:0,0xc146:0,0xff9c:0,0xc1c4:0}.items():g.write(address,value)
            g.call(0x719c,2);g.call(0x4960,2)
            target_y=g.read(0xff99)-16;target_room=room
            if target_y>112:target_room+=16;target_y-=128
            initial_x=g.read(0xff98)-8
            heights=[g.read(0xffa2)]
            for _ in range(100):
                if not heights[-1]:break
                g.write(0xff9f,g.read(0xff98));g.write(0xffa0,g.read(0xff99))
                g.call(0x4960,2);heights.append(g.read(0xffa2))
            else:raise AssertionError(('Original ledge did not land',room,cell))
            result.append(dict(room=room,cell=cell,x=x,y=y,target_room=target_room,
                               target_x=initial_x,target_y=target_y,final_x=g.read(0xff98)-8,heights=heights))
    return result

if __name__=='__main__':
    for r in references():print(hex(r['room']),r['cell'],hex(r['target_room']),r['target_y'],r['heights'][0],len(r['heights']))
