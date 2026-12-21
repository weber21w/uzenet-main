"""Prove the new snake grove, village field and eastern shore in the SMS ROM."""
from extract_game import outer_routes
from rom_machine import SmsProbe
from check_river_grove_source import place,run


def check():
    outer_routes()
    for name,kinds,hp in [
        ('snake-grove',[41,41,41,41,42,0,0,0],[8,8,8,8,12,0,0,0]),
        ('southern-field',[38,38,38,38,32,0,0,0],[2,2,2,2,6,0,0,0]),
        ('eastern-shore',[38,38,38,39,0,0,0,0],[2,2,2,6,0,0,0,0]),
        ('southern-meadow',[38,38,38,32,0,0,0,0],[2,2,2,6,0,0,0,0])]:
        p=SmsProbe.load(name)
        assert p.mem[0xc040]==0
        assert [p.mem[0xc600+i*48] for i in range(8)]==kinds
        assert [p.mem[0xc618+i*48] for i in range(8)]==hp
        assert p.mem[0xc065]==0x82,(name,p.mem[0xc065])
        layout=bytes(p.mem[0xdc00:0xdca0]);collision=bytes(p.mem[0xd600:0xdb00])
        for _ in range(100):p.write(0xc305,255);p.frame(0)
        assert bytes(p.mem[0xdc00:0xdca0])==layout and bytes(p.mem[0xd600:0xdb00])==collision,(name,'unfinished room load')
    for name,x,y,button,target in [
        ('north-woods',240,56,8,100),('snake-grove',24,56,4,99),
        ('west-out',112,152,2,164),('southern-field',112,24,1,148),
        ('ocean-shore',240,40,8,177),('eastern-shore',24,40,4,176),
        ('southern-field',112,152,2,180),('southern-meadow',112,24,1,164)]:
        p=SmsProbe.load(name);place(p,x,y);run(p,button,40);run(p,0,100)
        assert p.mem[0xc0b9]==target and p.mem[0xc040]==0,(name,target,p.mem[0xc0b9])
    print('PASS SMS outer extensions: eight genuine transitions, complete five/five/four/four encounters, HP and overworld music')


if __name__=='__main__':check()
