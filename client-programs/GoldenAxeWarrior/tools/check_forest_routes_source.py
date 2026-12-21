"""Verify the connected clearing, eastern forest and temple approach."""
from extract_game import outer_routes
from rom_machine import SmsProbe
from check_river_grove_source import place,run


def check():
    outer_routes()
    for name,kinds,health in [
        ('forest-clearing',[43,43,41,41,41],[14,14,8,8,8]),
        ('eastern-forest',[58,58,41,41,41],[2,2,8,8,8]),
        ('temple-approach',[45,45,41,41,0],[0,0,8,8,0])]:
        p=SmsProbe.load(name)
        for _ in range(80):p.write(0xc305,255);p.frame(0)
        assert list(p.mem[0xc600:0xc6f0:48])==kinds,(name,list(p.mem[0xc600:0xc6f0:48]))
        assert [p.mem[0xc618+i*48] for i in range(5)]==health
        assert not any(p.mem[0xc6f0:0xc780:48]),('extra monster',name)
    p=SmsProbe.load('forest-clearing');assert bytes(p.mem[0xdc00:0xdca0]).count(3)==105
    routes=[('statue-forest',240,56,8,82),('forest-clearing',24,56,4,81),
            ('forest-clearing',240,56,8,83),('eastern-forest',24,56,4,82),
            ('eastern-forest',152,152,2,99),('north-woods',152,24,1,83),
            ('north-woods',24,64,4,98),('temple-approach',240,64,8,99)]
    for name,x,y,button,target in routes:
        p=SmsProbe.load(name);place(p,x,y);run(p,button,40);run(p,0,100)
        assert p.mem[0xc0b9]==target,(name,x,y,p.mem[0xc0b9])
    p=SmsProbe.load('temple-approach');run(p,0,3)
    assert [(p.mem[0xc613+i*48],p.mem[0xc611+i*48]) for i in range(2)]==[(184,80),(88,80)]
    print('PASS SMS forest/approach: eight genuine transitions, complete five/five/two-monster encounters, 105 ground plots and two temple statues')


if __name__=='__main__':check()
