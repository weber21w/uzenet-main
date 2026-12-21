"""Compare every native original spawn against all eight source actor slots."""
from ast import literal_eval
import re
from extract_game import ROOMS, BUILD
from rom_machine import SmsProbe


def check():
    data=(BUILD/'game_assets.h').read_text()
    body=re.search(r'world_spawns\[\]\[7\]\[3\].*?=(\{.*?\});',data)[1]
    native=literal_eval(body.replace('{','[').replace('}',']'))
    hp={0:0,32:6,33:10,35:2,36:4,38:2,39:6,41:8,42:12,43:14,44:6,46:12,51:6,58:2}
    count=0
    for room,name in enumerate(ROOMS):
        p=SmsProbe.load(name)
        actors=[(p.mem[0xc600+i*48],p.mem[0xc618+i*48]) for i in range(8)]
        if room in (25,28):
            assert [t for t,h in actors[:2]]==[45,45]
            actors=actors[3 if room==25 else 2:]
        assert not any(t for t,h in actors[7:]),(name,'eighth monster')
        actors=(actors+[(0,0)]*7)[:7]
        actual=[(t,hp[t]) for x,y,t in native[room]]
        assert actors==actual,(name,actors,actual)
        count+=sum(bool(t) for t,h in actors)
    assert count==161,count
    print('PASS all 161 original spawns in 42 rooms: complete actor lists/HP, sixth west-road slime, sixth graveyard snake and sixth/seventh clearing slimes')


if __name__=='__main__':check()
