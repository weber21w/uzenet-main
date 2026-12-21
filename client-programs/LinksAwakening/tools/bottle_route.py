"""Controller-only Bottle Grotto entrance, two-torch gate and return route."""
from normal_route import room_plan

def check(api,s,tick):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    assert read('interior')==bytes([241]) and read('world_room')==bytes([22])
    initial_health=read('actors',4)[3];powder=api.memory('SPIRAM',0x19055,1)[0];steps=0
    assert 2<=powder<128,('Bottle route needs earned Magic Powder',powder)
    def step(mask=0):
        nonlocal steps
        tick(mask);steps+=1
        assert read('actors',4)[3]>0,'Player died on Bottle torch route'
    def walk(goal):
        for _ in range(12):
            a=tuple(read('actors',2))
            if a==goal:return
            for old,dest,mask,n,jump in room_plan(read('physics',80),a,{goal},jumps=False):
                step(mask|1)
                if tuple(read('actors',2))!=dest:break
        raise AssertionError(('Bottle controller path stalled',goal,list(read('actors',6))))
    def edge(mask,room):
        for _ in range(180):
            if read('world_room')==bytes([room]):return
            step(mask|1)
        raise AssertionError(('Bottle doorway blocked',room,list(read('actors',6))))
    # Walk around the genuine central entrance pedestal and through the stairs.
    walk((48,16));walk((72,16));edge(16,17)
    assert read('interior')==bytes([241])
    for x,lit in ((64,1),(80,3)):
        walk((x,64));step(17);step();step(512)
        for _ in range(44):step()
        assert read('bottle_lit')==bytes([lit]),('Bottle controller torch',x,list(read('actors',6)))
    assert read('bottle_gate')==b'\2' and list(read('physics',80)[39:50:10])==[0x7e,0x7f]
    assert api.memory('SPIRAM',0x19055,1)==bytes([powder-2])
    walk((136,48));edge(128,18)
    # Come back through the opened passage, then the ordinary south staircase.
    edge(64,17);walk((72,111));edge(32,22)
    walk((48,16));walk((48,48));walk((72,103))
    print('Controller-only Bottle torch gate and return passed',steps,'steps, health',read('actors',4)[3],flush=True)
    return dict(passed=True,controller_steps=steps,earned_powder_used=2,source_torch_shutter_and_right_room=True,native_return_to_entrance=True,health_before=initial_health,health_after=read('actors',4)[3])
