"""Replay mountain/road entries in the original ROM, including return gates."""
from extract_game import outer_routes
from rom_machine import SmsProbe
from check_river_grove_source import place,run


def check():
    outer_routes()
    for source,x,y,button,target in [
        ('northern-grove',112,24,1,85),('mountain-foot',112,152,2,101),
        ('southern-meadow',240,56,8,181),('southern-road',24,56,4,180),
        ('southern-road',240,56,8,182),('southern-crossroads',24,56,4,181),
        ('southern-road',112,152,2,197),('southern-lowlands',112,24,1,181),
        ('southern-crossroads',112,152,2,198),('southern-copse',112,24,1,182),
        ('southern-crossroads',240,56,8,183),('eastern-road',24,56,4,182)]:
        p=SmsProbe.load(source);place(p,x,y);run(p,button,40);run(p,0,100)
        assert p.mem[0xc0b9]==target and p.mem[0xc040]==0,(source,target,p.mem[0xc0b9])
    for name,kinds,hp in [
        ('mountain-foot',[0]*8,[0]*8),
        ('southern-road',[38,38,32,32,32,0,0,0],[2,2,6,6,6,0,0,0]),
        ('southern-crossroads',[32,32,32,38,38,39,0,0],[6,6,6,2,2,6,0,0]),
        ('southern-lowlands',[38,38,39,0,0,0,0,0],[2,2,6,0,0,0,0,0]),
        ('southern-copse',[32,32,38,38,38,0,0,0],[6,6,2,2,2,0,0,0]),
        ('eastern-road',[32,38,38,38,0,0,0,0],[6,2,2,2,0,0,0,0])]:
        p=SmsProbe.load(name)
        assert list(p.mem[0xc600:0xc780:48])==kinds
        assert list(p.mem[0xc618:0xc798:48])==hp
        assert p.mem[0xc065]==(0x84 if name=='mountain-foot' else 0x82),(name,p.mem[0xc065])
        original=bytes(p.mem[0xd600:0xdca0]);run(p,0,100)
        assert bytes(p.mem[0xd600:0xdca0])==original,(name,'unfinished map')
    p=SmsProbe.load('mountain-foot')
    for f in range(220):p.frame(1 if f<60 else 0)
    assert p.mem[0xc0b9]==1 and p.mem[0xc040]==1 and p.mem[0xc065]==0x87
    # Background NPCs animate by swapping metatiles; their solid flags stay fixed.
    original=bytes(v&0xa0 for v in p.mem[0xd601:0xdb00:2]);run(p,0,100)
    assert bytes(v&0xa0 for v in p.mem[0xd601:0xdb00:2])==original
    place(p,136,152);run(p,2,10);run(p,0,100)
    assert (p.mem[0xc0b9],p.mem[0xc040],p.mem[0xc313],p.mem[0xc311])==(85,0,104,80)
    for coins in (19,20):
        p=SmsProbe.load('north-house');place(p,216,88)
        p.write(0xc0dd,coins);p.write(0xc318,5);p.write(0xc0db,2)
        for f in range(120):p.frame(1 if f<25 else 0)
        for f in range(500):p.frame(32 if f<3 else 0)
        assert (p.mem[0xc0dd],p.mem[0xc318],p.mem[0xc0db])==((19,5,2) if coins==19 else (0,24,2))
    for menu,cost,field in ((0,100,0xc0e8),(1,60,0xc0de),(2,160,0xc0e2)):
        p=SmsProbe.load('north-house');place(p,152,88);p.write(0xc0dd,200)
        for f in range(100):p.frame(1 if f<25 else 0)
        for _ in range(menu):
            for f in range(10):p.frame(2 if f<2 else 0)
        for f in range(500):p.frame(32 if f<3 else 0)
        assert p.mem[0xc0dd]==200-cost and p.mem[field]==1
    p=SmsProbe.load('north-house');place(p,152,88)
    p.write(0xc0dd,200);p.write(0xc0e8,1)
    for f in range(100):p.frame(1 if f<25 else 0)
    for f in range(500):p.frame(32 if f<3 else 0)
    assert p.mem[0xc0dd]==200 and p.mem[0xc0e8]==1
    for name,hp in [('west-field',5),('west-field',24),('north-house',5)]:
        p=SmsProbe.load(name)
        for a,v in ((0xc318,hp),(0xc0db,2),(0xc0e8,1),(0xc0df,8)):p.write(a,v)
        for f in range(180):p.frame(32 if f<3 else 0)
        assert (p.mem[0xc318],p.mem[0xc0db],p.mem[0xc0e8])==(24,2,int(hp==24))
    print('PASS SMS north house: on-foot entry/return, 20-horn inn, three prices, apple restores life only and is retained at full life')
    print('PASS SMS mountain/road: twelve genuine gates, stable maps, all six complete encounters, HP and music')


if __name__=='__main__':check()
