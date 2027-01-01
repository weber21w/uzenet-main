"""Linked creation fractional-Y selection and shared bomb/grenade arithmetic."""
import hashlib,json,struct
from avr_spi_address import read_address
from check_cyrax_rules_avr import cpu,rom,uze,sym,OUT,bank,base,put

meta=json.loads((OUT/'bomb.json').read_text())
grenade=json.loads((OUT/'grenade.json').read_text())
cpu.breakpoints={sym['AudioHit']}


def invoke(name,p=0):
    pc=sym[name]
    for _ in range(128):
        cpu.run(pc,sym['Read'])
        if cpu.pc==sym['AudioHit']:
            # Audio event timing is exercised by the full emulator cases;
            # this arithmetic model has only the resident gameplay bank.
            cpu.pop();cpu.pop();pc=cpu.calls.pop();continue
        if cpu.pc!=sym['Read']:return
        address=read_address(cpu,sym);dst=cpu.word(20);n=cpu.word(18)
        assert 0<n<=32 and address+n<=len(bank),('invalid native path read',address,n)
        cpu.mem[dst:dst+n]=bank[address:address+n];cpu.pop();cpu.pop();pc=cpu.calls.pop()
    raise AssertionError('native path call did not return')


fractions=sorted({0,65535,*[n+d for n in meta['fraction_thresholds'] for d in (-1,0,1) if 0<=n+d<65536]})
created=0
for p in (0,1):
 for mirror in (False,True):
  for full in (False,True):
   for fraction in fractions:
    base(p,mirror);put('mk_action',p,11);put('mk_strike_kind',p,14 if full else 13);put('mk_action_tick',p,8)
    put('mk_cast_x',p,200,2);put('mk_cast_y',p,-87,2);put('mk_cast_fraction',p,63001,2);put('mk_jump_fraction',p,fraction,2);put('attack_facing',p,int(mirror))
    cpu.r[24]=p;cpu.r[22]=0;invoke('MechanicsStep')
    b=struct.unpack_from('<hhHHBBB',cpu.mem,sym['mk_bomb'])
    path=max(i for i,t in enumerate(meta['fraction_thresholds']) if fraction>=t)
    # Cast's native SLADD matches the owner at the release tick, retaining
    # its own full root rather than our older fake forming-root fixture.
    assert b==(48,-87,0,64<<(3 if full else 2),1,int(mirror)|(p<<1),path),(p,mirror,full,fraction,b,path)
    created+=1

rows=[]
for index,path in enumerate(meta['paths']):
 rows.extend((index*meta['fields']+age,dy,flags,index,age) for age,(dy,flags) in enumerate(path))
offset=(grenade['path']-meta['path'])//2
for high,path in enumerate(grenade['paths']):
 rows.extend((offset+high*grenade['rows']+age,dy,flags,-1-high,age) for age,(dy,flags) in enumerate(path))
paths=0
for n,dy,flags,path,age in rows:
    p=age&1;face=(age>>1)&1;base(p,False)
    fraction=(0,65535,12345,63001)[age%4]
    speed=grenade['speed'] if path<0 else ((243 if age&4 else 1)<<16)>>(6 if age&8 else 5)
    x=-1000 if face else 1000;y=-87
    cpu.mem[0x1100:0x1106]=struct.pack('<hhH',x,y,fraction)
    cpu.r[24]=p;cpu.setword(22,n);cpu.setword(20,0x1100);cpu.setword(18,0x1102);cpu.setword(16,0x1104)
    cpu.r[12:16]=speed.to_bytes(4,'little');cpu.r[10]=face;invoke('PathStep')
    q=fraction
    if flags&3<3:q+=(-1 if face else 1)*(speed>>(flags&3))
    expected=(x+(q>>16),y+dy,q&65535)
    actual=struct.unpack_from('<hhH',cpu.mem,0x1100)
    assert actual==expected,(path,age,p,face,fraction,speed,actual,expected)
    paths+=1

report=dict(passed=True,uze_sha256=hashlib.sha256(uze).hexdigest(),creation_cases=created,path_cases=paths,
    fraction_boundary_values=len(fractions),fraction_paths=len(meta['paths']),
    authority='MKZAP bomb3/rbomb4/bomb_gravity/get_bomb_vel; MKANI full16.16 match_ani_points; supplied MK3 grenade paths')
(OUT/'bomb-paths-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(report)
