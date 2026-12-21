"""Choose each victim's hit reaction to each opponent's ground normals.

In the arcade the attack decides how long the victim reels and how far it
slides: across every opponent, a given normal leaves the victim free at the
same field and pushes it the same distance (measured on all 156 pairings of
different fighters). The port's reactions are the victim's own clips,
captured with the victim struck by its own move of the same index, so an
attack that is heavier than the victim's own normal of that index reeled it
too briefly (Haohmaru's heavy slash freed Ukyo 39 fields early).

For each attacker, victim and ground normal this plays the attack in the
native engine with every reaction the victim has to its own ground normals
(each contact of a multi-hit one too), and keeps the one whose recovery and
pushback, on a hit and a guard, are closest to the attacker's own mirror
match. The result, ss4_reaction_moves, goes to SPI RAM with the metadata.

Special moves that knock down get the same treatment. A different victim fell
with its generic knockdown, so Gaira's and Zankuro's specials threw it up to
90 pixels further than the arcade (where a knockdown's recovery and travel
follow the attack: Haohmaru's rising slash frees all 13 defenders within 5
fields of each other, at the same distance). For each falling special and
victim, ss4_special_reactions keeps the victim's own fall clip (its
knockdowns, its specials' falls, its rising-slash falls) closest to the
mirror match.

Usage: samsho4_reactions.py <build dir>
"""
import argparse,json,re,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
FIGHTERS,MOVES,CONTACTS=13,12,3
HEADER='samsho4_reactions.h'
MARGIN=4  # fields of recovery, or 16 pixels of pushback

def write(out,table,specials=None):
    rows=','.join('{'+','.join('{'+','.join(map(str,table[a][d]))+'}' for d in range(FIGHTERS))+'}' for a in range(FIGHTERS))
    if specials is None:specials=[[255]*FIGHTERS for _ in range(system_base(out))]
    falls=','.join('{'+','.join(map(str,row))+'}' for row in specials)
    (out/HEADER).write_text('/* Victim reaction per attacker, victim and ground normal: the victim\'s own\n'
        ' * normal (low nibble) and how many contacts later (high nibble). samsho4_reactions.py */\n'
        '#define SS4_REACTION_MOVES 1\n'
        f'static const uint8_t ss4_reaction_moves[{FIGHTERS}][{FIGHTERS}][{MOVES}] FLASH={{{rows}}};\n'
        '/* Victim fall clip per direct special and victim; 255 keeps the knockdown. */\n'
        '#define SS4_SPECIAL_REACTIONS 1\n'
        f'static const uint8_t ss4_special_reactions[{len(specials)}][{FIGHTERS}] FLASH={{{falls}}};\n')

def system_base(out):
    return int(re.search(r'#define SS4_SYSTEM_BASE (\d+)',(out/'samsho4_combat_data.h').read_text())[1])

def compile_probe(out,source,exe):
    subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections','-w','-DSAMSHO4_BUILD=1',
                    '-I'+str(out),str(ROOT/'tools'/source),'-Wl,--gc-sections','-o',str(exe)],check=True)
    return json.loads(subprocess.check_output([str(exe)]))

def choose_specials(rows,count):
    """Per falling special and victim: the clip nearest the mirror match."""
    mirror={(a,s):(v,p) for a,s,d,c,v,p,_ in rows if a==d}
    table=[[255]*FIGHTERS for _ in range(count)];report=[]
    cases={}
    for a,s,d,c,v,p,_ in rows:
        if a!=d:cases.setdefault((a,s,d),[]).append((c,v,p))
    for (a,s,d),options in sorted(cases.items()):
        target=mirror[(a,s)]
        def cost(o):return abs(o[1]-target[0])+abs(o[2]-target[1])/4
        before=next(o for o in options if o[0]==-1)
        best=min((o for o in options if o[0]>=0),key=cost)
        if cost(best)<=cost(before)-MARGIN:table[s][d]=best[0]
        report.append(dict(attacker=a,special=s,victim=d,choice=table[s][d],before=cost(before),
                           after=cost(best) if table[s][d]!=255 else cost(before)))
    return table,report

def contacts(out):
    """Number of impact records behind each fighter's normal."""
    text=(out/'samsho4_combat_data.h').read_text()
    values=[int(v) for v in re.search(r'ss4_impact_offsets\[\] FLASH=\{([^}]*)\}',text)[1].split(',')]
    total=len(re.search(r'ss4_impacts\[\] FLASH=\{(.*?)\};',text,re.S)[1].split('},{'))
    bases=sorted({v&32767 for v in values}|{total})
    return [[1 if v&32768 else bases[bases.index(v)+1]-v for v in values[f*16:f*16+16]] for f in range(FIGHTERS)]

def choose(rows,count):
    measured={(a,d,m,c):r for a,d,m,c,*r in rows}
    table=[[[m for m in range(MOVES)] for _ in range(FIGHTERS)] for _ in range(FIGHTERS)]
    report=[]
    for a in range(FIGHTERS):
        for d in range(FIGHTERS):
            if a==d:continue
            for m in range(MOVES):
                target=measured[(a,a,m,-1)]
                def cost(c):
                    v,p,_,_,gp,_=measured[(a,d,m,c)]
                    return abs(v-target[0])+abs(p-target[1])/4+abs(gp-target[4])/4
                # A later contact must exist for every contact of the attack.
                options=[c|k<<4 for c in range(MOVES) for k in range(CONTACTS)
                         if (k==0 and count[d][c]==1) or (count[d][c]>1 and k+count[a][m]<=count[d][c])]
                best=min(options,key=lambda c:(cost(c),c!=m))
                # Keep the victim's own clip unless another is clearly closer.
                if cost(best)<=cost(-1)-MARGIN:table[a][d][m]=best
                report.append(dict(attacker=a,victim=d,move=m,choice=table[a][d][m],before=cost(-1),after=cost(table[a][d][m]) if table[a][d][m]!=m else cost(-1)))
    return table,report

def measure(out):
    out=Path(out)
    write(out,[[[m for m in range(MOVES)] for _ in range(FIGHTERS)] for _ in range(FIGHTERS)])
    rows=compile_probe(out,'test_samsho4_reactions.c',out/'test-reactions')
    table,report=choose(rows,contacts(out))
    write(out,table)
    changed=sum(r['choice']!=r['move'] for r in report)
    falls,fall_report=choose_specials(compile_probe(out,'test_samsho4_special_reactions.c',out/'test-special-reactions'),system_base(out))
    write(out,table,falls)
    fall_changed=sum(r['choice']!=255 for r in fall_report)
    (out/'reaction-moves.json').write_text(json.dumps(dict(changed=changed,cases=report,
        special_changed=fall_changed,special_cases=fall_report,
        special_cost_before=sum(r['before'] for r in fall_report),special_cost_after=sum(r['after'] for r in fall_report)))+'\n')
    print('Reactions: chose',changed,'of',len(report),'cross-fighter reactions and',fall_changed,'of',len(fall_report),'special falls',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('out',type=Path);measure(p.parse_args().out)
