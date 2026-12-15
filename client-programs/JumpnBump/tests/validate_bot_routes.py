"""Check linked route data, physics provenance, alternate progress and table bounds."""
from pathlib import Path
import hashlib,json,re,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1];elf=Path(sys.argv[1])
data=json.loads((root/'gameplay/BOT_ROUTES_BASELINE.json').read_text());nodes=data['nodes'];n=len(nodes)
assert n==28 and data['probe_cases']==4704 and data['data_bytes']==463
for group in ['generator_inputs_sha256','generated_sha256']:
    for name,digest in data[group].items():assert hashlib.sha256((root/name).read_bytes()).hexdigest()==digest,name
for name in ['gameplay/jnb_bot_nav.S','gameplay/jnb_bot_routes.inc','gameplay/jnb_bot_routes.h']:
    assert re.search(r'#define JNB_NAV_COUNT\s+28\b',(root/name).read_text()),name
symbols={}
for line in subprocess.check_output(['avr-nm','-S',elf],text=True).splitlines():
    parts=line.split()
    if len(parts)==4:symbols[parts[3]]=(int(parts[0],16),int(parts[1],16))
with tempfile.TemporaryDirectory(prefix='jnb-nav-linked-') as tmp:
    blob=Path(tmp)/'game.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',elf,blob],check=True);flash=blob.read_bytes()
def array(name,length):
    at,size=symbols[name];assert size==length and at+size<61440,name
    return flash[at:at+size]
points=array('jnb_nav_points',56);adj=array('jnb_nav_edges',112);routes=array('jnb_nav_routes',295)
assert points==bytes(v for node in nodes for v in [node['x'],node['y']])
assert {x&1 for x in points[::2]}=={0,1},'Nearest search needs mixed X parity to initialize its best ID'
def instructions(start,stop):
    dump=subprocess.check_output(['avr-objdump','-d',f'--start-address={start}',f'--stop-address={stop}',elf],text=True)
    return [m.group(1) for line in dump.splitlines() if (m:=re.match(r'^\s*[0-9a-f]+:\s+(?:[0-9a-f]{2}\s+)+([a-z]+)\b',line))]
start,size=symbols['JnbBotDecide'];end,extent=symbols['JnbBotNearest']
assert start+size<=end
ops=instructions(start,end+extent)
assert ops.count('clt')==ops.count('set')==1 and 'bst' not in ops,'Fresh-plan T flag is overwritten'
start,size=symbols['JnbBotRandom']
assert not {'clt','set','bst'}&set(instructions(start,start+size)),'Random helper must retain T'
edges={(e['source'],e['target']):e for e in data['edges']}
for a in range(n):
    for slot,b in enumerate(data['adjacency'][a]):
        assert adj[a*4+slot]==(255 if b==31 else b|(edges[a,b]['jump']<<7))
for a in range(n):
    for b in range(n):
        bit=(a*n+b)*3;value=(int.from_bytes(routes[bit//8:bit//8+2],'little')>>(bit&7))&7
        assert value==data['routes'][a*n+b]
        for alternate in (0,1):
            at=a
            for _ in range(n):
                if at==b:break
                bit=(at*n+b)*3;v=(int.from_bytes(routes[bit//8:bit//8+2],'little')>>(bit&7))&7
                choice=((v&3)+(alternate and bool(v&4)))&3;at=adj[at*4+choice]&31
                assert at<n
            assert at==b,'Route cycle'
at,size=symbols['ban_map'];assert at<65536 and size==187
terrain=[(value>>(4*(x&1)))&15 for y in range(17) for x in range(22) for value in [flash[at+y*11+x//2]]]
assert hashlib.sha256(bytes(terrain)).hexdigest()==data['terrain_sha256']
policy=json.loads((root/'gameplay/jnb_bot_route_policy.json').read_text())
assert data['alternate_cost_policy']==policy
num,den=policy['alternate_cost_numerator'],policy['alternate_cost_denominator']
assert num>=den>0
distance=[[0 if a==b else edges.get((a,b),{}).get('cost',100000) for b in range(n)] for a in range(n)]
for k in range(n):
    for a in range(n):
        for b in range(n):distance[a][b]=min(distance[a][b],distance[a][k]+distance[k][b])
for goal in range(n):
    worst=[0]*n
    for a in sorted(range(n),key=lambda a:distance[a][goal]):
        if a==goal:continue
        bit=(a*n+goal)*3
        value=(int.from_bytes(routes[bit//8:bit//8+2],'little')>>(bit&7))&7
        costs=[]
        for slot in [value&3]+([((value&3)+1)&3] if value&4 else []):
            target=adj[a*4+slot]&31
            assert target<n and distance[target][goal]<distance[a][goal]
            costs.append(edges[a,target]['cost']+worst[target])
        worst[a]=max(costs)
        assert worst[a]*den<=num*distance[a][goal],(a,goal,'Mixed-choice route exceeds cost limit')
print(f'PASS linked bot routes: {n} anchors, {len(edges)} verified connections, {data["alternate_routes"]} alternate choices; 463 flash bytes')
print(f'PASS mixed-choice route cost bound: all {n*n} pairs <= {num}/{den} shortest estimated cost')
