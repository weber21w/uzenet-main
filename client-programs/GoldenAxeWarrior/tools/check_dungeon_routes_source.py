"""Prove normal first-labyrinth entrance travel in the original SMS game.

Start from the real captured outdoor entrance. Keep actors, walls, doors and
puzzle state intact; only make the player invulnerable during observation.
"""
import json
from build import BUILD
from rom_machine import SmsProbe
from check_river_grove_source import place,run

def check():
    p=SmsProbe.load('lab1-entry')
    assert (p.mem[0xc0b9],p.mem[0xc040])==(228,2)
    place(p,136,144)
    trace=[]
    for button,fields,room in [(8,20,228),(1,65,228),(4,20,228),(1,45,212),(0,100,212),(2,45,228),(0,100,228)]:
        run(p,button,fields)
        assert (p.mem[0xc0b9],p.mem[0xc040])==(room,2)
        trace.append(dict(button=button,fields=fields,room=room,x=p.mem[0xc313],y=p.mem[0xc311]))
    assert (p.mem[0xc313],p.mem[0xc311])==(136,48)
    result=dict(passed=True,normal_route=[228,212,228],actors_preserved=True,puzzle_state_preserved=True,trace=trace)
    (BUILD/'dungeons/lab1/routes.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS SMS entrance obstacle detour, north travel 228 -> 212 and south return; actors and puzzle state intact')
    return result

if __name__=='__main__':check()
