"""Shorten foreground branch islands using final linked instruction addresses."""
import argparse,collections,json,re,subprocess
from pathlib import Path
from analyze_game_sharing import NAMES
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True)
p.add_argument('--apply',action='store_true');a=p.parse_args();folder=a.build.resolve()
inverse={'breq':'brne','brne':'breq','brlo':'brsh','brsh':'brlo','brlt':'brge','brge':'brlt',
         'brmi':'brpl','brpl':'brmi','brcc':'brcs','brcs':'brcc','brtc':'brts','brts':'brtc',
         'brvc':'brvs','brvs':'brvc'}
instructions=[]
for line in (folder/'SFA2-walk.lss').read_text().splitlines():
    m=re.match(r'^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*(\w+)\s*(.*)',line)
    if m:instructions.append((int(m[1],16),m[3],m[4]))
candidates=[]
for first,second in zip(instructions,instructions[1:]):
    address,op,operand=first
    if op not in inverse or second[1]not in('jmp','rjmp'):continue
    target=re.search(r'0x([0-9a-f]+)',second[2]);fallthrough=re.search(r'0x([0-9a-f]+)',operand)
    if not target or not fallthrough:continue
    target=int(target[1],16);fallthrough=int(fallthrough[1],16)
    if fallthrough!=second[0]+(4 if second[1]=='jmp'else 2):continue
    # Reserve room for subsequent source edits. Both present linked addresses
    # and exact source branch/jump adjacency are checked before any mutation.
    if not -116<=target-(address+2)<=116:continue
    candidates.append((address,op,target))
locations=subprocess.check_output([str(R/'build/toolchains/avr/bin/avr-addr2line'),'-e',str(folder/'SFA2-walk.elf'),
    *[hex(v[0])for v in candidates]],text=True).splitlines()
allowed={R/'fifo_display'/(name+'.S')for name in (*NAMES,'air_throws','mechanics')}
edits=collections.defaultdict(dict);manifest=[]
for (address,op,target),location in zip(candidates,locations):
    path,_,number=location.rpartition(':');path=Path(path)
    if path not in allowed or not number.isdigit():continue
    line=int(number)-1;lines=path.read_text().splitlines()
    m=re.fullmatch(r'\s*'+op+r' (\.L\w+)\s*',lines[line])
    n=re.fullmatch(r'\s*(?:jmp|rjmp) (\.L\w+)\s*',lines[line+1])
    if not m or not n or lines[line+2].strip()!=m[1]+':':continue
    edits[path][line]=(inverse[op],n[1])
    manifest.append(dict(file=str(path.relative_to(R)),line=line+1,address=address,target=target,
        original=lines[line:line+3],replacement=inverse[op]+' '+n[1]))
if a.apply:
    backup=folder/'branch-source-backup';backup.mkdir(exist_ok=True)
    for path,changes in edits.items():
        text=path.read_text();(backup/path.name).write_text(text);lines=text.splitlines()
        for line,(op,target)in changes.items():lines[line]='    '+op+' '+target;lines[line+1]=''
        path.write_text('\n'.join(lines)+'\n')
(folder/'short-branch-opportunities.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(len(manifest),'foreground branch islands', 'shortened'if a.apply else 'available')
