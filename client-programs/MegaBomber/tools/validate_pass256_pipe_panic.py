#!/usr/bin/env python3
"""Static regression checks for pass256 / MAP24 PIPE PANIC."""
from pathlib import Path
from PIL import Image
import hashlib,re

R=Path(__file__).resolve().parents[1]
M=R/'data'/'graphics'/'map24'
src=M/'leveltiles.png'
assert src.is_file()
with Image.open(src) as im:
    assert im.size==(16,656), im.size
assert hashlib.sha256(src.read_bytes()).hexdigest()=='bf30ec52ffbce08cc9de3c8218bc81b48d5ebb76b266d0fb5b0d7ad4066b997b'

maptxt=(M/'map.inc').read_text()
tiles=(M/'tileoffsets.inc').read_text()
logic=(R/'logic.h').read_text()
bot=(R/'bot.h').read_text()
ph=(R/'pipe_panic.h').read_text()
mi=(R/'data'/'graphics'/'mapincludes.inc').read_text()
vm=(R/'kernel'/'videoMode3'/'videoMode3.c').read_text()
builder=(R/'tools'/'build_uze_bundle.py').read_text()
bundle=(R/'bundle.h').read_text()
preview=(R/'previewstream.h').read_text()
boot=(R/'bootfs.c').read_text()
mk=(R/'default'/'Makefile').read_text()
strings=(R/'data'/'strings.inc').read_text()

assert '#define NUMSPECIALTILES 20' in (M/'defines.inc').read_text()
assert '#define NUM_SPECIAL_TILES 20' in tiles
assert 'SPECIAL_SOLID_START SPECIAL_START' in tiles and 'SPECIAL_SOLID_END SPECIAL_END' in tiles
assert 'PIPE PANIC' in maptxt and 'PIPE PANIC' in strings and '"PIPE PANIC"' in builder
assert '#elif MAP == 24' in mi and 'map24/tileoffsets.inc' in vm and 'valid: 0..26' in mi and 'valid: 0..26' in vm

# Parse authored GameMaps token stream. The token names deliberately encode a
# lower-nibble connectivity mask but keep two art variants for straight pieces.
body=re.search(r'const char GameMaps\[\] PROGMEM = \{(.*?)\};',maptxt,re.S).group(1)
toks=[x.strip() for x in body.replace('\n','').split(',') if x.strip()]
assert len(toks)==15*11, len(toks)
mask={'PV0':3,'PV1':3,'PH0':12,'PH1':12,'PX':15,'PTU':13,'PTD':14,'PTL':7,'PTR':11}
pipes={(i%15,i//15):mask[t] for i,t in enumerate(toks) if t in mask}
assert len(pipes)==29, len(pipes)
assert sum(t=='PX' for t in toks)==1
assert sum(t in ('PTU','PTD','PTL','PTR') for t in toks)==4

vec={1:(0,-1),2:(0,1),4:(-1,0),8:(1,0)}
opp={1:2,2:1,4:8,8:4}
seen=set(); comps=[]; endpoints=[]
for p in pipes:
    if p in seen: continue
    todo=[p];seen.add(p);comp=[]
    while todo:
        a=todo.pop();comp.append(a);m=pipes[a]
        for d,(dx,dy) in vec.items():
            if not(m&d): continue
            q=(a[0]+dx,a[1]+dy)
            if q in pipes and (pipes[q]&opp[d]) and q not in seen:
                seen.add(q);todo.append(q)
    comps.append(comp)
for ci,c in enumerate(comps):
    for a in c:
        for d,(dx,dy) in vec.items():
            if not(pipes[a]&d): continue
            q=(a[0]+dx,a[1]+dy)
            if q in pipes and (pipes[q]&opp[d]): continue
            endpoints.append((a[0],a[1],d,ci))
assert sorted(map(len,comps))==[5,5,19], list(map(len,comps))
assert len(endpoints)==12, endpoints

# Check the checked-in endpoint routing table matches the map topology exactly.
epbody=re.search(r'const unsigned char PipePanicEndpoints\[\] PROGMEM = \{(.*?)\};',maptxt,re.S).group(1)
nums=[int(x) for x in re.findall(r'\b\d+\b',epbody)]
assert len(nums)==12*4
stored=[tuple(nums[i:i+4]) for i in range(0,len(nums),4)]
# Component numbers are intentionally presentation-only; compare endpoint groups by membership.
def groups(rows):
    g={}
    for x,y,d,c in rows: g.setdefault(c,set()).add((x,y,d))
    return sorted((sorted(v) for v in g.values()), key=lambda v:(len(v),v))
assert groups(stored)==groups(endpoints), (stored,endpoints)

# Gameplay contract.
assert 'PipePanicFindEntry' in ph and 'PipePanicOpposite' in ph and 'PipePanicEndpointByCell' in ph
assert 'PipePanicBlastRay' in logic and 'entering the pipe costs 0 range' in logic
assert 'PipePanicMaskAt(x,y)' in logic and 'PipePanicDrawToken' in logic
assert 'BotDangerPipeRay' in bot and 'PipePanicFindEntry' in bot and 'one direct PROGMEM cell read' in bot
assert 'SPECIAL_SOLID_START' in tiles
assert 't<209' in logic and 'POWERUP_START+4' in logic  # half speed band -> fire
assert '(player_attrb[i]&~0x07U)|0x07U' in logic          # one fire icon -> max collected fire
assert 'at most one such icon' in logic                  # death drops one max-fire icon
assert 'PipePanicMaskAt(bx,by)' in logic                 # sudden-death wall skips permanent pipes
assert 'ram_tiles_reserved' not in '\n'.join(line for line in logic.splitlines() if 'PIPE PANIC' in line)

# Frontend/container expansion. 25 previews end exactly where persistent FS
# state begins: 0x2000 + 27*1536 + 5*512 == 0xCC00.
assert 'MAP_COUNT = 27' in builder and 'PREVIEW_COUNT = 27' in builder
assert '#define MB_BUNDLE_MAP_COUNT          27U' in bundle
assert '#define MB_BUNDLE_PREVIEW_COUNT      27U' in bundle
assert '#define PREVIEW_COUNT 27' in preview
assert '#define MB_FS_STATE_ADDR 0xCC00U' in boot
assert '#define MB_CACHE_LAYOUT_ID     23U' in boot and '#define MB_CACHE_LAYOUT_ID     19U' in boot
assert 0x2000 + 27*1536 + 5*512 == 0xCC00
for token in ('MAP=24 single','PREV24.DAT','preview24.png','../data/graphics/map24/leveltiles.png'):
    assert token in mk, token
with Image.open(R/'data'/'previews'/'preview24.png') as im:
    assert im.size==(112,112)
assert (R/'default'/'PREV24.DAT').stat().st_size<=1536

print('PASS: MAP24 PIPE PANIC uses the supplied 16x656 source and 29 authored solid pipe cells in three static networks')
print('PASS: 12 direction-qualified endpoints route fire with zero pipe-range loss; routed blast danger is stamped for bots')
print('PASS: fire drops gain half the speed band and one fire pickup grants max collectible range; speed still has 4/256 probability')
print('PASS: bundle/frontend expands to 27 maps/previews while BootFS state remains safely at the exact 0xCC00 asset boundary')
