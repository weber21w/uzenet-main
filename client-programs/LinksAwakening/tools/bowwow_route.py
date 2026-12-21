"""Walk from the rescue cave to Bottle Grotto using normal controller input."""
from collections import deque
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def check(api,s,tick):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    def stand(p,x,y):
        return 0<=x<=144 and 0<=y<=112 and all(p[(v//16)*10+u//16] in (0,2,3,5,6,9,10) for u,v in ((x+3,y+8),(x+12,y+8),(x+3,y+15),(x+12,y+15)))
    route=(0x35,0x34,0x33,0x32,0x22,0x23,0x24);eaten=0;steps=0
    assert read('world_room')==bytes([0x35]) and read('interior')==b'\0'
    assert read('actors',2)==bytes([96,64]),('Rescue cave return coordinates',list(read('actors',6)))
    def plants():
        raw=read('actors',42)
        return [raw[(i+1)*6:(i+2)*6] for i in range(read('entity_count')[0]) if raw[(i+1)*6+4] in (124,126)]
    def wait_for_bow():
        nonlocal eaten
        a=read('actors',6)
        nearby=[(e[0],e[1]) for e in plants() if e[3] and abs(a[0]-e[0])<48 and abs(a[1]-e[1])<48]
        if not nearby:return
        for _ in range(300):
            tick(1)
            assert read('actors',4)[3]>0,'Player died on the normal swamp route'
            alive={(e[0],e[1]) for e in plants() if e[3]}
            if not any(p in alive for p in nearby) and read('bow_actor',6)[5]==0:
                eaten+=len(nearby);return
        raise AssertionError(('Bow-Wow stalled on normal route',list(a),nearby,list(read('bow_actor',6))))
    from normal_route import world_plan,room_plan
    crossings=0;jumps=0
    def step(mask=0):
        nonlocal steps
        tick(mask);steps+=1
        assert read('actors',4)[3]>0,('Player died on controller route',list(read('world_room')),list(read('actors',6)))
    def settled():
        for _ in range(100):
            if read('scroll_state')==b'\0':return
            step()
        raise AssertionError('Room scroll stalled')
    def defend():
        a=read('actors',6);raw=read('actors',42)
        enemies=[(i,raw[(i+1)*6:(i+2)*6]) for i in range(read('entity_count')[0])]
        enemies=[(i,e) for i,e in enemies if e[3] and e[4] in (9,11,13,14,18,25,27,28,122,155,198,204) and abs(a[0]-e[0])<25 and abs(a[1]-e[1])<25]
        if not enemies:return False
        i,e=min(enemies,key=lambda v:abs(a[0]-v[1][0])+abs(a[1]-v[1][1]))
        dx=e[0]-a[0];dy=e[1]-a[1]
        button=(128 if dx>0 else 64) if abs(dx)>abs(dy) else (32 if dy>0 else 16)
        step(button|1);step() # Face the enemy and release shield before A.
        for k in range(22):step(256 if k==0 else 0)
        return True
    def execute(path,world=False):
        nonlocal crossings,jumps
        for old,dest,button,n,jump in path:
            current=(read('world_room')[0],*read('actors',2)) if world else tuple(read('actors',2))
            if current!=old:return False
            if defend():return False
            wait_for_bow()
            if jump:
                step(button|257);jumps+=1
                for _ in range(n-1):step(button|1)
                step(1) # Release A before the next flight.
            else:
                for _ in range(n):step(button|1)
            if world and old[0]!=dest[0]:
                crossings+=1;settled();print('Controller route room',hex(read('world_room')[0]),'hp',read('actors',4)[3],flush=True)
            now=(read('world_room')[0],*read('actors',2)) if world else tuple(read('actors',2))
            if now!=dest:
                print('Controller route replanning',old,dest,now,'jump',jump,'hp',read('actors',4)[3],flush=True)
                return False
        return True
    def world_walk(goal):
        for _ in range(80):
            a=(read('world_room')[0],*read('actors',2))
            if a==goal:return
            if execute(world_plan(a,goal),True):return
        raise AssertionError(('World controller route stalled',goal,list(read('actors',6))))
    def cave_walk(goals,jump=True):
        for _ in range(80):
            a=tuple(read('actors',2))
            if a in goals:return
            if execute(room_plan(read('physics',80),a,goals,jumps=jump)):return
        raise AssertionError(('Cave controller route stalled',list(read('world_room')),list(read('actors',6))))
    world_walk((0x62,112,56))
    for _ in range(40):
        if read('interior')==bytes([251]):break
        step(17)
    assert read('interior')==bytes([251]) and read('world_room')==b'\2'
    print('Controller route reached original forest cave from rescue',steps,'fields',flush=True)
    cave_walk({(64,1)});step(17);settled()
    assert read('world_room')==b'\1',('BD north exit',list(read('actors',6)))
    cave_walk({(1,40)});step(65);settled()
    assert read('world_room')==b'\0',('AC west exit',list(read('actors',6)))
    # The western chamber's normal route pushes these two original stones
    # downward once. The pots gate the optional heart piece until Bracelet.
    for cell,target,approach in ((48,58,(128,48)),(57,67,(112,64))):
        cave_walk({approach},False)
        for _ in range(40):
            if read('physics',80)[cell]==0:break
            step(33)
        assert read('physics',80)[cell]==0 and read('physics',80)[target]==0x60,('Forest route boulder',cell,target,list(read('actors',6)))
    cave_walk({(72,103)},False)
    for _ in range(40):
        if read('interior')==b'\0':break
        step(33)
    assert read('world_room')==bytes([0x50]) and read('interior')==b'\0'
    print('Controller forest puzzle route exited to world 50',steps,'fields',flush=True)
    # Walk clear of the doorway before normalizing the original y=34 spawn.
    # Up at this threshold correctly re-enters the cave.
    for _ in range(6):step(33)
    world_walk((0x24,48,24));wait_for_bow()
    # Visit the remaining flowers through their ordinary walking approaches.
    # The entrance corridor itself already requires its blocking plants gone.
    from bottle_handoff import cross
    entry_handoff=cross(api,s,True)
    assert read('interior')==bytes([241]) and read('world_room')==bytes([22])
    assert api.memory('SPIRAM',0x10f56,3)==bytes([3,0,0])
    from bottle_route import check as bottle_route
    bottle=bottle_route(api,s,tick)
    print('Normal rescue-to-Bottle-Grotto walk passed',steps,'steps,',eaten,'plants, health',read('actors',4)[3],flush=True)
    # Exit using ordinary Down input; no room selector or player relocation.
    exit_handoff=cross(api,s,False)
    assert read('world_room')==bytes([0x24]) and read('interior')==b'\0'
    return dict(bottle_grotto_torch_gate=bottle,bottle_entry_handoff=entry_handoff,bottle_exit_handoff=exit_handoff,native_room_crossings=crossings,feather_jumps=jumps,original_forest_puzzle_route=True,controller_steps=steps,plants_eaten_on_route=eaten,
                native_bottle_grotto_entry_and_backout=True,health_preserved_above_zero=True)
