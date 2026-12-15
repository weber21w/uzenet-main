"""Discover compact platform routes with actual AVR physics, then pack next hops."""
from pathlib import Path
import argparse,hashlib,itertools,json,re,shutil,subprocess,tempfile
import cuex_source
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path);args=parser.parse_args()
build=json.loads((root/'official-rom.json').read_text())['build'];out=(args.output or root/f'tests/build/bot-nav{build}-probe').resolve();out.mkdir(parents=True,exist_ok=True)
game=(root/'JumpnBump.c').read_text();body=game.split('const u8 ban_map[',1)[1].split('};',1)[0]
packed=[[int(x,16) for x in re.findall(r'0x([0-9a-f]+)',line)] for line in body.splitlines() if '0x' in line]
terrain=[[((row[c//2]>>(4*(c&1)))&15) for c in range(22)] for row in packed]
assert len(terrain)==17 and all(len(row)==22 for row in terrain)
solid=lambda x,y:0<=x<22 and 0<=y<17 and terrain[y][x] in (1,3,4)
nodes=[]
for y in range(1,16):
    x=0
    while x<22:
        if not solid(x,y) or terrain[y][x]==4 or solid(x,y-1) or terrain[y-1][x]==2:x+=1;continue
        left=x
        while x+1<22 and solid(x+1,y) and terrain[y][x+1]!=4 and not solid(x+1,y-1) and terrain[y-1][x+1]!=2:x+=1
        right=x
        nodes.append({'x':left+right,'y':2*(y-1),'left':2*left,'right':2*right,'surface_row':y})
        x+=1
# One water-surface anchor links the lower left basin to its banks.
nodes.append({'x':7,'y':128|27,'left':2,'right':12,'surface_row':14,'water':True})
adjustments=json.loads((root/'gameplay/jnb_bot_waypoints.json').read_text())
for key,adjustment in adjustments.items():
    idx=int(key);assert 0<=idx<len(nodes) and set(adjustment)<=set(['x','reason'])
    assert 0<=adjustment['x']<=42
    nodes[idx]['x']=adjustment['x']
assert len(nodes)<=31,len(nodes)
(out/'nodes.json').write_text(json.dumps(nodes,indent=2)+'\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
stub=out/'stub';stub.mkdir(exist_ok=True)
shutil.copyfile(root/'tests/stubs/uzebox.h',stub/'uzebox.h')
flags=['-mmcu=atmega644','-Os','-fsigned-char','-ffunction-sections','-fdata-sections','-DJNB_REAL_BUTTONS=1','-DJNB_AUDIO=1','-I'+str(stub),'-I'+str(root)]
elf=out/'probe.elf';blob=out/'probe.bin'
run(['avr-gcc',*flags,'-Wl,--gc-sections',root/'tests/avr_bot_nav_probe.c',*[root/'gameplay'/name for name in ['jnb_core.S','jnb_motion.S','jnb_physics.S','jnb_step.S','jnb_bot.S']],'-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
symbols={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
assert symbols['ban_map']<65536 and symbols['jnb_anim_table']<65536,'Actual flash assets required, no host AVR header stubs'
assert blob.read_bytes()[symbols['ban_map']:symbols['ban_map']+187]==bytes(sum(packed,[]))
native=(root/'tests/avr_core_runner.c').read_text().split('static unsigned read32')[0]
for name in ['nav_phase','nav_go','nav_result','nav_request','nav_reached','nav_ticks']:
    native+=f'#define S_{name.upper()} {symbols[name]&4095}\n'
native+='static const unsigned char nodes[][2]={'+','.join('{'+str(v['x'])+','+str(v['y'])+'}' for v in nodes)+'};\n'
native+=r'''
int main(int argc,char **argv){
 cu_state_cpu_t *c=cu_avr_get_state();memset(c->crom,255,sizeof c->crom);
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fread(c->crom,1,sizeof c->crom,f);fclose(f);
 cu_avr_autofuse(FALSE);cu_avr_reset();unsigned n=sizeof(nodes)/sizeof(nodes[0]),cases=0;
 puts("[");
 for(unsigned step=0;step<80000000;step++){
  cu_avr_run();if(c->sram[S_NAV_RESULT]){puts("]");return c->sram[S_NAV_RESULT]==165?0:1;}
  unsigned phase=c->sram[S_NAV_PHASE];if(!phase)continue;
  if(phase==1){
   if(cases==n*n*2*3)c->sram[S_NAV_REQUEST]=255;
   else{
    unsigned base=cases%(n*n*2),from=base/(n*2),to=(base/2)%n,jump=base&1;
    unsigned char request[8]={nodes[from][0],nodes[from][1],nodes[to][0],nodes[to][1],jump,0,(unsigned char[]){17,93,173}[cases/(n*n*2)],0};
    memcpy(c->sram+S_NAV_REQUEST,request,8);
   }
  }else if(phase==2){
   if(cases)puts(",");
   unsigned base=cases%(n*n*2);
   printf("[%u,%u,%u,%u,%u]",base/(n*2),(base/2)%n,base&1,c->sram[S_NAV_REACHED],c->sram[S_NAV_TICKS]|(c->sram[S_NAV_TICKS+1]<<8));cases++;
  }else return 4;
  c->sram[S_NAV_PHASE]=0;c->sram[S_NAV_GO]=1;
 }
 fputs("route discovery timeout\n",stderr);return 3;
}
'''
(out/'runner.c').write_text(native)
src=cuex_source.select();names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names)
with tempfile.TemporaryDirectory(prefix='jnb-nav-core-') as tmp:
    local=Path(tmp);stub=local/'stub/SDL2';stub.mkdir(parents=True);(stub/'SDL.h').write_text('/* CPU only */\n')
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for name in names:shutil.copyfile(src/name,local/name)
    runner=out/'runner'
    run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),out/'runner.c',*[local/name for name in names],'-o',runner])
    with tempfile.TemporaryDirectory(prefix='jnb-nav-sd-') as sd:
        results=json.loads(run([runner,blob],cwd=sd))
cuex_source.unchanged(src,record)
(out/'edges.json').write_text(json.dumps(results)+'\n')
(out/'provenance.json').write_text(json.dumps({'cuex':record,'terrain_sha256':hashlib.sha256(bytes(sum(terrain,[]))).hexdigest(),'nodes':len(nodes),'cases':len(results)},indent=2)+'\n')
print('Discovered',len(nodes),'anchors;',sum(v[3] for v in results),'reachable directed action probes')
edges={}
groups={}
for a,b,jump,reached,ticks in results:groups.setdefault((a,b,jump),[]).append((reached,ticks))
for (a,b,jump),samples in groups.items():
    ticks=max(v[1] for v in samples)
    if a==b or not all(v[0] for v in samples) or ticks>120:continue
    cost=ticks+4*jump
    if (a,b) not in edges or cost<edges[a,b]['cost']:
        edges[a,b]={'jump':jump,'ticks':ticks,'cost':cost}
n=len(nodes);reach=[{i}|{b for a,b in edges if a==i} for i in range(n)]
for k in range(n):
    for i in range(n):
        if k in reach[i]:reach[i]|=reach[k]
print('Route degrees:',[sum(a==i for a,b in edges) for i in range(n)])
print('Reachable counts:',[len(v) for v in reach])
assert all(len(v)==n for v in reach),'Physics-probed graph must connect every anchor'
def distances(graph):
    d=[[0 if a==b else graph.get((a,b),{}).get('cost',100000) for b in range(n)] for a in range(n)]
    for k in range(n):
        for a in range(n):
            for b in range(n):d[a][b]=min(d[a][b],d[a][k]+d[k][b])
    return d
# Keep at most four verified actions per anchor, preserving full connectivity.
for key in sorted(list(edges),key=lambda k:edges[k]['cost'],reverse=True):
    if sum(a==key[0] for a,b in edges)<=4:continue
    saved=edges.pop(key)
    if any(v>=100000 for row in distances(edges) for v in row):edges[key]=saved
assert max(sum(a==i for a,b in edges) for i in range(n))<=4
d=distances(edges);adj=[]
for a in range(n):
    candidates=sorted((b for x,b in edges if x==a),key=lambda b:(edges[a,b]['cost'],b))
    candidates+=[31]*(4-len(candidates))
    def variants(order):
        count=0
        for b in range(n):
            options=[i for i,c in enumerate(order) if c!=31 and d[c][b]<d[a][b]]
            if not options:continue
            p=min(options,key=lambda i:edges[a,order[i]]['cost']+d[order[i]][b])
            c=order[(p+1)&3]
            count+=c!=31 and d[c][b]<d[a][b]
        return count
    adj.append(list(max(itertools.permutations(candidates),key=variants)))
routes=[];alternates=0
for a in range(n):
    for b in range(n):
        possible=[i for i,c in enumerate(adj[a]) if c!=31 and d[c][b]<d[a][b]]
        possible.sort(key=lambda i:edges[a,adj[a][i]]['cost']+d[adj[a][i]][b])
        primary=possible[0] if possible else 0
        candidate=adj[a][(primary+1)&3]
        alternate=bool(possible and candidate!=31 and d[candidate][b]<d[a][b])
        alternates+=alternate
        routes.append(primary|(int(alternate)<<2))
policy=json.loads((root/'gameplay/jnb_bot_route_policy.json').read_text())
num=policy['alternate_cost_numerator'];den=policy['alternate_cost_denominator']
assert isinstance(num,int) and isinstance(den,int) and num>=den>0
# Bound every mixture of primary/alternate actions, not just the next edge.
# Both choices decrease shortest-distance potential, so successors are ready
# when processing anchors in increasing distance to this goal.
for goal in range(n):
    worst=[0]*n
    for a in sorted(range(n),key=lambda a:d[a][goal]):
        if a==goal:continue
        value=routes[a*n+goal];p=adj[a][value&3]
        cost=edges[a,p]['cost']+worst[p]
        if value&4:
            c=adj[a][((value&3)+1)&3]
            alternate_cost=edges[a,c]['cost']+worst[c]
            if alternate_cost*den>num*d[a][goal]:routes[a*n+goal]&=3
            else:cost=max(cost,alternate_cost)
        assert cost*den<=num*d[a][goal]
        worst[a]=cost
alternates=sum(bool(value&4) for value in routes)
for goal in range(n):
    for start in range(n):
        for alt in (0,1):
            at=start
            for steps in range(n):
                if at==goal:break
                value=routes[at*n+goal];option=((value&3)+(alt and bool(value&4)))&3
                at=adj[at][option]
            assert at==goal,'Route cycle/unreachable anchor'
encoded=[0]*((len(routes)*3+7)//8+1) # extra byte makes every two-byte flash read in-bounds
for i,value in enumerate(routes):
    bit=i*3;encoded[bit//8]|=(value<<(bit&7))&255
    encoded[bit//8+1]|=value>>(8-(bit&7))
edge_bytes=[255 if b==31 else b|(edges[a,b]['jump']<<7) for a in range(n) for b in adj[a]]
points=[v for node in nodes for v in (node['x'],node['y'])]
inc='/* Generated by tools/build_bot_routes.py; actual AVR-physics-probed directed actions. */\n'
inc+=f'#define JNB_NAV_COUNT {n}\n.section .progmem.data.jnb_bot_routes,"a",@progbits\n'
for name,values in [('jnb_nav_points',points),('jnb_nav_edges',edge_bytes),('jnb_nav_routes',encoded)]:
    inc+=f'.global {name}\n.type {name},@object\n{name}:\n'
    for i in range(0,len(values),16):inc+=' .byte '+','.join(map(str,values[i:i+16]))+'\n'
    inc+=f'.size {name},.-{name}\n'
(root/'gameplay/jnb_bot_routes.inc').write_text(inc)
(root/'gameplay/jnb_bot_routes.h').write_text(f'''/* Generated route layout, shared with the scalar policy oracle. */
#define JNB_NAV_COUNT {n}
extern const unsigned char jnb_nav_points[JNB_NAV_COUNT][2] PROGMEM;
extern const unsigned char jnb_nav_edges[JNB_NAV_COUNT][4] PROGMEM;
extern const unsigned char jnb_nav_routes[{len(encoded)}] PROGMEM;
''')
graph={'nodes':nodes,'adjacency':adj,'edges':[dict(source=a,target=b,**v) for (a,b),v in edges.items()],
    'routes':routes,'alternate_routes':alternates,'data_bytes':len(points)+len(edge_bytes)+len(encoded)}
(out/'graph.json').write_text(json.dumps(graph,indent=2)+'\n')
graph.update(probe_cases=len(results),probe_hold_seeds=[17,93,173],maximum_edge_ticks=120,anchor_adjustments=adjustments,alternate_cost_policy=policy,
    terrain_sha256=hashlib.sha256(bytes(sum(terrain,[]))).hexdigest(),cuex=record,
    generator_inputs_sha256={name:hashlib.sha256((root/name).read_bytes()).hexdigest() for name in [
        'tests/avr_bot_nav_probe.c','gameplay/jnb_core.S','gameplay/jnb_motion.S','gameplay/jnb_physics.S','gameplay/jnb_step.S',
        'tools/build_bot_routes.py','gameplay/jnb_bot_waypoints.json','gameplay/jnb_bot_route_policy.json']},
    generated_sha256={name:hashlib.sha256((root/name).read_bytes()).hexdigest() for name in ['gameplay/jnb_bot_routes.inc','gameplay/jnb_bot_routes.h']})
(root/'gameplay/BOT_ROUTES_BASELINE.json').write_text(json.dumps(graph,indent=2)+'\n')
print('Packed',n,'nodes,',len(edges),'directed edges,',alternates,'alternate route choices;',len(points)+len(edge_bytes)+len(encoded),'flash bytes')
